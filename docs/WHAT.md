# WHAT.md - ShellTalk Technical Reference

## 1. The Core Idea

ShellTalk is a C library that enables a CLI program to communicate
back to the calling shell. A typical CLI program runs, prints
output to stdout, and exits. It cannot modify the parent shell's
environment variables or execute commands in the parent shell's
context, the child process simply does not have that capability.
ShellTalk solves this with a two-part mechanism:

1. A shell wrapper function that interposes between the user and
   the real binary. The wrapper captures the program's stderr and
   inspects the exit code. The program's stdout is redirected
   straight to the terminal (for TUI rendering), so the user sees
   normal output. Stderr becomes a private control channel visible
   only to the wrapper.

2. An exit-code protocol that discriminates what the wrapper
   should do with the captured stderr:
   - Exit code 69 (SHTC_RETURN) means "parse stderr as
     NN|payload instruction lines."
   - Any other exit code means "this is normal stderr - forward
     it to the terminal as-is."

The program's C code queues instructions (env vars, commands, and
more) into an internal buffer, then calls shtlEnd(0) at the end of
main(). shtlEnd(0) writes the buffer to stderr and returns exit
code 69. The shell wrapper reads stderr, sees the code, and acts
accordingly.

From the user's perspective, they type myapp in the terminal.
Behind the scenes, the shell function called myapp() runs the real
binary, captures stderr, and performs the shell-level side
effects. The user's shell session is mutated directly.

  ┌──────────────┐ stdout ─> /dev/tty  ┌────────────┐
  │   Your CLI   │ ──────────────────> │  Terminal  │
  │   Program    │ stderr ─> wrapper   │  (shell)   │
  │              │ ──────────────────> │            │
  └──────────────┘ exit 69:            └────────────┘
                    -> run `NN|` payload instructions
                   other: 
                    ─> pass through

## 2. The Protocol

The protocol has two exit-code paths. The wrapper function in the
shell decides what to do based on the integer value of `$?`
(bash/zsh/sh), `$status` (fish), `$global:LASTEXITCODE`
(PowerShell), or `%errorlevel%` (CMD).

### Exit code 69 (SHTC_RETURN) - Execute V2 Instructions

When the program exits with code 69, the wrapper reads stderr line
by line. Each line is expected to be in NN|payload format, where
NN is a two-digit opcode. The wrapper routes each line to the
appropriate handler based on the opcode.

What the C program does:

```c
shtStVar(SHSL("PATH"), SHSL("/opt/bin:/usr/bin"));
shtCmd(SHSL("cd /home/user/projects"));
return shtlEnd(0);
// stderr receives "10|PATH=/opt/bin:/usr/bin\n20|cd
// /home/user/projects\n"
// process exits with code 69
```

What the bash wrapper does:

```bash
_st_stderr=$(command myapp "$@" 2>&1 1>/dev/tty)
local _st_code=$?
if [ "$_st_code" -eq 69 ]; then
    while IFS= read -r _st_line; do
        case "${_st_line:0:2}" in
            10) export "${_st_line:3}" ;;
            20) eval "${_st_line:3}" ;;
            *)  printf '%s\n' "$_st_line" >&2 ;;
        esac
    done <<< "$_st_stderr"
    return 0
fi
```

After the wrapper returns, the parent shell has $PATH set and the
working directory changed. These changes persist for the remainder
of the shell session because the wrapper function runs in the
shell's own context - it is not a subprocess.

### Any Other Exit Code - Forward stderr to Terminal

When the program exits with any code other than 69, the wrapper
treats stderr as normal error/warning output. It writes the
captured stderr back to the terminal's stderr and returns the
original exit code.

This is the fallback path. If the program crashes, prints a usage
error, or exits normally with code 0 and has nothing to send back,
stderr goes straight to the user and the wrapper returns the
original exit code transparently.

### Sequence Diagram

```
User
 │──types "myapp"
 v
Shell
 │──resolves to wrapper
 v
Wrapper Function
 │──invokes binary
 v
Client Program
 │──renders TUI ──> terminal
 │──exits with code
 v
Wrapper
 │──exit code == 69?
     YES: parse stderr
       ──> run instructions
       ──> mutate shell state
       ──> return ──> Shell Updated ──> User
     NO : forward stderr
       ──> return original code ──> User
```

### Walkthrough: Changing Directory via Exit Code 69

```
  User types "myapp navigate" in bash
    -> bash calls the wrapper function "myapp()"
      -> wrapper runs: command myapp "$@" 2>&1 1>/dev/tty
        -> myapp renders TUI selection to /dev/tty (stdout)
        -> myapp writes "20|cd /home/user/projects" to stderr
        -> myapp exits with code 69
      -> wrapper reads stderr, sees code 69
      -> wrapper runs: eval "cd /home/user/projects"
    -> User's working directory is now /home/user/projects
```

## 3. Opcode Reference

Opcodes use a two-digit decimal number. The first digit identifies
the category, the second digit identifies the specific operation
within that category.

```
  Category 0x - Internal / Meta
    00  Ping (health check, no-op)
    01  Self-uninstall (wrapper removes itself from session)
    02  Self-update (reload init script)

  Category 1x - Environment Variables
    10  Set env var           "10|key=val"
    11  Unset env var         "11|key"
    12  Append to PATH        "12|path"
    13  Prepend to PATH       "13|path"
    14  Write var to file     "14|key:path"
    15  Reload env from file  "15|path"

  Category 2x - Shell Commands
    20  Raw command           "20|command"
    21  Cross-shell cd        "21|dir"
    22  C-S mkdir             "22|path"
    23  C-S rmdir             "23|path"
    24  C-S Create file       "24|path"
    25  C-S Remove file       "25|path"
    26  C-S Copy              "26|'src' 'dest'"
    27  C-S Move / Rename     "27|'oPath' 'nPath'"

  Category 3x - User-Facing Output
    30  Raw error to stderr   "30|message"
    31  Formatted error       "31|title:message:code"
    32  Warning               "32|message"
    33  Info                  "33|message"
    34  Success               "34|message"
```

These opcodes are defined as `SHTC_*` constants in
`inc/shelltalk/protocol.h`, with corresponding `sht*` functions
(e.g. `shtStVar`, `shtCmd`, `shtError`).

## 4. The Init Scripts (Wrapper Functions)

For each supported shell there is a dedicated init script file.
These are the raw shell source files that define the wrapper
function:

| File                  | Shell       | RC File                      |
| --------------------- | ----------- | ---------------------------- |
| `init-bash.sh`        | bash        | `~/.bashrc`                  |
| `init-posix.sh`       | POSIX sh    | `~/.profile`                 |
| `init-zsh.sh`         | zsh         | `~/.zshrc`                   |
| `init-fish.fish`      | fish        | `~/.config/fish/config.fish` |
| `init-powershell.ps1` | PowerShell  | `$PROFILE`                   |
| `init-cmd.bat`        | Windows CMD | Windows AutoRun registry     |

Every init script follows the same logical structure, adapted to
the target shell's syntax:

1. **Guard check**: The script checks whether a guard variable is
   already set. If it is, the script does nothing. This prevents
   the wrapper function from being redefined on every RC file
   re-source.

2. **Function definition**: A shell function is defined with the
   same name as the program (e.g. `myapp()`). This shadows the
   actual binary on disk. When the user types `myapp`, the shell
   invokes the function, not the binary directly.

3. **End handler**: The function checks if the first argument is
   `e:shtl:`. If so, it undefines itself (`unset -f myapp` in bash,
   `functions -e myapp` in fish), unsets the guard variable, prints
   a message, and returns. This is how the user removes the
   integration from the current session without editing RC files.

4. **Binary invocation with stderr capture**: The function runs
   the real binary using `command <program> "$@"` (the `command`
   builtin bypasses the shell function lookup). Stderr is captured
   into a variable while stdout goes to `/dev/tty`.

5. **Exit code dispatch**: The captured exit code is checked
   against the protocol value (69). The appropriate action is
   taken as described in section 2.

### Why Per-Shell Scripts

Each shell requires its own script because the syntax differs in
several fundamental ways:

- **Function definition**: `name() { ... }` in bash/zsh/sh;
  `function name ... end` in fish, `function name { ... }` in
  PowerShell.

- **Variable scoping**: `local var` in bash/zsh; no `local`
  keyword in POSIX sh (variables are global by default); `set -l
  var` in fish; no scoping keyword in CMD.

- **Stderr capture**: `2>&1 1>/dev/tty` in bash/zsh/sh; `2>&1
  >/dev/tty` in fish (redirection order matters); `ProcessStartInfo`
  with `RedirectStandardError` in PowerShell; `2>"%_st_tmp%"` in
  CMD (redirect to temp file).

- **Command substitution**: `$(...)` in bash/zsh/sh; `(...)` in
  fish; `Invoke-Expression` in PowerShell.

- **Exporting variables**: `export KEY=VALUE` in bash/zsh/sh; `set
  -gx KEY VALUE` in fish; `Set-Item Env:KEY VALUE` in PowerShell;
  `set "KEY=VALUE"` in CMD.

- **Executing strings**: `eval "cmd"` in bash/zsh/sh/fish;
  `Invoke-Expression $cmd` in PowerShell; `endlocal & %%i` in CMD.

- **Here-strings**: `<<< "$var"` in bash/zsh (not available in
  POSIX sh, which uses a temp file instead).

- **Exit code retrieval**: `$?` in bash/zsh/sh; `$status` in fish;
  `$global:LASTEXITCODE` in PowerShell; `%errorlevel%` in CMD.

- **Comment syntax**: `#` in bash/zsh/sh/fish/PowerShell; `::` and
  `&::` in CMD batch files.

## 5. The Generator

The init scripts live as separate files, but the C library needs
them embedded as string constants. Rather than maintaining
hand-written C strings (error-prone, hard to review), shelltalk
uses Python generators that read the templates and shell scripts
and produce the final header and source files.

### Input Files

- `configs/shelltalk.h.template` - the C library header template.
- `configs/shells.c.template` - the C source template with
  placeholder markers.
- `configs/init-bash.sh` - bash wrapper function source.
- `configs/init-posix.sh` - POSIX sh wrapper function source.
- `configs/init-zsh.sh` - zsh wrapper function source.
- `configs/init-fish.fish` - fish wrapper function source.
- `configs/init-powershell.ps1` - PowerShell wrapper function
  source.
- `configs/init-cmd.bat` - CMD batch wrapper source.

### Output Files

- `inc/shelltalk.h` - the generated C header, ready to `#include`.
- `src/shells.c` - the generated C source with embedded init
  scripts.

### The Workflow

Edit a shell script in `configs/`, run the appropriate generator,
and the C files update automatically. No manual string escaping or
copy-pasting is needed. The generated files should not be edited
by hand, all changes go through the templates and the script
files.

```bash
python scripts/gen-shells.c.py      # regenerates src/shells.c
python scripts/gen-shelltalk.h.py   # regenerates inc/shelltalk.h
```

## 6. How It Embeds in Other Projects

ShellTalk uses a drop-in header model. You copy the
`inc/shelltalk.h` file into your project and include a single
header **twice**. The library is an amalgamation.

### Build

```c
// main.c
#include "shelltalk.h"

int main(int argc, char* argv[]) {
    int ret;
    if (shtlArgs(argc, argv, &ret))
        return ret;

    // ... your application logic ... //

    return shtlEnd(0);
}

#define SHELLTALK_C 1
#include "shelltalk.h"
```

Compile:

```bash
gcc -Iinc -o myapp main.c
```

## 7. CMD Is Different

CMD (the Windows Command Prompt) cannot use the same approach as
the other five shells. This is a fundamental limitation of CMD's
design, not an implementation shortcut. Two critical features are
missing:

### What CMD Lacks

1. **No shell functions.** Bash, zsh, fish, and PowerShell all
   support defining a function with the same name as an external
   command, which shadows the binary on `$PATH`. CMD has no
   function mechanism at all. You cannot write a function called
   `myapp` that wraps the binary `myapp.exe`.

2. **No RC file.** Bash has `~/.bashrc`, zsh has `~/.zshrc`, fish
   has `~/.config/fish/config.fish`, PowerShell has a profile
   script. CMD has nothing equivalent. There is no file that CMD
   automatically sources at session startup.

### The Solution: init.cmd via Windows AutoRun

Since CMD has no functions and no RC file, shelltalk uses init.cmd
registered via the Windows AutoRun registry value:

**Registry:** `HKCU\Software\Microsoft\Command Processor\AutoRun`
set to `call "<home>\init.cmd"`

This makes every CMD session source `<home>\init.cmd`, which
defines the shelltalk wrapper. `shtlPlug(ShellKind_Cmd)` writes
the AutoRun registry entry and creates `<home>\init.cmd`, then
appends setup lines. `shtlUnplug(ShellKind_Cmd)` removes the
marked lines from `init.cmd` (it does not clear the AutoRun
registry value itself).

The wire format (stderr content + exit code 69) is identical to
all other shells. Only the mechanism for capturing stderr differs.

## 8. The Marker System (Safe Uninstall)

When `p:shtl:` writes setup lines into a shell's RC file, it
needs to be removable later without corrupting adjacent
configuration from other tools. ShellTalk solves this with a
line-by-line marker system.

### The Setup Lines

The lines appended to an RC file (e.g. `~/.bashrc`) looks like
this:

```bash
eval "$(myapp shtl:bash)" #S<ST>T
```

Every line ends with the marker string `SHTL_MARKER` (built
from `SHTL_UNIQUE`, defaults to `S<ST>T` where ST is
`SHTL_UNIQUE`).

### How Markers Are Applied

When `SHTL_ADD_MARKERS` is 0 (the default for `shtl:` output), no
markers appear. This is the clean output shown to the user when
they run `myapp shtl:bash`.

When `SHTL_ADD_MARKERS` is 1 (used internally when writing to RC
files), the marker is appended to every line.

### How Uninstall Works

When `u:shtl:` runs, the RC file is read and processed line by
line:

1. For each line, check whether the line's tail matches
   `SHTL_MARKER` exactly.
2. If it matches, skip the line (do not write it to the output).
3. If it does not match, write the line to the output unchanged.
4. Write the output back to the file.

This is **line-by-line deletion**, not range-based deletion. The
algorithm does not try to find a start marker and an end marker
and delete everything between them. Instead, it independently
checks each line. This design choice has an important safety
property: even if another tool has inserted lines between
shelltalk's marker lines, those lines will be preserved. The
uninstall cannot corrupt adjacent configuration.

### Idempotent Plug

Before appending, the RC file is checked for the presence of
`SHTL_MARKER`. If it is already present, `shtlPlug()` reports
"already set up" and does nothing. This makes `p:shtl:` safe to run
multiple times.
