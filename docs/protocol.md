# ShellTalk Protocol Specification

This document defines the binary/text wire protocol that ShellTalk uses to
communicate between a CLI program (the **client**) and the calling shell's
wrapper function (the **receiver**). The protocol is the foundation of the
entire library -- every shell integration, every env var export, every command
execution flows through it.

---

## 1. Transport

The protocol uses **stderr** as the control channel and the **process exit
code** as the dispatch signal. Stdout is reserved for the program's normal
output (TUI rendering, text output, etc.) and is never part of the protocol.

```
  Client (your C program)
    │
    ├───  stdout  ───> /dev/tty  (terminal, never intercepted by protocol)
    ├───  stderr  ───> Wrapper   (control channel: instructions)
    └── exit code ───> Wrapper   (dispatch: what to do with stderr)
```

The wrapper function (defined in the per-shell init scripts) captures stderr
into a buffer and inspects the exit code after the client process terminates.
Depending on the exit code, the wrapper parses the stderr buffer and performs
shell-level side effects in the **calling** shell's context (not a subprocess).

### Why stderr?

Stdout is the TUI's rendering surface. Mixing control instructions with
terminal escape sequences on the same stream is unreliable. Stderr is already
separated from stdout by every shell's redirection model, requires no special
setup, and carries no output the user expects to see on screen during normal
operation. The wrapper redirects stdout to `/dev/tty` so the TUI renders
correctly while stderr flows exclusively into the wrapper's buffer.


## 2. Version 1 -- Current Protocol

Version 1 is simple and functional. It supports two instruction types
(environment variable export and command execution) but only one type per
invocation.

### 2.1 Exit Code Dispatch

The exit code tells the wrapper which parsing mode to use:

| Exit Code | Constant        | Meaning              | Wrapper Action                                              |
|-----------|-----------------|----------------------|-------------------------------------------------------------|
| 89        | `SHLT_ENV_CODE` | Env var instructions | Parse each line as `KEY=VALUE`, export in shell             |
| 90        | `SHLT_EXE_CODE` | Command instructions | Parse each line as a shell command, execute via `eval`      |
| 0         | (default)       | No instructions      | No action. Stderr is not captured for protocol use.         |
| Other     | --              | Normal/error exit    | Forward captured stderr to terminal as-is, return exit code |

### 2.2 Wire Format

Instructions are sent as newline-separated text lines on stderr.

**Environment variables (exit code 89):**

```
KEY=VALUE\n
KEY2=VALUE2\n
```

Each line must contain at least one `=` delimiter. The text before the first `=`
is the variable name; everything after it is the value. Values may contain
spaces, colons, slashes, and any printable character. Lines are processed
in order.

Example -- what the C program sends:

```
PATH=/opt/bin:/usr/bin\n
EDITOR=vim\n
```

Example -- what the bash wrapper does:

```bash
export PATH=/opt/bin:/usr/bin
export EDITOR=vim
```

**Commands (exit code 90):**

```
command text\n
another command\n
```

Each line is a complete shell command string. Lines ending with a trailing
backslash `\` are continuation lines -- the wrapper joins them with the
next line before execution.

Example:

```bash
cd /home/user/projects\n
echo "Switched directory"\n
```

The wrapper executes:

```bash
eval "cd /home/user/projects"
eval "echo \"Switched directory\""
```

### 2.3 Full Sequence Diagram

```
  User              Shell                Wrapper Function          Client Program
   │                  │                       │                        │
   │  types "myapp"   │                       │                        │
   ├─────────────────>│                       │                        │
   │                  │   resolves "myapp"    │                        │
   │                  │  to wrapper function  │                        │
   │                  ├──────────────────────>│                        │
   │                  │                       │  stdout ─> /dev/tty    │
   │                  │                       │  stderr ─> buffer      │
   │                  │                       ├───────────────────────>│
   │                  │                       │                        │ [TUI renders]
   │  (sees output)   │   (sees output via    │                        │ [writes to stderr]
   │                  │       /dev/tty)       │                        │ [exits with 89/90]
   │                  │                       │<───────────────────────┤
   │                  │                       │    reads exit code     │
   │                  │                       │  reads stderr buffer   │
   │                  │                       │                        │
   │                  │  dispatches per       │                        │
   │                  │  exit code:           │                        │
   │                  │    89     ─> export   │                        │
   │                  │    90     ─> eval     │                        │
   │                  │    other  ─> print    │                        │
   │                  │<──────────────────────┤                        │
   │                  │  shell state mutated  │                        │
   │ (state changed)  │                       │                        │
```

### 2.4 Per-Shell Receiver Behavior

All shells follow the same logical flow but implement it in their own syntax:

| Step            | bash / zsh                 | POSIX sh          | fish                | PowerShell                      | CMD                        |
|-----------------|----------------------------|-------------------|---------------------|---------------------------------|----------------------------|
| Capture stderr  | `2>&1 1>/dev/tty`          | `2>&1 1>/dev/tty` | `2>&1 >/dev/tty`    | `RedirectStandardError`         | `2>"%_st_tmp%"`            |
| Read exit code  | `$?`                       | `$?`              | `$status`           | `$global:LASTEXITCODE`          | `%errorlevel%`             |
| Export env var  | `export "$line"`           | `export "$line"`  | `set -gx $key $val` | `Set-Item "Env:$var" $val`      | `endlocal & set "%%a=%%b"` |
| Execute command | `eval "$cmd"`              | `eval "$cmd"`     | `eval "$cmd"`       | `Invoke-Expression $cmd`        | `endlocal & %%i`           |
| Pass-through    | `printf '%s\n' "$buf" >&2` | same              | `echo $buf >&2`     | `$host.ui.WriteErrorLine($buf)` | `type "%_st_tmp%"`         |

### 2.5 Single-Instruction Limitation

**In v1, only one instruction type can be sent per invocation.** The client
library enforces this at the C level: the internal pipe buffer tracks which
instruction type was written first. If you call `shtl_sendEnvVar()` followed by
`shtl_sendCmd()` (or vice versa), the second call resets the pipe and starts
fresh with the new instruction type. Only calls of the same type are appended.

This means you can send multiple env vars in one run, or multiple commands in
one run, but not a mix of both.

```c
  shtl_sendEnvVar("A", 1, "1", 1);    // pipe: "A=1\n"        code: 89
  shtl_sendEnvVar("B", 1, "2", 1);    // pipe: "A=1\nB=2\n"   code: 89

  shtl_sendCmd("cd /tmp", 7);         // pipe: "cd /tmp\n"    code: 90
                                      // ^ previous env vars DISCARDED

  shtl_sendEnvVar("C", 1, "3", 1);    // pipe: "C=3\n"        code: 89
                                      // ^ previous command DISCARDED
```

This is a protocol-level constraint, not an implementation shortcut. The v1
wrapper has no mechanism to distinguish instruction types within a single
stderr stream -- it relies entirely on the exit code to decide how to parse.

### 2.6 Protocol Constants

| Constant        | Value | Purpose                                        |
|-----------------|-------|------------------------------------------------|
| `SHLT_ENV_CODE` | 89    | Exit code: stderr contains env var assignments |
| `SHLT_EXE_CODE` | 90    | Exit code: stderr contains shell commands      |

These values are chosen from the "unused" range above 64. POSIX reserves 0
for success and 1-125 for application-defined errors. Values 126-128 have
special meanings (command not found, etc.). Values 129+ are typically
signal+N, and 128+ is unreliable across platforms. The range 64-88 is
technically available but sits close to signal territory. Values 89 and 90
are high enough to avoid collisions with common signal encodings while
remaining printable and memorable.

### 2.7 Why Not Just Use Exit Codes Alone?

A naive approach might try to encode the instructions in the exit code itself
(e.g., `exit 1` for "set variable X"). But exit codes are integers in the
range 0-255. They cannot carry string data. The stderr channel provides
unlimited bandwidth for instruction payloads, while the exit code serves as
a single-byte type tag that tells the wrapper how to interpret the payload.


## 3. Version 2 -- Planned Multi-Instruction Protocol

Version 2 removes the single-instruction limitation by introducing a
type-prefixed line format and a unified exit code. This allows mixing env var
exports, command executions, and other instruction types in a single
invocation.

### 3.1 Design Goals

- **Multiple instruction types in one pipe.** Send env vars and commands
  (and future instruction types) in the same invocation without restriction.
- **Extensible opcode space.** A two-digit prefix system provides room for
  current and future instruction categories without breaking older wrappers.
- **Backward compatibility.** V1 exit codes (89, 90) remain valid. A wrapper
  that only understands v1 ignores v2 payloads (falls through to pass-through).
- **Simple parsing.** Each line is self-describing. The wrapper reads the
  two-digit prefix and routes the line to the appropriate handler. No state
  machine, no framing protocol, no length headers.

### 3.2 Wire Format

Each instruction line is prefixed with a two-digit opcode followed by a pipe
character `|`:

```
NN|payload\n
```

Where `NN` is the opcode and `payload` is the instruction data (format depends
on the opcode). Lines are newline-separated, identical to v1.

**Unified exit code: 69**

All v2 instructions use exit code 69 regardless of instruction type. The type
information is carried in the line prefix, not the exit code.

Example -- mixed env var and command in one invocation:

```
10|PATH=/opt/bin:/usr/bin\n
10|EDITOR=vim\n
20|cd /home/user/projects\n
20|echo "Switched directory"\n
```

### 3.3 Opcode Allocation

Opcodes use a two-digit decimal number. The first digit identifies the
**category**, the second digit identifies the **specific operation** within
that category.

```
  Category 0x -- Internal / Meta
    00  Ping (health check, no-op)
    01  Self-uninstall (wrapper removes itself from session)
    02  Self-update (reload init script)

  Category 1x -- Environment Variables
    10  Set env var           "10|KEY=VALUE"
    11  Unset env var         "11|KEY"
    12  Append to PATH        "12|/opt/bin"
    13  Prepend to PATH       "13|/opt/bin"
    14  Write var to file     "14|KEY:/path/to/file"
    15  Reload env from file  "15|/path/to/file"

  Category 2x -- Shell Commands
    20  Raw command           "20|cd /tmp && ls"
    21  Cross-shell cd        "21|/home/user/projects"
    22  C-S mkdir             "22|/tmp/mydir"
    23  C-S rmdir             "23|/tmp/mydir"
    24  C-S Create file       "24|/tmp/myfile.txt"
    25  C-S Remove file       "25|/tmp/myfile.txt"
    26  C-S Copy              "26|src dest"
    27  C-S Move / Rename     "27|old new"

  Category 3x -- User-Facing Output
    30  Raw error to stderr   "30|error message text"
    31  Formatted error       "31|module:errno:message"
    32  Warning               "32|warning text"
    33  Info                  "33|info text"
    34  Success               "34|operation completed"
```

### 3.4 Wrapper Dispatch (v2)

```
  Program
    │
    ├─ stderr: "10|PATH=/opt/bin\n20|cd /tmp\n"
    ├─ exit code: 69
    │
    ⋁
  Wrapper
    │
    ├─ reads stderr into buffer
    ├─ checks exit code == 69
    │     │
    │     └─ split buffer by newline
    │           │
    │           └─ for each line:
    │                 │
    │                 ├─ read first two chars -> opcode
    │                 ├─ skip '|' delimiter
    │                 └─ route payload to handler:
    │                       │
    │                       ├─ "10" -> export KEY=VALUE
    │                       ├─ "20" -> eval command
    │                       ├─ "30" -> print to stderr
    │                       ├─ "11" -> unset variable
    │                       └─ ... etc
    │
    └─ exit with 0
```

### 3.5 Backward Compatibility

The v2 wrapper will handle all three exit code ranges:

| Exit Code   | Behavior                               |
|-------------|----------------------------------------|
| 89 (v1 env) | Parse as v1 env var format (no prefix) |
| 90 (v1 cmd) | Parse as v1 command format (no prefix) |
| 69 (v2)     | Parse as v2 prefixed format            |
| Other       | Pass stderr through, return exit code  |

A v1 client talking to a v2 wrapper works unchanged -- the wrapper sees exit
code 89 or 90 and uses the v1 parsing path. A v2 client talking to a v1
wrapper will have its exit code 69 fall through to pass-through, and the raw
prefixed text will be printed to the terminal as-is (harmless but non-functional).

### 3.6 Why Exit Code 69?

The number 69 is intentionally memorable and distinct from the v1 codes (89,
90). It is well above the signal-encoding danger zone (128+N) and does not
collide with any common shell conventions. The hex representation `0x45` is
also easy to spot in debug output.


## 4. CMD Special Cases

CMD (Windows Command Prompt) is the only supported shell that requires a
fundamentally different transport mechanism. This is not a protocol difference
-- the wire format and exit codes are identical -- but a transport difference
caused by CMD's architectural limitations.

### 4.1 What CMD Lacks

- **No shell functions.** CMD cannot define a function that shadows a binary
  on `%PATH%`. There is no equivalent to bash's `myapp() { ... }`.
- **No RC file.** CMD does not source any configuration file at startup.
  There is no equivalent to `~/.bashrc` or `~/.zshrc`.

### 4.2 The CMD Transport Workaround

Since CMD cannot use a shell function to capture stderr, shelltalk uses a
three-part mechanism:

1. **Wrapper batch file** (`<name>-wrapper.cmd`) -- Contains the full protocol
   logic. Redirects stderr to a temp file, checks `%errorlevel%`, and acts.
   Uses `endlocal &` to break out of `setlocal` scope and persist changes.

2. **Doskey macro file** (`<name>-macro.cmd`) -- Defines a doskey alias so
   that typing the program name invokes the wrapper instead of the raw binary.

3. **AutoRun registry key** (`HKCU\Software\Microsoft\Command Processor\AutoRun`)
   -- Points to the macro file so the alias is loaded automatically at every
   new CMD session.

The wire format (stderr content + exit code) is identical to all other shells.
Only the *mechanism for capturing stderr* differs.

### 4.3 CMD Wrapper Pseudocode

```batch
@echo off
:: Create a unique temp file
set "_st_tmp=%TEMP%\_st_%RANDOM%_%TIME:~-5,2%%TIME:~-2%.txt"
setlocal enabledelayedexpansion

:: Run the real binary, capture stderr to temp file
myapp.exe %* 2>"%_st_tmp%"
set "_st_code=%errorlevel%"

:: Protocol dispatch (identical logic to bash/zsh/etc.)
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

:: Pass-through
type "%_st_tmp%" 2>nul
set "_st_exit=%_st_code%"
del /q "%_st_tmp%" 2>nul
exit /b %_st_exit%
```

### 4.4 Future v2 CMD Considerations

The v2 prefix-based format is actually *easier* for CMD to handle than v1.
In v1, CMD needs separate `for /f` blocks with different delimiters for env
vars (tokens + `delims==`) and commands (no delims). In v2, a single `for /f`
block reads each line, checks the first two characters via `set /p` or string
slicing, and routes accordingly. The `endlocal &` pattern remains the same
for persisting side effects.


## 5. Error Handling

### 5.1 Client-Side Errors

The C library (`shtl.c`) handles errors before any protocol interaction occurs:

| Error            | Cause                                           | Behavior                                               |
|------------------|-------------------------------------------------|--------------------------------------------------------|
| Pipe buffer full | `st_pipeAppend` cannot allocate enough memory   | `shtl_sendEnvVar`/`shtl_sendCmd` returns `false`       |
| Unknown shell    | `shtl_shellFromName` receives unrecognized name | Returns `SK_unknown`                                   |
| RC file missing  | `shtl_plug` cannot find or create the RC file   | Returns `false`                                        |
| Registry failure | `shtl_plug(SK_cmd)` cannot write to HKCU        | Returns `false`                                        |
| AutoRun conflict | Another tool already owns the AutoRun key       | `shtl_unplug(SK_cmd)` leaves it alone, returns `false` |

When the client returns a non-zero exit code from `main()`, the wrapper treats
it as a normal error exit and forwards any stderr to the terminal.

### 5.2 Receiver-Side Errors

| Error                   | Cause                               | Behavior                                                                       |
|-------------------------|-------------------------------------|--------------------------------------------------------------------------------|
| Malformed env var line  | Line has no `=` delimiter           | Skipped (v1). In v2, opcode "10" lines without `=` are logged and skipped.     |
| Empty stderr buffer     | Exit code 89/90 but no data         | No-op. Wrapper returns 0.                                                      |
| Eval failure            | `eval` of a command line fails      | Shell's native error handling applies. The wrapper does not catch eval errors. |
| Temp file failure (CMD) | Cannot create temp file in `%TEMP%` | Wrapper exits with error code.                                                 |

### 5.3 Safety Guarantees

- **Pass-through is the default.** Any exit code outside the protocol range
  (89, 90, and future 69) results in stderr being printed to the terminal
  unchanged. A program that crashes or exits unexpectedly never silently
  swallows its error output.
- **No partial execution.** The wrapper reads the *entire* stderr buffer
  before processing any instructions. If the program writes partial data
  and crashes (producing a non-protocol exit code), the partial data is
  forwarded to the terminal as-is rather than being partially executed.
- **No state leakage between invocations.** Each run of the client program
  produces an independent protocol exchange. The wrapper has no persistent
  state between calls.


## 6. Security Considerations

### 6.1 Trust Boundary

The protocol trusts the client program completely. The wrapper executes
whatever the client sends -- `eval` for commands, `export` for variables.
There is no authentication, sandboxing, or instruction filtering. This is by
design: the client program is the user's own tool, running from their own
`$PATH`.

### 6.2 Injection Risks

Since the wrapper uses `eval` (bash/zsh/sh) or `Invoke-Expression`
(PowerShell) to execute command instructions, the client must ensure that
command strings are properly constructed. If a client builds command strings
from untrusted input (user filenames, network data, etc.), shell injection
is possible. This is the same risk as any program that constructs shell
commands from external data.

### 6.3 Env Var Values

Env var values in v1 are passed through the shell's `export` mechanism
without escaping. If a value contains shell meta-characters (spaces, quotes,
dollars signs, backticks), the wrapper's `export "$line"` pattern in
bash/zsh may interpret them. The v2 `10|KEY=VALUE` format with the pipe
delimiter provides a cleaner parsing boundary that avoids some of these
ambiguities, but the fundamental trust model remains the same.

### 6.4 File System Permissions

`--plug` and `--unplug` write to and modify the user's shell RC files
(`~/.bashrc`, `~/.zshrc`, etc.). These files are typically owned by the
user. If a malicious program links against shelltalk and calls `shtl_plug()`,
it can append arbitrary lines to the user's RC files (though those lines
would be shell function definitions that ultimately run the malicious binary
-- the attack surface is the same as any program that modifies RC files).

On Windows, `--plug cmd` writes to the HKCU registry. This requires no
special privileges but is scoped to the current user.


## 7. Version Negotiation

There is no explicit version negotiation in the protocol. The version is
implicit in the exit code:

- **Client sends 89 or 90** -> v1 protocol. All current wrappers understand this.
- **Client sends 69** -> v2 protocol. Only v2-aware wrappers understand this.
- **Client sends other** -> No protocol. Pass-through behavior.

This design keeps the protocol stateless. The wrapper does not need to
advertise its version, and the client does not need to probe. If a v2
client runs under a v1 wrapper, the prefixed lines are printed to the
terminal (cosmetically ugly but harmless). If a v1 client runs under a v2
wrapper, the v2 wrapper recognizes codes 89 and 90 and uses the v1 parsing
path.

A future version could add explicit negotiation (e.g., a handshake on first
invocation that stores the wrapper version in a guard variable), but the
implicit approach is sufficient for the current design goals.


## 8. Testing the Protocol

### 8.1 Test Directives (v1)

The reference `main.c` implements a test syntax for exercising the protocol
from the command line:

| Directive     | Protocol Action                               | Exit Code |
|---------------|-----------------------------------------------|-----------|
| `=KEY:VALUE`  | `shtl_sendEnvVar("KEY", ..., "VALUE", ...)`   | 89        |
| `^COMMAND`    | `shtl_sendCmd("COMMAND", ...)`                | 90        |
| `= KEY:VALUE` | Same as `=KEY:VALUE` (standalone prefix form) | 89        |
| `^ COMMAND`   | Same as `^COMMAND` (standalone prefix form)   | 90        |

Examples (requires shell integration to be active via `--plug`):

```bash
$ ./shtl =MY_VAR:hello
$ echo $MY_VAR
hello

$ ./shtl ^'cd /tmp'
$ pwd
/tmp

$ ./shtl =A:1 =B:2
$ echo $A $B
1 2

$ ./shtl =A:1 ^'cd /tmp'
# A is discarded, cd /tmp takes effect
```

### 8.2 Manual Wire Inspection

To see the raw protocol bytes on stderr, bypass the wrapper by running the
binary directly with `command`:

```bash
$ command ./shtl =TEST:value 2>/dev/tty
# stdout: (none)
# stderr: TEST=value
# exit code: 89
```

Or capture stderr explicitly:

```bash
$ err=$(command ./shtl =TEST:value 2>&1 1>/dev/tty); echo "exit=$? stderr=$err"
exit=89 stderr=TEST=value
```


## 9. Protocol Summary

```
  ╔══════════════════════════════════════════════════════════════╗
  ║                      ShellTalk Protocol                      ║
  ╠══════════════════════════════════════════════════════════════╣
  ║                                                              ║
  ║  Transport:  stderr (instructions) + exit code (dispatch)    ║
  ║  Framing:    newline-separated lines                         ║
  ║  Encoding:   UTF-8 text                                      ║
  ║                                                              ║
  ╠══════════════════════════════════════════════════════════════╣
  ║  V1 (current)                                                ║
  ║  ┌──────────┬──────────────────────────────┬───────────────┐ ║
  ║  │ Exit 89  │ KEY=VALUE lines              │ export vars   │ ║
  ║  │ Exit 90  │ command lines                │ eval cmds     │ ║
  ║  │ Other    │ (any stderr content)         │ pass-through  │ ║
  ║  └──────────┴──────────────────────────────┴───────────────┘ ║
  ║                                                              ║
  ╠══════════════════════════════════════════════════════════════╣
  ║  V2 (planned)                                                ║
  ║  ┌──────────┬──────────────────────────────┬───────────────┐ ║
  ║  │ Exit 69  │ NN|payload lines             │ unified disp. │ ║
  ║  │          │  10|KEY=VALUE                │ set env var   │ ║
  ║  │          │  20|command                  │ eval cmd      │ ║
  ║  │          │  30|message                  │ log output    │ ║
  ║  │          │  ...                         │ extensible    │ ║
  ║  └──────────┴──────────────────────────────┴───────────────┘ ║
  ║                                                              ║
  ╚══════════════════════════════════════════════════════════════╝
```
