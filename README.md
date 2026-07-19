# ShellTalk

A tiny C library that sits between your CLI program and the user's shell,
letting them talk to each other through stderr.

It's the first library to define a real **wire protocol** for
parent-shell communication -- not eval hacks, not temp files, not
subshell tricks. Your program writes env vars and commands to stderr;
a thin shell wrapper intercepts them and acts on them. The user just
runs your program and their shell session mutates in place.

## Features

- Set env vars in the parent shell from any C CLI program
- Run arbitrary commands in the parent shell on exit
- Supports bash, zsh, sh (POSIX), fish, PowerShell, and cmd
- Cross-platform: Linux, macOS, Windows (MSVC and MinGW)
- C99, zero external dependencies
- STB-style single-header library -- `#define SHTL_IMPLEMENTATION` and go
- One-line install: `./bin/shtl --plug bash`

## How It Works

ShellTalk uses a stderr-based protocol. A thin shell wrapper intercepts your
program's stderr and exit code, then takes the appropriate action.

```
  Your Program
    ║
    ╠══ stdout ══════⇒ Terminal (normal output, untouched)
    ║
    ╠══ stderr ══════⇒ Shell wrapper (KEY=VALUE lines, command lines)
    ║
    ╠══ exit 89 ═════⇒ Wrapper: export captured env vars
    ╠══ exit 90 ═════⇒ Wrapper: execute captured commands
    ╠══ exit  0 ═════⇒ Wrapper: do nothing
    ║
    ╚══ exit !89 and !90 ═⇒ Wrapper: do nothing
```

To send an env var, write `KEY=VALUE\n` to stderr and exit with code 89.
To run a command, write the command text to stderr and exit with code 90.
The library handles all of this behind two functions: `shtl_sendEnvVar` and
`shtl_sendCmd`.

## Supported Shells

| Shell      | File                  | Status    |
|------------|-----------------------|-----------|
| bash       | `init-bash.sh`        | Supported |
| zsh        | `init-zsh.sh`         | Supported |
| sh (POSIX) | `init-posix.sh`       | Supported |
| fish       | `init-fish.fish`      | Supported |
| PowerShell | `init-powershell.ps1` | Supported |
| cmd        | `init-cmd.bat`        | Supported |

## Quick Start

```bash
# 1. Generate shelltalk.h from the template and init scripts
python shelltalk_gen.py

# 2. Build
gcc -std=c99 -Wall -Wextra -o bin/shtl src/main.c src/shtl/shtl.c

# 3. Install into your shell session (one time per shell)
./bin/shtl --plug bash
```

### Using shelltalk in your project

Copy the `shtl/` folder into your project:

```
your-project/
  src/
    shtl/
      shelltalk.h        // generated header (macros, init templates)
      shtl.h             // public API (9 functions)
      shtl.c             // library implementation
      shtl_config.h      // YOUR config -- edit this
    main.c
```

Edit `shtl_config.h` and set at least these three macros (all must be
unique across programs on the same system):

```c
#define SHTL_NAME             "myapp"       // wrapper function name
#define SHTL_GUARD            "_MYAPP_SHELLTALK"  // re-source guard
#define SHTL_LINE_END_MARKER  "<MYAPP>"     // RC file uninstall tag
```

Then include and use:

```c
#define SHTL_IMPLEMENTATION
#include "shtl/shelltalk.h"

int main(int argc, char **argv) {
    int ret;
    if (shtl_handleArgs(argc, argv, &ret))
        return ret;

    // Set env var in the parent shell
    shtl_sendEnvVar("MY_VAR", 6, "hello", 5);

    // Run a command in the parent shell
    shtl_sendCmd("cd /tmp", 7);

    return shtl_exit(0);
}
```

Compile:

```bash
gcc -std=c99 -Wall -Wextra -o myapp src/main.c
```

## Building

### GCC / Clang (Linux, macOS, MinGW)

```bash
python shelltalk_gen.py
gcc -std=c99 -Wall -Wextra -o bin/shtl src/main.c src/shtl/shtl.c
```

### MSVC (Windows)

```powershell
python shelltalk_gen.py
cl /W4 src/main.c src/shtl/shtl.c /link advapi32.lib
```

### Building your own project (STB-style)

```bash
gcc -std=c99 -Wall -Wextra -o myapp src/main.c
```

### Building your own project (separate compilation)

```bash
gcc -std=c99 -Wall -Wextra -o myapp src/main.c src/shtl/shtl.c
```

## Project Structure

```
shelltalk/
  bin/
    shtl.exe               # Ouput binary
  configs/
    init-bash.sh           #  Shell wrapper for bash
    init-posix.sh          #  Shell wrapper for sh / POSIX shells
    init-zsh.sh            #  Shell wrapper for zsh
    init-fish.fish         #  Shell wrapper for fish
    init-powershell.ps1    #  Shell wrapper for PowerShell
    init-cmd.bat           #  Shell wrapper for cmd
    shelltalk.h.template   #  Template consumed by the code generator
  docs/
    WHY.md                 #  Design rationale
    WHAT.md                #  Technical reference
    protocol.md            #  Wire protocol specification
    USAGE.md               #  Detailed usage guide
  src/
    shtl/
      shelltalk.h          #  Generated header (macros, init templates, setup lines)
      shtl.h               #  Public API (9 functions)
      shtl.c               #  Library implementation
      shtl_config.h        #  Your configuration (edit this)
    shelltalk_gen.py       #  Code generator: produces shelltalk.h
    main.c                 #  Entry point / CLI example
  Makefile                 #  Build system
```

### Public API

| Function             | Purpose                                                   |
|----------------------|-----------------------------------------------------------|
| `shtl_shellFromName` | Look up a shell enum from its name string                 |
| `shtl_sendEnvVar`    | Queue an env var to be exported to the parent shell       |
| `shtl_sendCmd`       | Queue a command to be run in the parent shell             |
| `shtl_handleArgs`    | Process `--init`, `--plug`, `--unplug` CLI flags          |
| `shtl_exit`          | Flush queued items and return the correct exit code       |
| `shtl_exitNow`       | Flush and call `exit()` (for deep call stacks)            |
| `shtl_initScript`    | Copy the init script text for a given shell into a buffer |
| `shtl_plug`          | Write shell integration to the user's shell config        |
| `shtl_unplug`        | Remove shell integration from the user's shell config     |

### Required Macros

These three must always be set to unique values in `shtl_config.h`:

| Macro                  | Purpose                                                       |
|------------------------|---------------------------------------------------------------|
| `SHTL_NAME`            | Program name. Becomes the shell wrapper function name.        |
| `SHTL_GUARD`           | Shell variable that prevents re-definition on re-source.      |
| `SHTL_LINE_END_MARKER` | Tag on every RC file line. Used by `--unplug` to strip lines. |

See [USAGE.md](docs/USAGE.md) for the full macro reference.

## Limitations

In the current protocol version (v1), only one **kind** of instruction can be
sent per invocation. If you send env vars, you cannot also send commands in the
same run. The C library enforces this at the buffer level: calling a different
instruction type resets the pipe and starts fresh.

```c
shtl_sendEnvVar("A", 1, "1", 1);   // pipe: "A=1\n"              exit code: 89
shtl_sendEnvVar("B", 1, "2", 1);   // pipe: "A=1\nB=2\n"         exit code: 89

shtl_sendCmd("cd /tmp", 7);        // pipe reset -> "cd /tmp\n"  exit code: 90
                                   // A and B are DISCARDED

shtl_sendEnvVar("C", 1, "3", 1);   // pipe reset -> "C=3\n"      exit code: 89
                                   // cd /tmp is DISCARDED
```

This is a protocol-level constraint. The v1 wrapper has no mechanism to
distinguish instruction types within a single stderr stream -- it relies
entirely on the exit code (89 vs 90) to decide how to parse.

**Planned in v2:** A unified exit code (69) with type-prefixed lines
(`10|KEY=VALUE` for env vars, `20|command` for commands) will allow mixing
multiple instruction kinds in a single invocation. See [Protocol](docs/protocol.md)
for the full v2 specification.

## Documentation

- [Protocol](docs/protocol.md) -- Wire protocol specification (v1 + v2 planned)
- [WHY.md](docs/WHY.md) -- Design rationale and motivation
- [WHAT.md](docs/WHAT.md) -- Technical reference
- [USAGE.md](docs/USAGE.md) -- Detailed usage guide

## License

[GPLv3](LICENSE)

### Important: Liability Disclaimer

**THIS SOFTWARE IS PROVIDED "AS IS" WITHOUT ANY WARRANTY.** 
The author assumes NO responsibility for any damage, security breaches, or legal issues arising from its use. 
You are fully responsible for how you use this tool.
See the [LICENSE](LICENSE) file for full legal terms.

# End of Document

**What really happens?** \
Your program writes to stderr. The shell listens. Suddenly your CLI can `cd`, `export`, and `alias` in the parent shell. No hacks, just a protocol.
