# ShellTalk Protocol Specification

This document defines the wire protocol that ShellTalk uses to communicate
between a CLI program (the **client**) and the calling shell's wrapper
function (the **receiver**). The protocol is the foundation of the
entire library - every shell integration, every env var export, every
command execution flows through it.

## 1. Transport

The protocol uses **stderr** as the control channel and the **process exit
code** as the dispatch signal. Stdout is reserved for the program's normal
output (TUI rendering, text output, etc.) and is never part of the protocol.

```
  Client (your C program)
    │
    ├───  stdout  ───> Terminal  (terminal, never intercepted by protocol)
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

## 2. Version 2 - Current Protocol

Version 2 removes the single-instruction limitation of v1 by introducing a
type-prefixed line format and a unified exit code. This allows mixing env var
exports, command executions, and other instruction types in a single
invocation.

### 2.1 Design Goals

- **Multiple instruction types in one pipe.** Send env vars and commands
  (and future instruction types) in the same invocation without restriction.
- **Extensible opcode space.** A two-digit prefix system provides room for
  current and future instruction categories without breaking older wrappers.
- **Simple parsing.** Each line is self-describing. The wrapper reads the
  two-digit prefix and routes the line to the appropriate handler. No state
  machine, no framing protocol, no length headers.

### 2.2 Exit Code Dispatch

All v2 instructions use exit code **69** (`SHTC_RETURN`) regardless of
instruction type. The type information is carried in the line prefix, not
the exit code.

| Exit Code | Constant      | Meaning           | Wrapper Action                     |
|-----------|---------------|-------------------|------------------------------------|
| 69        | `SHTC_RETURN` | V2 protocol       | Parse stderr as `NN|payload` lines |
| Other     | --            | Normal/error exit | Forward stderr to terminal as-is   |

### 2.3 Wire Format

Each instruction line is prefixed with a two-digit opcode followed by a pipe
character `|`:

```
NN|payload\n
```

Where `NN` is the opcode and `payload` is the instruction data (format depends
on the opcode). Lines are newline-separated.

Example - mixed env var and command in one invocation:

```
10|PATH=/opt/bin:/usr/bin
10|EDITOR=vim
20|cd /home/user/projects
20|echo "Switched directory"
```

### 2.4 Opcode Allocation

Opcodes use a two-digit decimal number. The first digit identifies the
**category**, the second digit identifies the **specific operation** within
that category.

```
  Category 0x - Internal / Meta
    00  Ping                    (health check, no-op)
    01  Self-uninstall          (wrapper removes itself from session)
    02  Self-update             (reload init script)

  Category 1x - Environment Variables
    10  Set env var             "10|KEY=VALUE"
    11  Unset env var           "11|KEY"
    12  Append to PATH          "12|/opt/bin"
    13  Prepend to PATH         "13|/opt/bin"
    14  Write var to file       "14|KEY:/path/to/file"
    15  Reload env from file    "15|/path/to/file"

  Category 2x - Shell Commands
    20  Raw command             "20|cd /tmp && ls"
    21  Cross-shell cd          "21|/home/user/projects"
    22  Make directory          "22|/tmp/mydir"
    23  Create file             "23|/tmp/myfile.txt"
    24  Remove directory        "24|/tmp/mydir"
    25  Remove file             "25|/tmp/myfile.txt"
    26  Copy                    "26|src dest"
    27  Move / Rename           "27|old new"

  Category 3x - User-Facing Output
    30  Raw error to stderr     "30|error message text"
    31  Formatted error         "31|module:errno:message"
    32  Warning                 "32|warning text"
    33  Info                    "33|info text"
    34  Success                 "34|operation completed"
```

### 2.5 Wrapper Dispatch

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

### 2.6 Error Handling

Category 3x opcodes provide user-facing output from the client to the shell:

- **30** Raw error message printed to stderr
- **31** Formatted error with title, message, and code
- **32** Warning message
- **33** Info message
- **34** Success message

These let a CLI program surface status back to the user's terminal through
the same stderr control channel.

### 2.7 Per-Shell Receiver Behavior

All shells follow the same logical flow but implement it in their own syntax:

| Step            | bash / zsh / POSIX sh      | fish                | PowerShell                      | CMD                        |
|-----------------|----------------------------|---------------------|---------------------------------|----------------------------|
| Capture stderr  | `2>&1 1>/dev/tty`          | `2>&1 >/dev/tty`    | `RedirectStandardError`         | `2>"%_st_tmp%"`            |
| Read exit code  | `$?`                       | `$status`           | `$global:LASTEXITCODE`          | `%errorlevel%`             |
| Export env var  | `export "$line"`           | `set -gx $key $val` | `Set-Item "Env:$var" $val`      | `endlocal & set "%%a=%%b"` |
| Execute command | `eval "$cmd"`              | `eval "$cmd"`       | `Invoke-Expression $cmd`        | `endlocal & %%i`           |
| Pass-through    | `printf '%s\n' "$buf" >&2` | `echo $buf >&2`     | `$host.ui.WriteErrorLine($buf)` | `type "%_st_tmp%"`         |

## 3. Version 1 - Previous Protocol (removed)

Version 1 used exit codes **89** (`SHLT_ENV_CODE`) and **90**
(`SHLT_EXE_CODE`), with only **one instruction type per invocation**. If you
called an env-var function followed by a command function, the pipe was reset
and only the last type survived.

### 3.1 Exit Code Dispatch (v1)

| Exit Code | Constant        | Meaning              | Wrapper Action                                              |
|-----------|-----------------|----------------------|-------------------------------------------------------------|
| 89        | `SHLT_ENV_CODE` | Env var instructions | Parse each line as `KEY=VALUE`, export in shell             |
| 90        | `SHLT_EXE_CODE` | Command instructions | Parse each line as a shell command, execute via `eval`      |
| 0         | (default)       | No instructions      | No action. Stderr is not captured for protocol use.         |
| Other     | --              | Normal/error exit    | Forward captured stderr to terminal as-is, return exit code |

### 3.2 Wire Format (v1)

Instructions were sent as newline-separated text lines on stderr, **without**
an opcode prefix:

**Environment variables (exit code 89):**

```
KEY=VALUE\n
KEY2=VALUE2\n
```

**Commands (exit code 90):**

```
command text\n
another command\n
```

### 3.3 Single-Instruction Limitation (v1)

**In v1, only one instruction type could be sent per invocation.** The client
library enforced this at the C level: the internal pipe buffer tracked which
instruction type was written first. If you called `sendEnvVar()` followed by 
`sendCmd()` (or vice versa), the second call reset the pipe and started fresh
with the new instruction type. Only calls of the same type were appended.

This meant you could send multiple env vars in one run, or multiple commands
in one run, but not a mix of both:

```c
  sendEnvVar("A", "1");    // pipe: "A=1\n"        code: 89
  sendEnvVar("B", "2");    // pipe: "A=1\nB=2\n"   code: 89

  sendCmd("cd /tmp");      // pipe: "cd /tmp\n"    code: 90
                           // previous env vars DISCARDED

  sendEnvVar("C", "3");    // pipe: "C=3\n"        code: 89
                           // previous command DISCARDED
```

This was a protocol-level constraint, not an implementation shortcut. The v1
wrapper had no mechanism to distinguish instruction types within a single
stderr stream - it relied entirely on the exit code to decide how to parse.

V1 has been removed. V2 (exit code 69, `NN|payload` format) is the only
protocol supported by the current library. A v1 client running under a v2
wrapper will have its exit code 89 or 90 fall through to pass-through; a v2
client is not compatible with a v1 wrapper.

## 4. CMD Special Cases

CMD (Windows Command Prompt) is the only supported shell that requires a
fundamentally different transport mechanism. This is not a protocol
difference - the wire format and exit codes are identical - but a
transport difference caused by CMD's architectural limitations.

### What CMD Lacks

- **No shell functions.** CMD cannot define a function that shadows a
  binary on `%PATH%`. There is no equivalent to bash's `myapp() { ... }`.
- **No RC file.** CMD does not source any configuration file at startup.
  There is no equivalent to `~/.bashrc` or `~/.zshrc`.

### The CMD Transport Workaround

Since CMD cannot use a shell function to capture stderr, shelltalk uses
init.cmd registered via the Windows AutoRun registry value:

**Registry:** `HKCU\Software\Microsoft\Command Processor\AutoRun`
set to `call "<home>\init.cmd"`

This makes every CMD session source `<home>\init.cmd`, which defines the
shelltalk wrapper. Inline scripts from AutoRun are written to init.cmd
prefixed with `@echo off`.

The wire format (stderr content + exit code) is identical to all other
shells. Only the *mechanism for capturing stderr* differs.

## 5. Error Handling

### 5.1 Client-Side Errors

The C library handles errors before any protocol interaction occurs:

| Error            | Cause                                           | Behavior                                                     |
|------------------|-------------------------------------------------|--------------------------------------------------------------|
| Pipe buffer full | Internal buffer cannot allocate enough memory   | Instruction function returns failure                         |
| Unknown shell    | `shtlShellFrom` receives unrecognized name      | Returns `ShellKind_Unknown`                                  |
| RC file missing  | `shtlPlug` cannot find or create the RC file    | Returns `ShtlErr_FailedToSetup`                              |
| Registry failure | `shtlPlug(ShellKind_Cmd)` cannot write to HKCU  | Returns `ShtlErr_FailedToSetup`                              |
| AutoRun conflict | Another tool already owns the AutoRun key       | `shtlUnplug(ShellKind_Cmd)` leaves it alone, returns failure |

When the client returns a non-zero exit code from `main()`, the wrapper
treats it as a normal error exit and forwards any stderr to the terminal.

### 5.2 Receiver-Side Errors

| Error                   | Cause                               | Behavior                                                                       |
|-------------------------|-------------------------------------|--------------------------------------------------------------------------------|
| Malformed env var line  | Line has no `=` delimiter           | Skipped (v1). In v2, opcode "10" lines without `=` are logged and skipped.     |
| Empty stderr buffer     | Exit code 69 but no data            | No-op. Wrapper returns 0.                                                      |
| Eval failure            | `eval` of a command line fails      | Shell's native error handling applies. The wrapper does not catch eval errors. |
| Temp file failure (CMD) | Cannot create temp file in `%TEMP%` | Wrapper exits with error code.                                                 |

### 5.3 Safety Guarantees

- **Pass-through is the default.** Any exit code outside the protocol range
  (69) results in stderr being printed to the terminal unchanged. A program
  that crashes or exits unexpectedly never silently swallows its error output.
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
whatever the client sends - `eval` for commands, `export` for variables.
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

Env var values in are passed through the shell's `export` mechanism
without escaping. If a value contains shell meta-characters (spaces, quotes,
dollars signs, backticks), the wrapper's `export "$line"` pattern in
bash/zsh may interpret them. The `10|KEY=VALUE` format with the pipe
delimiter provides a cleaner parsing boundary that avoids some of these
ambiguities, but the fundamental trust model remains the same.

### 6.4 File System Permissions

`p:shtl:` and `u:shtl:` write to and modify the user's shell RC files
(`~/.bashrc`, `~/.zshrc`, etc.). These files are typically owned by the
user. If a malicious program links against shelltalk and calls `shtlPlug()`,
it can append arbitrary lines to the user's RC files (though those lines
would be shell function definitions that ultimately run the malicious binary
- the attack surface is the same as any program that modifies RC files).

On Windows, `p:shtl:cmd` writes to the HKCU registry. This requires no
special privileges but is scoped to the current user.

## 7. Version Negotiation

There is no explicit version negotiation in the protocol. The version is
implicit in the exit code:

- **Client sends 69** -> v2 protocol (current). Only v2-aware wrappers
  understand this.
- **Client sends other** -> No protocol. Pass-through behavior.

This design keeps the protocol stateless. The wrapper does not need to
advertise its version, and the client does not need to probe.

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
  ║  V2 (current)                                                ║
  ║  ┌──────────┬──────────────────────────────┬───────────────┐ ║
  ║  │ Exit 69  │ NN|payload lines             │ unified disp. │ ║
  ║  │          │  10|KEY=VALUE                │ set env var   │ ║
  ║  │          │  20|command                  │ eval cmd      │ ║
  ║  │          │  30|message                  │ log output    │ ║
  ║  │          │  ...                         │ extensible    │ ║
  ║  └──────────┴──────────────────────────────┴───────────────┘ ║
  ║                                                              ║
  ╠══════════════════════════════════════════════════════════════╣
  ║  V1 (removed)                                                ║
  ║  Exit 89 / 90, single instruction type per invocation        ║
  ║                                                              ║
  ╚══════════════════════════════════════════════════════════════╝
```
