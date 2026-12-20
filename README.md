# ShellTalk

ShellTalk is a C library that lets a CLI/TUI program talk back to the
calling shell. Your program writes environment variables and shell
commands through stderr; a thin shell wrapper intercepts them and acts
on them in the parent shell's own context. The user just runs your
program and their shell session mutates in place - no eval hacks, no
temp files, no subshell tricks.

It defines a real wire protocol (stderr + exit code 69) for
parent-shell communication, supports six shells, and is a C99,
zero-dependency, drop-in single-header library.

## Features

- Set env vars, run commands, create/remove files and more in the
  parent shell from any C CLI program
- Supports bash, zsh, sh (POSIX), fish, PowerShell, and Windows CMD
- Cross-platform: Linux, macOS, Windows (MSVC and MinGW)
- C99, zero external dependencies
- Drop-in single-header library: copy `inc/shelltalk.h`, include twice
- Safe, marker-based install/unplug that never corrupts adjacent RC
  file config

## How It Works

```
Your Program
    │
    ├── stdout ───> Terminal  (normal output, untouched)
    ├── stderr ───> Wrapper   (NN|payload instruction lines)
    └ exit code ──> Wrapper   (69 = parse & execute, else pass-through)
```

The wrapper function (installed into your shell's RC file) shadows the
real binary. When the user types `myapp`, the wrapper runs the binary,
captures stderr, and inspects the exit code:

- **Exit 69**: parse stderr as `NN|payload` instruction lines and
  execute them (export vars, run `cd`, etc.) in the parent shell.
- **Any other code**: forward stderr to the terminal unchanged.

Because the wrapper runs in the shell's own context - not a
subprocess - changes like `cd` or `export KEY=val` persist after your
program exits.

## Quick Start

```bash
# 1. Regenerate the amalgamation and shell sources
make generate

# 2. Build
make build

# 3. Install into your shell (one time per shell)
./bin/shtl p:shtl:bash
```

Then in a new shell session, `myapp` is wired up and can mutate your
shell. Remove it anytime with `./bin/shtl u:shtl:bash`.

## Using Shelltalk in your project

Only the generated `inc/shelltalk.h` is the public library. Copy it
into your project and include it **twice** in the same `.c` file:

```c
/* 1. Configuration macros go here, BEFORE the first include. */
#define SHTL_NAME "myapp"

#include "shelltalk.h"   // first include - declarations only

/* 2. Your application code goes here. */

#define SHELLTALK_C 1    // enables the implementation section

#include "shelltalk.h"   // second include - implementation
```

Rules:

- Both includes must be in the same translation unit, in this order.
- All config macros must be defined before the first include.
- Never include any `inc/shelltalk/*.h` file directly; always go
  through the generated `shelltalk.h`.

### Minimal example

```c
#define SHTL_NAME "myapp"
#define SHTL_UNIQUE "MY"

#include "shelltalk.h"

int main(int argc, char* argv[]) {
    int ret;
    if (shtlArgs(argc, argv, &ret))
        return ret;   // shelltalk handled a built-in command

    // --- your program logic --- //

    // Set an env var in the parent shell
    shtStVar(SHSL("PROJECT"), SHSL("/home/user/src"));

    // Change the parent shell's working directory
    shtCmd(SHSL("cd /home/user/src"));

    // --- end --- //

    return shtlEnd(0);
}

#define SHELLTALK_C 1
#include "shelltalk.h"
```

`shtlArgs` automatically resolves your program's absolute path at
startup, so the `|%program%|` placeholder in setup lines is replaced
with the real path before being written to RC files.

## Built-in commands (shtlArgs)

`shtlArgs(argc, argv, &ret)` checks `argv[1]` against built-in flag
prefixes and handles them completely. Call it at the very top of
`main()`.

| Flag prefix      | Action                         |
| ---------------- | ------------------------------ |
| `shtl:<shell>`   | Print init template            |
| `p:shtl:<shell>` | Install shell integration      |
| `u:shtl:<shell>` | Remove shell integration       |

The shell name can also be the next argument: `shtl: bash`,
`p:shtl: bash`, `u:shtl: bash`.

Return value:

- **1** - a built-in command was recognized and handled. Return
  `*ret` immediately.
- **0** - `argv[1]` is not a shelltalk command. Proceed with your own
  argument parsing.

Supported shells:

| Argument               | Shell        | RC file                      |
| ---------------------- |------------- | ---------------------------- |
| `sh` or `posix`        | POSIX sh     | `~/.shrc` / `~/.profile`     |
| `bash`                 | Bash         | `~/.bashrc`                  |
| `zsh`                  | Zsh          | `~/.zshrc`                   |
| `fish`                 | Fish         | `~/.config/fish/config.fish` |
| `powershell` or `pwsh` | PowerShell   | `$PROFILE`                   |
| `cmd`                  | Windows CMD  | `$USERPROFILE\init.cmd`      |

## Sending instructions

Queue instructions into the internal buffer, then flush with
`shtlEnd(0)`.

### Environment variables (opcode 10)

```c
shtStVar(SHSL("MY_VAR"), SHSL("hello"));
shtStVar(SHSL("EDITOR"), SHSL("vim"));
```

### Unset env var (opcode 11)

```c
shtUnVar(SHSL("TEMP_VAR"));
```

### PATH manipulation (opcodes 12/13)

```c
shtApPath(SHSL("/opt/bin"));   // append to PATH
shtPpPath(SHSL("/usr/local")); // prepend to PATH
```

### Raw commands (opcode 20)

```c
shtCmd(SHSL("cd /tmp"));
shtCmd(SHSL("alias ll='ls -la'"));
```

### Cross-shell cd (opcode 21)

```c
shtCd(SHSL("/home/user/projects"));
```

### File/directory operations (opcodes 22-27)

```c
shtMkDir(SHSL("/tmp/mydir"));
shtMkFile(SHSL("/tmp/myfile.txt"));
shtCopy(SHSL("src"), SHSL("dest"));
shtMove(SHSL("old"), SHSL("new"));
shtRmDir(SHSL("/tmp/mydir"));
shtRmFile(SHSL("/tmp/myfile.txt"));
```

### User-facing output (opcodes 30-34)

```c
shtInfo(SHSL("operation completed"));
shtWarning(SHSL("deprecated setting"));
shtError(SHSL("something went wrong"));
shtSuccess(SHSL("done"));
shtFmtError(SHSL("module"), SHSL("errno:message"), 42);
```

## shtlEnd and shtlKill

`shtlEnd(int code)` ends shelltalk and returns the exit code you return
from `main()`:

- **`code != 0`**: returns `code` as-is. No pipe flush. Queued
  instructions are discarded.
- **`code == 0`**: writes the accumulated pipe buffer to stderr, then
  returns exit code 69. The wrapper intercepts this and reads the data.
- **Pipe empty, `code == 0`**: returns 0. No stderr write. This is the
  common case when your program runs normally without sending anything.

```c
// Normal run, nothing sent
return shtlEnd(0); // returns 0

// Instructions sent
shtStVar(SHSL("X"), SHSL("1"));
return shtlEnd(0); // writes "10|X=1\n" to stderr, returns 69

// Error
return shtlEnd(1); // returns 1, no pipe flush
```

`shtlKill()` releases all internal state (bump arena, pipe buffer)
without exiting or flushing. Use it when your program will no longer
communicate with the parent shell and wants to free memory before
continuing with other work.

```c
shtlKill();
```

## Supported shells

ShellTalk ships with a dedicated init script per shell. The generator
embeds these into the C library.

Supported Shells:

 - bash
 - zsh
 - sh
 - fish
 - pwsh
 - cmd

## Configuration macros

Defaults live in `inc/shelltalk/shells.h` and are `#ifndef`-guarded,
so define your values **before** the first `#include "shelltalk.h"`.

| Macro                     | Default         | Purpose                         |
| ------------------------- | --------------- | ------------------------------- |
| `SHTL_NAME`               | `"shtl"`        | Program / wrapper name (unique) |
| `SHTL_UNIQUE`             | `"ST"`          | Unique tag for `SHTL_MARKER`    |
| `SHTL_FLAG_START`         | `"shtl:"`       | Init/flag CLI prefix            |
| `SHTL_FLAG_END`           | `"e:shtl:"`     | Flag block end suffix           |
| `SHTL_FLAG_PLUG`          | `"p:shtl:"`     | Plug (install) CLI prefix       |
| `SHTL_FLAG_UNPLUG`        | `"u:shtl:"`     | Unplug (remove) CLI prefix      |
| `SHTL_END_MSG`            | `"..."`         | Message printed on clear        |
| `SHTL_ADD_MARKERS`        | `0`             | 0/1: tag RC-file lines          |
| `SHTL_MARKER`             | `"S<ST>T"`      | Tag appended to RC-file lines   |
| `SHTL_PROGRAM_IS_RUNTIME` | `1`             | Runtime placeholder vs literal  |
| `SHTL_PROGRAM`            | `\|%program%\|` | Program path placeholder        |

`SHTL_NAME` and `SHTL_UNIQUE` must be unique to avoid collisions with
other shelltalk-based tools.

## Build

```bash
make            # build bin/shtl (default target)
make build      # alias
make generate   # regenerate inc/shelltalk.h and src/shells.c
make clean      # remove bin/shtl
make help       # list targets
```

Or generate and compile manually:

```bash
python scripts/gen-shells.c.py
python scripts/gen-shelltalk.h.py
gcc -Iinc -o bin/shtl src/main.c
```

## Protocol summary

ShellTalk v2 uses exit code **69** with `NN|payload` lines on stderr.
Stdout goes straight to the terminal (for TUI rendering); stderr is the
private control channel. Each line is a two-digit opcode plus a pipe and
payload, e.g. `10|KEY=val` (set env var) or `20|cd /tmp` (run command).

The wrapper parses stderr when it sees exit code 69 and executes each
instruction in the parent shell. Any other exit code passes stderr
through unchanged.

See [docs/protocol.md] for the full wire specification, [docs/USAGE.md]
for the complete API reference, [docs/WHAT.md] for the technical
reference, and [docs/WHY.md] for the design rationale.

## License

[GPLv3](LICENSE)

# End of Document

**What really happens?** \
Your program writes to stderr. The shell listens. Suddenly your CLI can 
`cd`, `export`, and `alias` in the parent shell. No hacks, just a protocol.
