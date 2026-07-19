# shelltalk -- Usage Guide

shelltalk is a C library that lets CLI programs communicate back to the
calling shell.
Your program writes environment variables and shell commands through stderr; a shell wrapper function intercepts them
and acts on them.

This document covers every public function with working examples.

---

## 1. Quick Start

### Step 1 -- Drop the `shtl/` folder into your project

```
your-project/
  src/
    shtl/
      shelltalk.h        // generated header (macros, init templates)
      shtl.h             // public API declarations
      shtl.c             // library implementation
      shtl_config.h      // YOUR config -- edit this
    main.c
```

Copy the `shtl/` folder from the shelltalk repo. All four files stay
together -- no scattered headers, no separate include directories.

### Step 2 -- Edit `shtl_config.h`

```c
// shtl_config.h -- shelltalk configuration
// Edit this file.  It is included by both shelltalk.h and shtl.c,
// so your macros are visible to every translation unit.

#ifndef SHTL_CONFIG_H
#define SHTL_CONFIG_H

#define SHTL_NAME             "myapp"
#define SHTL_VERSION          "2.0.0"
#define SHTL_GUARD            "_MYAPP_SHELLTALK"
#define SHTL_START_MARKER     ">>> myapp 2.0.0 >>>"
#define SHTL_END_MARKER       "<<< myapp 2.0.0 <<<"
#define SHTL_LINE_END_MARKER  "<MYAPP>" // MUST be unique
#define SHTL_ENV_CODE         89
#define SHTL_EXE_CODE         90
#define SHTL_CLEAR_CMD        "--clear"
#define SHTL_CLEAR_MSG        "myapp: shell integration removed"
#define SHTL_INIT_CMD         "--init"
#define SHTL_PLUG_IN_CMD      "--plug"
#define SHTL_PLUG_OUT_CMD     "--unplug"

#endif // SHTL_CONFIG_H
```

**Three macros are critical and must always be unique:**

- **`SHTL_NAME`** -- the program name. This becomes the shell wrapper
  function name and appears in RC file markers. If two programs on the
  same system both use `"shtl"`, their shell integrations collide.

- **`SHTL_GUARD`** -- the shell variable that prevents the wrapper
  function from being redefined on every RC file re-source. If two
  programs share the same guard (e.g. `"_SHELL_TALK_INIT"`), the second
  program's wrapper will be silently skipped because the guard is
  already set by the first.

- **`SHTL_LINE_END_MARKER`** -- the tag on every line of the setup
  block in RC files.  `--unplug` strips lines by matching this marker.
  If two programs share the same marker, `--unplug` from one strips
  the other's lines too.

### Step 3 -- Include and use

**STB-style (single file, `#include` everything):**

```c
#define SHTL_IMPLEMENTATION
#include "shtl/shelltalk.h"

int main(int argc, char* argv[]) {
    int ret;
    if (shtl_handleArgs(argc, argv, &ret))
        return ret;

    printf("Hello from myapp!\n");
    return shtl_exit(0);
}
```

Compile as a single translation unit:

```bash
gcc -std=c99 -Wall -Wextra -o myapp src/main.c
```

**Separate compilation (link `shtl.c` as its own object):**

```c
#include "shtl/shelltalk.h"

int main(int argc, char* argv[]) {
    int ret;
    if (shtl_handleArgs(argc, argv, &ret))
        return ret;

    printf("Hello from myapp!\n");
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

### Step 4 -- Install and run

```bash
./myapp --plug bash
myapp
Hello from myapp!
```

**Protocol limitation:** In the current protocol version (v1), only one
kind of instruction can be sent per invocation -- you can send multiple
env vars, or multiple commands, but not a mix of both in the same run.
Calling a different instruction type resets the pipe. See the full
specification in [protocol.md](protocol.md).

---

## 2. Two Include Modes

shelltalk supports two ways to include the library.
Both read macros from `shtl_config.h`, so your configuration is always shared between the header and the implementation
regardless of which mode you choose.

### STB-style (`SHTL_IMPLEMENTATION`)

The entire library compiles as part of your single translation unit.
`shelltalk.h` includes `shtl.h` at the end, and when `SHTL_IMPLEMENTATION`
is defined, it also includes `shtl.c`.

```c
// main.c
#define SHTL_IMPLEMENTATION
#include "shtl/shelltalk.h"
```

**Advantages:** Simplest possible setup. No separate compilation unit.
No linker flags. Just one `#include` and you're done.

**Disadvantages:** Every file that includes `shelltalk.h` with
`SHTL_IMPLEMENTATION` compiles the full library. In practice, you only
do this in one `.c` file (usually `main.c`), so this is not an issue.

### Separate compilation

`shelltalk.h` and `shtl.c` are compiled as independent translation units.
The linker combines them. This is the traditional C library approach.

```c
// main.c  (and any other file that calls shtl_* functions)
#include "shtl/shelltalk.h"
```

```bash
gcc -std=c99 -Wall -Wextra -o myapp main.c shtl/shtl.c
```

**Advantages:** The library is compiled once.
Multiple source files can include `shelltalk.h` without duplicating the implementation.

**Disadvantages:** Slightly more complex build command.
On Windows you need `/link advapi32.lib`.

### Why `shtl_config.h`?

You might wonder: why not just `#define` macros before `#include
"shelltalk.h"` like STB libraries normally do?

Because with **separate compilation**, `shtl.c` is its own translation
unit. A `#define` in `main.c` is invisible to `shtl.c`. The wrapper
function name, guard variable, RC file markers, and uninstall logic all
depend on these macros. If `shtl.c` doesn't see your `SHTL_NAME`, it
uses the default `"shtl"` -- and your custom name only applies to the
header, creating a mismatch.

`shtl_config.h` solves this by being a shared file that **both**
`shelltalk.h` and `shtl.c` include. Your macros are visible everywhere.

For STB-style include, defining macros before the include *does* work
(since it's all one TU), but using `shtl_config.h` keeps both modes
consistent and lets you switch between them without changing anything.

---

## 3. Setting Environment Variables

`shtl_sendEnvVar` queues an environment variable for the calling shell.
The shell wrapper reads it from stderr and runs `export KEY=VALUE`.

```c
#define SHTL_IMPLEMENTATION
#include "shtl/shelltalk.h"
#include <stdio.h>

int main(int argc, char* argv[]) {
    int ret;
    if (shtl_handleArgs(argc, argv, &ret))
        return ret;

    // Send a single env var
    shtl_sendEnvVar("MY_VAR", 6, "hello", 5);

    // Send multiple env vars in one invocation
    shtl_sendEnvVar("EDITOR", 6, "vim", 3);
    shtl_sendEnvVar("PROJECT", 7, "/home/user/src", 14);
    shtl_sendEnvVar("DEBUG", 5, "1", 1);

    return shtl_exit(0);
}
```

Compile and install:

```bash
gcc -std=c99 -Wall -Wextra -o myapp src/main.c
./myapp --plug bash
```

Run it:

```bash
$ myapp
$ echo $MY_VAR
hello
$ echo $EDITOR
vim
$ echo $PROJECT
/home/user/src
```

### Testing with the test directive syntax

The reference implementation (the main.c shipped with shelltalk) supports a
compact test syntax so you can exercise the protocol without building a
custom binary:

```bash
$ ./shtl =MY_VAR:hello
$ echo $MY_VAR
hello

$ ./shtl =EDITOR:vim =PROJECT:/home/user/src
$ echo $EDITOR $PROJECT
vim /home/user/src
```

Each `=KEY:VALUE` argument calls `shtl_sendEnvVar`. The process exits
with code `SHTL_ENV_CODE` (89), and the shell wrapper exports the variables.

### Using `shtl_sendEnvVar` directly

```c
bool ok;

ok = shtl_sendEnvVar("MY_VAR", 6, "hello", 5);
// ok == true

ok = shtl_sendEnvVar("PATH", 4, "/opt/bin", 8);
// ok == true
```

**Parameters:**

| Parameter  | Description                        |
|------------|------------------------------------|
| `name`     | Variable name (e.g. `"PATH"`)      |
| `nameLen`  | Length of `name` in bytes          |
| `value`    | Variable value (e.g. `"/opt/bin"`) |
| `valueLen` | Length of `value` in bytes         |

**Returns:** `true` on success, `false` if the internal buffer is full.

---

## 4. Running Shell Commands

`shtl_sendCmd` queues a command for the calling shell to execute via `eval`.

```c
#define SHTL_IMPLEMENTATION
#include "shtl/shelltalk.h"
#include <stdio.h>

int main(int argc, char* argv[]) {
    int ret;
    if (shtl_handleArgs(argc, argv, &ret))
        return ret;

    // Change directory
    shtl_sendCmd("cd /tmp", 7);

    // Set an alias
    shtl_sendCmd("alias ll='ls -la'", 18);

    // Add to PATH
    shtl_sendCmd("export PATH=$PATH:/opt/bin", 25);

    return shtl_exit(0);
}
```

Run it:

```bash
$ myapp
$ pwd
/tmp
$ ll
total 8
drwxrwxrwt  2 root root 4096 ...
$ echo $PATH
...:/opt/bin
```

### Multiple commands

Each call to `shtl_sendCmd` appends a line to the internal buffer. All
queued commands are flushed to stderr at once when `shtl_exit(0)` is called.
The shell wrapper executes them sequentially.

```c
shtl_sendCmd("cd /tmp", 7);
shtl_sendCmd("export X=1", 11);
shtl_sendCmd("echo changed to $PWD", 20);
```

### Continuation lines (backslash)

If a command line ends with a backslash (`\`), the shell wrapper joins it
with the next line before executing. This lets you send multi-line
constructs that are composed at runtime:

```c
// These two lines are joined into: echo hello world
shtl_sendCmd("echo hello \\", 12);
shtl_sendCmd("world", 5);

// Or with single call
shtl_sendCmd("echo hello \\\nworld", 18);
```

The shell wrapper handles the continuation -- your C code just appends
individual lines.

### Testing with the test directive syntax

```bash
$ ./shtl ^'cd /tmp'
$ pwd
/tmp

$ ./shtl ^'alias ll="ls -la"'
$ ll
total 8
...
```

The `^` prefix sends everything after it as a command. The process exits
with code `SHTL_EXE_CODE` (90).

---

## 5. Using `shtl_handleArgs()`

This single function handles all built-in shelltalk CLI commands. Call it
at the very top of `main()`, before any of your own argument parsing.

```c
int main(int argc, char* argv[]) {
    int ret;
    if (shtl_handleArgs(argc, argv, &ret))
        return ret;   // shelltalk handled it -- exit immediately

    // Your own argument parsing starts here
    // ...
}
```

**Return value convention:**

- Returns `true` -- a built-in command was recognized and handled.
  The caller **must** return `*ret` immediately. Do not run any app logic.
- Returns `false` -- `argv[1]` is not a shelltalk command.
  Proceed with your own argument parsing.

### What each built-in command does

#### `./myapp --init bash`

Prints the complete shell function source code for bash to stdout. The
output is suitable for `eval`:

```bash
$ ./myapp --init bash
if [ -z "${_MYAPP_SHELLTALK:-}" ]; then
  _MYAPP_SHELLTALK=1
  myapp () {
    ...
  }
fi
```

Typical usage:

```bash
eval "$(myapp --init bash)"
```

But you normally do not run this manually -- `--plug` does it for you.

#### `./myapp --plug zsh`

Appends a 3-line `eval`/`source` block to `~/.zshrc`. The block is marked
with `SHTL_LINE_END_MARKER` so it can be removed cleanly later. Idempotent:
if the marker is already present, it does nothing.

```bash
$ ./myapp --plug zsh
# Added to ~/.zshrc:
#   # >>> myapp 2.0.0 >>><MYAPP>
#   eval "$(myapp --init zsh)"
#   # <<< myapp 2.0.0 >>><MYAPP>
```

After plugging, open a new terminal (or `source ~/.zshrc`) and the wrapper
function is active.

#### `./myapp --unplug bash`

Removes all lines ending with the marker string from `~/.bashrc`. This
strips the 3-line setup block without touching any other content in the
file.

```bash
$ ./myapp --unplug bash
# Marked lines removed from ~/.bashrc
```

#### Supported shells

| Argument               | Shell         | RC file                          |
|------------------------|---------------|----------------------------------|
| `sh` or `posix`        | POSIX sh      | `~/.shrc` or `~/.profile`        |
| `bash`                 | Bash          | `~/.bashrc`                      |
| `zsh`                  | Zsh           | `~/.zshrc`                       |
| `fish`                 | Fish          | `~/.config/fish/config.fish`     |
| `powershell` or `pwsh` | PowerShell    | `$PROFILE`                       |
| `cmd`                  | CMD (Windows) | Creates wrapper files + registry |

---

## 6. `shtl_exit()` vs `shtl_exitNow()`

### `shtl_exit(int code)` -- normal path

Returns an exit code from your function.
You return this value from `main()`.

- **`code != 0`** (error path): Returns `code` as-is. No pipe flush.
  Any queued env vars or commands are discarded.

- **`code == 0`** (success path): Writes the accumulated pipe buffer to
  stderr, then returns the protocol exit code (`SHTL_ENV_CODE` 89 or
  `SHTL_EXE_CODE` 90). The shell wrapper intercepts this code and reads
  the data from stderr.

- **Pipe is empty, `code == 0`**: Returns 0. No stderr write. This is
  the common case when your program runs normally without sending any
  env vars or commands.

```c
// Normal run, nothing sent
return shtl_exit(0);   // returns 0

// Normal run, env vars sent
shtl_sendEnvVar("X", 1, "1", 1);
return shtl_exit(0);   // writes "X=1\n" to stderr, returns 89

// Normal run, commands sent
shtl_sendCmd("cd /tmp", 7);
return shtl_exit(0);   // writes "cd /tmp\n" to stderr, returns 90

// Error
return shtl_exit(1);   // returns 1, no pipe flush
```

### `shtl_exitNow()` -- immediate exit

Calls `exit()` directly instead of returning.
Use this when you need to exit from deep inside a call stack
where propagating a return value back to `main()` is impractical.

Behavior is identical to `shtl_exit(0)` with one difference: if the pipe
buffer is empty, it exits with code 0 without writing anything to stderr.

```c
void deep_function(void) {
    if (fatal_error) {
        fprintf(stderr, "fatal: out of memory\n");
        // Cannot easily return an exit code through 5 levels of callers
        shtl_exitNow(); // exit(0), no pipe flush
    }

    // Normal work...
    shtl_sendEnvVar("RESULT", 6, "ok", 2);
    shtl_exitNow(); // flushes "RESULT=ok\n" to stderr, exit(89)
}
```

### When to use which

| Situation                     | Use                   |
|-------------------------------|-----------------------|
| End of `main()`, normal flow  | `return shtl_exit(0)` |
| End of `main()`, error        | `return shtl_exit(1)` |
| Early exit deep in call stack | `shtl_exitNow()`      |

---

## 7. `shtl_shellFromName()`

Parses a user-supplied shell name string into a `ShellKind` enum value.

```c
#include "shtl/shelltalk.h"
#include <stdio.h>

void demo(void) {
    ShellKind s;

    s = shtl_shellFromName("bash", 4);       // SK_bash
    s = shtl_shellFromName("zsh", 3);        // SK_zsh
    s = shtl_shellFromName("fish", 4);       // SK_fish
    s = shtl_shellFromName("sh", 2);         // SK_sh
    s = shtl_shellFromName("powershell", 10); // SK_powershell
    s = shtl_shellFromName("cmd", 3);        // SK_cmd

    // Aliases
    s = shtl_shellFromName("pwsh", 4);       // SK_powershell
    s = shtl_shellFromName("posix", 5);      // SK_sh

    // Unrecognized
    s = shtl_shellFromName("xyz", 3);        // SK_unknown

    // Convert back to a human-readable name
    printf("Shell: %s\n", ShellKind_names[SK_bash]);  // "bash"
}
```

**Parameters:**

| Parameter | Description                                          |
|-----------|------------------------------------------------------|
| `name`    | String to parse (e.g. `"bash"`, `"pwsh"`, `"posix"`) |
| `nameLen` | Length of `name` in bytes                            |

**Returns:** The matching `ShellKind`, or `SK_unknown` if not recognized.

**Aliases:** `"posix"` maps to `SK_sh`, `"pwsh"` maps to `SK_powershell`.

You typically do not need to call this yourself -- `shtl_handleArgs` calls
it internally when parsing `--plug`, `--unplug`, and `--init` arguments.
Use it when you need to accept a shell name from your own configuration
or CLI flags.

---

## 8. Configuration Reference

All configuration is done through macros in `shtl_config.h`. Both
`shelltalk.h` and `shtl.c` include this file, so your settings apply
everywhere regardless of whether you use STB-style or separate compilation.

### Why `shtl_config.h` instead of `#define` before include?

With separate compilation, `shtl.c` is its own translation unit.  
A `#define` in your `main.c` is invisible to `shtl.c`. The wrapper function
name, guard variable, and uninstall markers all depend on these macros --
a mismatch between header and implementation causes silent bugs (e.g. the
wrapper function gets the wrong name).

`shtl_config.h` is included by both, so your macros are always visible
to the implementation.

### Macro Table

| Macro                  | Default                | Purpose                                     |
|------------------------|------------------------|---------------------------------------------|
| `SHTL_NAME`            | `"shtl"`               | Program / wrapper name (**must be unique**) |
| `SHTL_VERSION`         | `"0.1.0"`              | Version string                              |
| `SHTL_GUARD`           | `"_SHL_TALK_INIT"`     | Shell guard variable (**must be unique**)   |
| `SHTL_START_MARKER`    | `">>> shtl 0.1.0 >>>"` | Block start in RC files                     |
| `SHTL_END_MARKER`      | `"<<< shtl 0.1.0 <<<"` | Block end in RC files                       |
| `SHTL_LINE_END_MARKER` | `"<ST>"`               | Per-line marker (**must be unique**)        |
| `SHTL_ENV_CODE`        | `89`                   | Exit code for env vars                      |
| `SHTL_EXE_CODE`        | `90`                   | Exit code for commands                      |
| `SHTL_CLEAR_CMD`       | `"--clear"`            | Session cleanup command                     |
| `SHTL_CLEAR_MSG`       | `SHTL_NAME ": ..."`    | Message printed on clear                    |
| `SHTL_INIT_CMD`        | `"--init"`             | Print init template                         |
| `SHTL_PLUG_IN_CMD`     | `"--plug"`             | Install into RC file                        |
| `SHTL_PLUG_OUT_CMD`    | `"--unplug"`           | Remove from RC file                         |

### `SHTL_USE_DEFAULT`

If you don't want to create a `shtl_config.h`, you can define
`SHTL_USE_DEFAULT 1` before including `shelltalk.h`. This activates
built-in defaults for every macro.  **Do not use this in production** --
the defaults for `SHTL_NAME` (`"shtl"`) and `SHTL_LINE_END_MARKER`
(`"<ST>"`) will collide with any other shelltalk-based tool that also
uses defaults. This is only appropriate for quick demos and testing.

---

## 9. Integrating Into an Existing Project

### Step 1 -- Drop the folder

```
your-project/
  src/
    shtl/
      shelltalk.h        # generated header (macros, init templates)
      shtl.h             # public API declarations
      shtl.c             # library implementation
      shtl_config.h      # edit this -- your macros go here
    main.c               # your existing main source
```

### Step 2 -- Edit `shtl_config.h`

Set `SHTL_NAME`, `SHTL_GUARD`, and `SHTL_LINE_END_MARKER` at minimum.
All three must be unique to avoid collisions with other shelltalk-based
tools. See Section 8.

### Step 3 -- Add to your build system

**Makefile (STB-style):**

```makefile
CC = gcc
CFLAGS = -std=c99 -Wall -Wextra

myapp: src/main.c
	$(CC) $(CFLAGS) -o $@ $^
```

**Makefile (separate compilation):**

```makefile
CC = gcc
CFLAGS = -std=c99 -Wall -Wextra
SRCS = src/main.c src/shtl/shtl.c
OBJS = $(SRCS:.c=.o)

myapp: $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

src/main.o: src/main.c src/shtl/shelltalk.h
src/shtl/shtl.o: src/shtl/shtl.c src/shtl/shelltalk.h
```

**CMakeLists.txt (STB-style):**

```cmake
add_executable(myapp src/main.c)
set_target_properties(myapp PROPERTIES C_STANDARD 99)
```

**CMakeLists.txt (separate compilation):**

```cmake
add_executable(myapp src/main.c src/shtl/shtl.c)
set_target_properties(myapp PROPERTIES C_STANDARD 99)
```

### Step 4 -- Include and use

```c
// main.c
#define SHTL_IMPLEMENTATION   // STB-style: pulls in shtl.c
#include "shtl/shelltalk.h"

int main(int argc, char* argv[]) {
    int ret;
    if (shtl_handleArgs(argc, argv, &ret))
        return ret;

    // ... your existing argument parsing ...
    // ... your existing app logic ...

    return shtl_exit(0);
}
```

### Step 5 -- Replace `return 0;` with `return shtl_exit(0);`

```c
// Before:
    return 0;

// After:
    return shtl_exit(0);
```

If you have error exits, use `return shtl_exit(nonzero);` which passes the
code through without flushing the pipe.

### Step 6 -- Use `shtl_sendEnvVar()` / `shtl_sendCmd()` as needed

Wherever your program needs to set a shell variable or run a shell command,
call the appropriate function. The data is buffered and flushed at exit.

```c
// In some handler deep in your code:
shtl_sendEnvVar("LAST_PROJECT", 12, "/home/user/src/myapp", 20);
// Or
shtl_sendCmd("cd /home/user/src/myapp", 23);
```

---

## 10. The Test Directives

The reference implementation (`main.c`) includes test directives that let
you exercise the shelltalk protocol from the command line without building
a custom TUI. These are useful for development, debugging, and scripting.

### `=KEY:VALUE` -- send an environment variable

The `=` prefix (with no space) followed by `KEY:VALUE` calls
`shtl_sendEnvVar`. The process exits with code `SHTL_ENV_CODE` (89).

```bash
$ ./shtl =MY_VAR:hello
$ echo $MY_VAR
hello

$ ./shtl =FOO:bar =BAZ:qux
$ echo $FOO $BAZ
bar qux

$ ./shtl =PATH:/opt/bin:$PATH
$ echo $PATH
/opt/bin:/usr/bin:/bin
```

### `^COMMAND` -- send a shell command

The `^` prefix (with no space) followed by a command calls `shtl_sendCmd`.
The process exits with code `SHTL_EXE_CODE` (90).

```bash
$ ./shtl ^'cd /tmp'
$ pwd
/tmp

$ ./shtl ^'alias ll="ls -la"'
$ ll
total 8
...
```

### Standalone prefix: `= KEY:VALUE` or `^ COMMAND`

When the prefix character is alone as an argument (followed by a space or
nothing), the next argument is used as the value. This avoids shell
quoting issues.

```bash
$ ./shtl = "MY VAR:hello world"
$ echo "$MY VAR"
hello world

$ ./shtl ^ 'cd /tmp && ls'
$ pwd
/tmp
```

### Multi-word commands

When using the standalone `^` prefix, all subsequent arguments are joined
with spaces into a single command string:

```bash
$ ./shtl ^ cd /tmp /some/path
# Equivalent to: shtl_sendCmd("cd /tmp /some/path", 18)
```

> Still not implemented

### Whitespace trimming

Leading and trailing whitespace is trimmed from values in all forms:

```bash
$ ./shtl = "  MY_VAR  :  hello world  "
$ echo "$MY_VAR"
hello world
```

### Mixing directives

**V1 protocol limitation:** Only one instruction type survives per
invocation. If you mix `=` and `^` directives, the last type wins and
the pipe is reset. This is a protocol constraint -- see
[protocol.md](protocol.md) for details.

```bash
$ ./shtl =PROJECT:/home/user/src ^'cd /home/user/src =EDITOR:vim'
# PROJECT is discarded (pipe reset by ^)
# cd /home/user/src executes
# EDITOR is discarded (pipe reset by =)
$ echo $EDITOR
# (empty -- EDITOR was discarded)
```

In a future protocol version (v2), mixed instructions will be supported
via type-prefixed lines (e.g. `10|KEY=VALUE`, `20|command`). See
[protocol.md](protocol.md) for the planned v2 specification.

---

## Quick Reference

### All 9 Public Functions

| Function                                 | Purpose                                |
|------------------------------------------|----------------------------------------|
| `shtl_shellFromName(name, len)`          | Parse shell name string to `ShellKind` |
| `shtl_sendEnvVar(name, nLen, val, vLen)` | Queue env var for shell                |
| `shtl_sendCmd(cmd, len)`                 | Queue shell command                    |
| `shtl_handleArgs(argc, argv, &ret)`      | Handle `--init`, `--plug`, `--unplug`  |
| `shtl_exit(code)`                        | Flush pipe and return exit code        |
| `shtl_exitNow()`                         | Flush pipe and call `exit()`           |
| `shtl_initScript(shell, buf, size)`      | Copy init template into buffer         |
| `shtl_plug(shell)`                       | Install shell integration              |
| `shtl_unplug(shell)`                     | Remove shell integration               |

### `ShellKind` Enum

| Value | Name            | String         |
|-------|-----------------|----------------|
| 1     | `SK_sh`         | `"sh"`         |
| 2     | `SK_bash`       | `"bash"`       |
| 3     | `SK_zsh`        | `"zsh"`        |
| 4     | `SK_fish`       | `"fish"`       |
| 5     | `SK_powershell` | `"powershell"` |
| 6     | `SK_cmd`        | `"cmd"`        |
| 0     | `SK_unknown`    | `"unknown"`    |

### Exit Code Protocol

| Code                 | Meaning                  | Shell wrapper action                  |
|----------------------|--------------------------|---------------------------------------|
| 89 (`SHTL_ENV_CODE`) | Env vars on stderr       | `export` each line                    |
| 90 (`SHTL_EXE_CODE`) | Commands on stderr       | `eval` each line                      |
| 0                    | Normal exit (pipe empty) | No action                             |
| Other                | Error / normal           | Print stderr to terminal, return code |

**V1 limitation:** Only one instruction type per invocation. See
[protocol.md](protocol.md) for the full wire specification and v2 plans.
