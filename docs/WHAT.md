# WHAT.md -- shelltalk: Technical Reference

## 1. The Core Idea

shelltalk is a C library plus a generated header that enables a CLI program to communicate back to the calling shell. A
typical CLI program runs, prints output to stdout, and exits. It cannot modify the parent shell's environment variables
or execute commands in the parent shell's context -- the child process simply does not have that capability. shelltalk
solves this with a two-part mechanism:

1. **A shell wrapper function** that interposes between the user and the real binary. The wrapper captures the program's
   stderr and inspects the exit code. The program's stdout is redirected straight to the terminal (for TUI rendering),
   so the user sees normal output. Stderr becomes a private control channel visible only to the wrapper.

2. **An exit-code protocol** that discriminates what the wrapper should do with the captured stderr:
    - Exit code 89 (`SHLT_ENV_CODE`) means "these are environment variables to export."
    - Exit code 90 (`SHLT_EXE_CODE`) means "these are commands to execute."
    - Any other exit code means "this is normal stderr -- forward it to the terminal as-is."

The program's C code calls `shtl_sendEnvVar()` and `shtl_sendCmd()` to queue data into an internal buffer, then calls
`shtl_exit(0)` at the end of `main()`. `shtl_exit(0)` writes the buffer to stderr and returns the appropriate protocol
exit code (89 or 90). The shell wrapper reads stderr, sees the code, and acts accordingly.

From the user's perspective, they type `myapp` in the terminal. Behind the scenes, the shell function called `myapp()`
runs the real binary, captures stderr, and performs the shell-level side effects. The user's shell session is mutated
directly.

```
  ╔══════════════╗       stdout ──> /dev/tty       ╔══════════╗
  ║   Your CLI   ║ ──────────────────────────────> ║ Terminal ║
  ║   Program    ║     stderr ──> wrapper func     ║ (shell)  ║
  ║              ║ ──────────────────────────────> ║          ║
  ╚══════════════╝   exit 89 ──> export env vars   ╚══════════╝
                     exit 90 ──> eval commands
                     other   ──> pass through
```

## 2. The Protocol

The protocol has exactly three exit-code paths. The wrapper function in the shell decides what to do based on the
integer value of `$?` (bash/zsh/sh), `$status` (fish), `$global:LASTEXITCODE` (PowerShell), or `%errorlevel%` (CMD).

### Exit code 89 (`SHLT_ENV_CODE`) -- Export Environment Variables

When the program exits with code 89, the wrapper reads stderr line by line. Each line is expected to be in `KEY=VALUE`
format. The wrapper exports each line as an environment variable in the calling shell.

**What the C program does:**

```c
shtl_sendEnvVar("PATH", 4, "/opt/bin:/usr/bin", 18);
shtl_sendEnvVar("EDITOR", 6, "vim", 3);
return shtl_exit(0);
// stderr receives: "PATH=/opt/bin:/usr/bin\nEDITOR=vim\n"
// process exits with code 89
```

**What the bash wrapper does:**

```bash
_st_stderr=$(command myapp "$@" 2>&1 1>/dev/tty)
local _st_code=$?
if [ "$_st_code" -eq 89 ]; then
    while IFS= read -r _st_line; do
        export "$_st_line"
    done <<< "$_st_stderr"
    return 0
fi
```

After the wrapper returns, the parent shell has `$PATH` and `$EDITOR` set. These variables persist for the remainder of
the shell session because the wrapper function runs in the shell's own context -- it is not a subprocess.

**Shell-specific details:**

- **bash/zsh**: `export "$_st_line"` -- the shell's built-in `export` interprets `KEY=VALUE` strings directly.
- **POSIX sh**: Same as bash/zsh, but uses a temp file instead of `<<<` (here-strings are not POSIX).
- **fish**: Parses with `string split -m 1 =`, then calls `set -gx "$key" "$value"`. Fish has no `export` command;
  `set -gx` sets a globally exported variable.
- **PowerShell**: Uses a regex match `^\s*([^=]+?)\s*=\s*(.*)$` to extract key and value, then calls
  `Set-Item -Path "Env:$var" -Value $val` and `Set-Variable -Name $var -Value $val -Scope Global`.
- **CMD**: Uses `for /f "usebackq tokens=1,* delims==" %%a in ("%_st_tmp%") do (endlocal & set "%%a=%%b")` to parse and
  set variables, working around CMD's `setlocal`/`endlocal` scoping.

### Exit code 90 (`SHLT_EXE_CODE`) -- Execute Commands

When the program exits with code 90, the wrapper reads stderr line by line and executes each line as a shell command.
Lines ending with a trailing backslash (`\`) are continuation lines -- the wrapper joins them with the next line before
execution.

**What the C program does:**

```c
shtl_sendCmd("cd /home/user/projects", 22);
shtl_sendCmd("echo \"Switched directory\"", 24);
return shtl_exit(0);
// stderr receives: "cd /home/user/projects\necho \"Switched directory\"\n"
// process exits with code 90
```

**What the bash wrapper does:**

```bash
elif [ "$_st_code" -eq 90 ]; then
    local _st_cmd=""
    while IFS= read -r _st_line || [ -n "$_st_line" ]; do
        case "$_st_line" in
            *\\)
                _st_cmd="${_st_cmd}${_st_line%\\}"
                ;;
            *)
                _st_cmd="${_st_cmd}${_st_line}"
                eval "$_st_cmd"
                _st_cmd=""
                ;;
        esac
    done <<< "$_st_stderr"
    if [ -n "$_st_cmd" ]; then
        eval "$_st_cmd"
    fi
    return 0
fi
```

**Shell-specific details:**

- **bash/zsh**: Uses `eval "$_st_cmd"`.
- **POSIX sh**: Same logic but reads from a temp file.
- **fish**: Uses `eval "$_st_cmd"`, joins continuation lines with `string replace -r '\\$' ''`.
- **PowerShell**: Replaces all `\r\n` and `\n` in the entire stderr string with spaces, then calls
  `Invoke-Expression $cmd`. PowerShell does not do line-by-line continuation handling.
- **CMD**: Uses `for /f "usebackq delims=" %%i in ("%_st_tmp%") do (endlocal & %%i)` to execute each line. The
  `endlocal &` pattern is required to make variable assignments persist past the `setlocal` block.

### Any Other Exit Code -- Forward stderr to Terminal

When the program exits with any code other than 89 or 90, the wrapper treats stderr as normal error/warning output. It
writes the captured stderr back to the terminal's stderr and returns the original exit code.

```bash
else
    if [ -n "$_st_stderr" ]; then
        printf '%s\n' "$_st_stderr" >&2
    fi
    return "$_st_code"
fi
```

This is the fallback path. If the program crashes, prints a usage error, or exits normally with code 0 and has nothing
to send back, stderr goes straight to the user and the wrapper returns the original exit code transparently.

### Sequence Diagram

```
User types "myapp" in bash
  -> bash calls the wrapper function "myapp()"
    -> wrapper runs: command myapp "$@" 2>&1 1>/dev/tty
      -> myapp renders TUI to /dev/tty (stdout)
      -> myapp writes "CD=/home/user/projects" to stderr
      -> myapp exits with code 89
    -> wrapper reads stderr, sees code 89
    -> wrapper runs: export CD=/home/user/projects
  -> User's shell now has $CD set
```

For the command path (exit code 90):

```
User types "myapp navigate" in bash
  -> bash calls the wrapper function "myapp()"
    -> wrapper runs: command myapp navigate 2>&1 1>/dev/tty
      -> myapp renders TUI selection to /dev/tty (stdout)
      -> myapp writes "cd /home/user/projects" to stderr
      -> myapp exits with code 90
    -> wrapper reads stderr, sees code 90
    -> wrapper runs: eval "cd /home/user/projects"
  -> User's working directory is now /home/user/projects
```

## 3. The Init Scripts (Wrapper Functions)

For each supported shell there is a dedicated init script file. These are the raw shell source files that define the
wrapper function:

| File                  | Shell      | RC File                                                   |
|-----------------------|------------|-----------------------------------------------------------|
| `init-bash.sh`        | bash       | `~/.bashrc`                                               |
| `init-posix.sh`       | POSIX sh   | `~/.profile`                                              |
| `init-zsh.sh`         | zsh        | `~/.zshrc`                                                |
| `init-fish.fish`      | fish       | `~/.config/fish/config.fish`                              |
| `init-powershell.ps1` | PowerShell | `~\Documents\PowerShell\Microsoft.PowerShell_profile.ps1` |
| `init-cmd.bat`        | CMD        | (none -- uses registry instead)                           |

Every init script follows the same logical structure, adapted to the target shell's syntax:

1. **Guard check**: The script checks whether a guard variable (e.g. `_SHL_TALK_INIT`) is already set. If it is, the
   script does nothing. This prevents the wrapper function from being redefined on every RC file re-source.

2. **Function definition**: A shell function is defined with the same name as the program (e.g. `myapp()`). This shadows
   the actual binary on disk. When the user types `myapp`, the shell invokes the function, not the binary directly.

3. **Clear handler**: The function checks if the first argument is `--clear` (`SHLT_CLEAR_CMD`). If so, it undefines
   itself (`unset -f myapp` in bash, `functions -e myapp` in fish), unsets the guard variable, prints a message, and
   returns. This is how the user removes the integration from the current session without editing RC files.

4. **Binary invocation with stderr capture**: The function runs the real binary using `command <name> "$@"` (the
   `command` builtin bypasses the shell function lookup). Stderr is captured into a variable while stdout goes to
   `/dev/tty`.

5. **Exit code dispatch**: The captured exit code is checked against the protocol values (89 and 90). The appropriate
   action is taken as described in section 2.

### Why Per-Shell Scripts

Each shell requires its own script because the syntax differs in several fundamental ways:

- **Function definition**: `name() { ... }` in bash/zsh/sh; `function name ... end` in fish; `function name { ... }` in
  PowerShell.
- **Variable scoping**: `local var` in bash/zsh; no `local` keyword in POSIX sh (variables are global by default);
  `set -l var` in fish; no scoping keyword in CMD.
- **Stderr capture**: `2>&1 1>/dev/tty` in bash/zsh/sh; `2>&1 >/dev/tty` in fish (redirection order matters);
  `ProcessStartInfo` with `RedirectStandardError` in PowerShell; `2>"%_st_tmp%"` in CMD (redirect to temp file).
- **Command substitution**: `$(...)` in bash/zsh/sh; `(...)` in fish; `Invoke-Expression` in PowerShell.
- **Exporting variables**: `export KEY=VALUE` in bash/zsh/sh; `set -gx KEY VALUE` in fish; `Set-Item Env:KEY VALUE` in
  PowerShell; `set "KEY=VALUE"` in CMD.
- **Executing strings**: `eval "cmd"` in bash/zsh/sh/fish; `Invoke-Expression $cmd` in PowerShell; `endlocal & %%i` in
  CMD.
- **Here-strings**: `<<< "$var"` in bash/zsh (not available in POSIX sh, which uses a temp file instead).
- **Exit code retrieval**: `$?` in bash/zsh/sh; `$status` in fish; `$global:LASTEXITCODE` in PowerShell; `%errorlevel%`
  in CMD.
- **Comment syntax**: `#` in bash/zsh/sh/fish/PowerShell; `::` and `&::` in CMD batch files.

## 4. The Generator (`shelltalk_gen.py`)

The init scripts live as separate files, but the C library needs them embedded as string constants. Rather than
maintaining hand-written C strings (error-prone, hard to review), shelltalk uses a Python generator that reads the
template and the shell scripts and produces the final header.

### Input Files

- `configs/shelltalk.h.template` -- the C header template with placeholder markers.
- `configs/init-bash.sh` -- bash wrapper function source.
- `configs/init-posix.sh` -- POSIX sh wrapper function source.
- `configs/init-zsh.sh` -- zsh wrapper function source.
- `configs/init-fish.fish` -- fish wrapper function source.
- `configs/init-powershell.ps1` -- PowerShell wrapper function source.
- `configs/init-cmd.bat` -- CMD batch wrapper source.

### Output File

- `src/shelltalk.h` -- the generated C header, ready to `#include`.

### How the Generator Works

The template file contains lines like:

```c
static const char*
  SHELL_TALK_INIT_BASH REP = InitConfig("" LineEnd);
```

The token `REP` is the replacement marker. When the generator encounters a variable name (e.g. `SHELL_TALK_INIT_BASH`)
followed by whitespace, `REP`, `=`, and `;`, it:

1. Looks up the corresponding shell script file (e.g. `configs/init-bash.sh`).
2. Reads every line of the script.
3. Runs each line through `replace_template_vars()`, which substitutes placeholder tokens with C macro references:
    - `_ST_name` becomes `" SHLT_NAME "` (string concatenation with the C macro).
    - `$_ST_env_code` becomes `" Str(SHLT_ENV_CODE) "` (stringified C macro, for integer values).
    - `$_ST_exe_code` becomes `" Str(SHLT_EXE_CODE) "` (stringified C macro, for integer values).
    - `_ST_guard` becomes `" SHLT_GUARD "`.
    - `_ST_clear` becomes `" SHLT_CLEAR_CMD "`.
    - `_ST_clear_msg` becomes `" SHLT_CLEAR_MSG "`.
    - Backslashes are escaped as `\\`, and double quotes are escaped as `\"`.
4. Wraps each line in a C string literal with a `LineEnd` (or `CmdInLineEnd` for CMD non-empty lines) suffix.
5. Wraps the entire block in `InitConfig(...)` which handles marker wrapping when `SHLT_ADD_MARKERS` is enabled.

The result in the generated `shelltalk.h` looks like:

```c
static const char*
  SHELL_TALK_INIT_BASH = InitConfig(
"if [ -z \"${" SHLT_GUARD ":-}\" ]; then" LineEnd
"  " SHLT_GUARD "=1" LineEnd
"  " SHLT_NAME "() {" LineEnd
"    if [ \"$1\" = \"" SHLT_CLEAR_CMD "\" ]; then" LineEnd
...
```

Each line is a separate C string literal. Adjacent string literals in C are concatenated by the compiler into a single
string at compile time. The `LineEnd` macro expands to either `"\n"` (clean output, for `--init` printing) or
`" " Comment LineMark "\n"` (marked output, for RC file management).

### The Workflow

Edit a shell script in `configs/`, run `python shelltalk_gen.py`, and the C header updates automatically. No manual
string escaping or copy-pasting is needed. The generated file should not be edited by hand -- all changes go through the
template and the script files.

## 5. How It Embeds in Other Projects

shelltalk uses a drop-in folder model. You copy the `shtl/` directory
into your project and include a single header. The library supports two
compilation modes: STB-style (single `#include` everything) and
separate compilation (link `shtl.c` as its own object).

### File Layout

```
your-project/
  src/
    shtl/
      shelltalk.h        // generated: macros, init templates, setup lines
      shtl.h             // public API (9 functions, ShellKind enum)
      shtl.c             // library implementation
      shtl_config.h      // YOUR configuration -- edit this
    main.c
```

### Why a `shtl_config.h`?

In a traditional STB library you `#define` macros before the `#include`,
and it works because everything compiles in one translation unit.
But shelltalk also supports separate compilation, where `shtl.c` is its
own TU. A `#define` in `main.c` is invisible to `shtl.c`. The wrapper
function name, guard variable, RC file markers, and uninstall logic all
depend on these macros -- a mismatch between header and implementation
causes silent bugs.

`shtl_config.h` solves this. Both `shelltalk.h` and `shtl.c` include it,
so your macros are visible everywhere. For STB-style include, defining
macros before the include *does* work (single TU), but `shtl_config.h`
keeps both modes consistent.

### The Include Chain

```
shelltalk.h
  │
  ├─ #include "shtl_config.h"     (your macros)
  ├─ ... macro definitions, init templates, setup lines ...
  ├─ #include "shtl.h"            (public API)
  ├─ #ifdef SHTL_IMPLEMENTATION
  │     #include "shtl.c"         (full implementation)
  └─ #endif
```

When `SHTL_IMPLEMENTATION` is defined, the entire library compiles as
part of your translation unit. When it is not defined, you compile and
link `shtl.c` separately, and both TUs read macros from `shtl_config.h`.

### STB-style (recommended)

```c
// main.c
#define SHTL_IMPLEMENTATION
#include "shtl/shelltalk.h"

int main(int argc, char* argv[]) {
    int ret;
    if (shtl_handleArgs(argc, argv, &ret))
        return ret;

    // ... your application logic ...
    return shtl_exit(0);
}
```

Compile:

```bash
gcc -std=c99 -Wall -Wextra -o myapp src/main.c
```

### Separate compilation

```c
// main.c (and any other file that calls shtl_* functions)
#include "shtl/shelltalk.h"

int main(int argc, char* argv[]) {
    int ret;
    if (shtl_handleArgs(argc, argv, &ret))
        return ret;

    // ... your application logic ...
    return shtl_exit(0);
}
```

Compile:

```bash
gcc -std=c99 -Wall -Wextra -o myapp src/main.c src/shtl/shtl.c
```

On Windows with MSVC:

```powershell
cl /W4 src/main.c src/shtl/shtl.c /link advapi32.lib
```

### Available API Functions

| Function                                          | Purpose                                                                                                   |
|---------------------------------------------------|-----------------------------------------------------------------------------------------------------------|
| `shtl_handleArgs(argc, argv, &ret)`               | Intercept `--init`, `--plug`, `--unplug`. Returns true if handled.                                        |
| `shtl_sendEnvVar(name, nameLen, value, valueLen)` | Queue a `KEY=VALUE` line for the env-var path.                                                            |
| `shtl_sendCmd(command, commandLen)`               | Queue a command line for the execution path.                                                              |
| `shtl_exit(code)`                                 | If `code` is 0, flush pipe to stderr and return the protocol exit code. Otherwise return `code` directly. |
| `shtl_exitNow()`                                  | Like `shtl_exit(0)` but calls `exit()` directly. For use deep in call stacks.                             |
| `shtl_initScript(shell, buf, bufSize)`            | Copy the init template for a shell into a buffer.                                                         |
| `shtl_plug(shell)`                                | Install shell integration (append to RC file or set up CMD registry).                                     |
| `shtl_unplug(shell)`                              | Remove shell integration (strip marked lines or delete CMD files).                                        |
| `shtl_shellFromName(name, nameLen)`               | Parse a shell name string into a `ShellKind` enum.                                                        |

## 6. CMD Is Different

CMD (the Windows Command Prompt) cannot use the same approach as the other five shells. This is a fundamental limitation
of CMD's design, not an implementation shortcut. Two critical features are missing:

### What CMD Lacks

1. **No shell functions.** Bash, zsh, fish, and PowerShell all support defining a function with the same name as an
   external command, which shadows the binary on `$PATH`. CMD has no function mechanism at all. You cannot write a
   function called `myapp` that wraps the binary `myapp.exe`.

2. **No RC file.** Bash has `~/.bashrc`, zsh has `~/.zshrc`, fish has `~/.config/fish/config.fish`, PowerShell has a
   profile script. CMD has nothing equivalent. There is no file that CMD automatically sources at session startup.

### The Solution: Two Files Plus a Registry Key

Since CMD has no functions and no RC file, shelltalk uses a three-part mechanism:

**1. Wrapper batch file (`<name>-wrapper.cmd`)**

Created next to the executable (in the same directory). This file contains the full protocol logic: it runs the real
binary, captures stderr to a temp file, checks `%errorlevel%`, and takes the appropriate action.

The wrapper uses `endlocal & set` to break out of the `setlocal` scope and persist variable changes in the caller's
environment. For command execution, it uses `endlocal & %%i` to run each line.

```batch
@echo off
set "_st_tmp=%TEMP%\_st_%RANDOM%_%TIME:~-5,2%%TIME:~-2%.txt"
setlocal enabledelayedexpansion
if /i "%~1"=="--clear" (
  doskey shtl=
  echo shtl: shell integration removed
  exit /b 0
)
shtl.exe %* 2>"%_st_tmp%"
set "_st_code=%errorlevel%"
if "%_st_code%"=="89" (
  for /f "usebackq tokens=1,* delims==" %%a in ("%_st_tmp%") do (
    endlocal & set "%%a=%%b"
  )
  del /q "%_st_tmp%" 2>nul
  exit /b 0
)
if "%_st_code%"=="90" (
  for /f "usebackq delims=" %%i in ("%_st_tmp%") do (
    endlocal & %%i
  )
  del /q "%_st_tmp%" 2>nul
  exit /b 0
)
type "%_st_tmp%" 2>nul
set "_st_exit=%_st_code%"
del /q "%_st_tmp%" 2>nul
exit /b %_st_exit%
endlocal
```

**2. Doskey macro file (`<name>-macro.cmd`)**

Also created next to the executable. This file defines a doskey alias so that typing the program name invokes the
wrapper instead of the raw binary:

```batch
@echo off
doskey shtl=call "C:\path\to\shtl-wrapper.cmd" $*
```

The `$*` expands to whatever arguments the user typed after the command name. The `call` is necessary because doskey
aliases in CMD cannot directly invoke batch files with arguments in all cases.

**3. Windows registry (`HKCU\Software\Microsoft\Command Processor\AutoRun`)**

The macro file is registered in the `AutoRun` value under the current user's Command Processor registry key. This value
is executed every time a new CMD session starts, so the doskey alias is automatically available without any user
configuration.

The registry write uses `REG_EXPAND_SZ` type and the absolute path to the macro file:

```
reg add "HKCU\Software\Microsoft\Command Processor" /v AutoRun /t REG_EXPAND_SZ /d "C:\path\to\shtl-macro.cmd" /f
```

In the C code, this is implemented with `RegSetValueExA` via `cmd_setAutoRun()`. The `cmd_setup()` function handles the
entire installation: it writes both `.cmd` files and registers the AutoRun entry.

### Uninstalling from CMD

`shtl_unplug(SK_cmd)` (implemented as `cmd_takedown()`) performs three steps:

1. **Reads the current AutoRun value** and compares it against the expected macro file path.
2. **Deletes the AutoRun registry entry** only if the current value matches our macro path exactly. If another tool has
   overwritten the AutoRun value, shelltalk leaves it alone -- it will not clobber another tool's configuration.
3. **Deletes both `.cmd` files** (`<name>-wrapper.cmd` and `<name>-macro.cmd`) using `remove()`.

The safety check in step 2 is implemented in `cmd_clearAutoRun()`:

```c
if (strcmp(existing, expectedPath) != 0) {
    RegCloseKey(key);
    return false; // not ours, leave it alone
}
LONG rc = RegDeleteValueA(key, "AutoRun");
```

## 7. The Marker System (Safe Uninstall)

When `--plug` writes a setup block into a shell's RC file, it needs to be removable later without corrupting adjacent
configuration from other tools. shelltalk solves this with a line-by-line marker system.

### The Setup Block

The block appended to an RC file (e.g. `~/.bashrc`) looks like this:

```bash
#>>> shtl 0.1.0 >>><ST>
eval "$(shtl --init bash)" #<ST>
#<<< shtl 0.1.0 >>><ST>
```

Every line in the block -- including the comment delimiter lines -- ends with the marker string `SHLT_LINE_END_MARKER`,
which defaults to `<ST>`.

### How Markers Are Applied

When `SHLT_ADD_MARKERS` is 0 (the default for `--init` output), the `LineEnd` macro expands to `"\n"` and no markers
appear. This is the clean output shown to the user when they run `myapp --init bash`.

When `SHLT_ADD_MARKERS` is 1 (used internally by the `st_appendSetup()` function when writing to RC files), the
`LineEnd` macro expands to `" " Comment LineMark "\n"`, where `Comment` is the shell's comment prefix (e.g. `#` for
bash) and `LineMark` is `SHLT_LINE_END_MARKER`. This appends the marker to every line.

The `st_appendSetup()` function constructs the three-line block directly in C using `snprintf`:

```c
idx += snprintf(block + idx, sizeof(block) - idx,
    "%s"  SHLT_START_MARKER SHLT_LINE_END_MARKER "\n"
    "%s %s" SHLT_LINE_END_MARKER "\n"
    "%s" SHLT_END_MARKER SHLT_LINE_END_MARKER "\n"
    , cmt, line, cmt, cmt
);
```

### How Uninstall Works

When `--unplug` runs, `st_stripMarkedLines()` reads the entire RC file and processes it line by line:

1. For each line, check whether the line's tail (last N bytes, where N is the length of `SHLT_LINE_END_MARKER`) matches
   the marker exactly.
2. If it matches, skip the line (do not write it to the output).
3. If it does not match, write the line to the output unchanged.
4. Write the output back to the file.

This is **line-by-line deletion**, not range-based deletion. The algorithm does not try to find a start marker and an
end marker and delete everything between them. Instead, it independently checks each line. This design choice has an
important safety property: even if another tool has inserted lines between shelltalk's marker lines, those lines will be
preserved. The uninstall cannot corrupt adjacent configuration.

### Implementation Detail

```c
static i32 st_stripMarkedLines(const c8* path) {
    c8* data = st_readFile(path, &len);
    const usize mlen = sizeof(SHLT_LINE_END_MARKER) - 1;

    for (const c8* p = data; ; p++) {
        if (*p != '\n' && *p != '\0') continue;

        const usize llen = (usize)(p - lineStart);
        bool marked = false;
        if (llen >= mlen) {
            marked = memcmp(p - mlen, SHLT_LINE_END_MARKER, mlen) == 0;
        }

        if (marked) {
            removed++;
        } else {
            memcpy(out + idx, lineStart, llen);
            idx += llen;
            if (*p == '\n') out[idx++] = '\n';
        }
        lineStart = p + 1;
        if (*p == '\0') break;
    }

    st_writeFile(path, strlen(path), out, idx);
    return removed;
}
```

### Idempotent Plug

Before appending, `st_hasSetup()` checks whether the RC file already contains `SHLT_LINE_END_MARKER` anywhere. If it
does, `shtl_plug()` reports "already set up" and does nothing. This makes `--plug` safe to run multiple times.

### Version Awareness

The start and end marker strings include the version number (e.g. `>>> shtl 0.1.0 >>>`). This means a future version
upgrade (e.g. from 0.1.0 to 0.2.0) can identify its own marker block by searching for its specific version string. The
line-end marker (`<ST>`) is version-independent and matches all versions, so `--unplug` always removes the block
regardless of version.
