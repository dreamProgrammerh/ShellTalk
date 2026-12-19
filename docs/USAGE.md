# shelltalk - Usage Guide

shelltalk is a C library that lets CLI programs communicate back to the
calling shell. Your program writes environment variables and shell commands
through stderr; a shell wrapper function intercepts them and acts on them.

This document covers the public API, configuration macros, and protocol 
operations with working examples.

---

## 1. Using shelltalk in your project

Only the generated `inc/shelltalk.h` is the public library. Copy it into 
your project and include it through that single header - do not include 
any `inc/shelltalk/*.h` file directly.

### The include pattern

ShellTalk uses a single-header pattern where `shelltalk.h` is included 
**twice** in the same translation unit: once for declarations, once
for implementation. Follow this exact order in your `.c` file:

```c
/* 1. Configuration macros go here, BEFORE the first include.
   All macros are #ifndef-guarded so your definitions take precedence. */
#define SHTL_NAME "myapp"

#include "shelltalk.h"   // first include - declarations only

/* 2. User code can go here. */

#define SHELLTALK_C 1    // enables the implementation section

#include "shelltalk.h"   // second include - implementation

/* User code can go here too. */
```

**Rules:**

- Both includes must be in the same translation unit (same `.c` file),
   in this exact order. Splitting them across files will break the build.
- All configuration macros must be defined **before** the first 
   `#include "shelltalk.h"`.
- Do not include any `inc/shelltalk/*.h` header directly, always go 
   through the generated `shelltalk.h`.

### Minimal example

```c
#define SHTL_NAME "myapp"
#define SHTL_UNIQUE "MY"

#include "shelltalk.h"

int main(int argc, char* argv[]) {
    int ret;
    if (shtlArgs(argc, argv, &ret))
        return ret;   // shelltalk handled built-in commands

    // --- your program logic --- //

    // Set an env var in the parent shell
    shtStVar(SHSL("PROJECT"), SHSL("/home/user/src"));

    // Run a command in the parent shell
    shtCmd(SHSL("cd /home/user/src"));

    // --- end --- //

    return shtlEnd(0);
}

#define SHELLTALK_C 1
#include "shelltalk.h"
```

`shtlArgs` automatically resolves your program's absolute path at startup,
so the `|%program%|` placeholder in setup scripts and init templates gets
substituted with the real path before being written to RC files.

---

## 2. Built-in commands (shtlArgs)

`shtlArgs(argc, argv, &ret)` checks `argv[1]` against the built-in flag
prefixes and handles them completely. Call it at the very top of `main()`.

| Flag prefix      | Action                                             |
| ---------------- | -------------------------------------------------- |
| `shtl:<shell>`   | Print the init template for `<shell>` to stdout    |
| `p:shtl:<shell>` | Install shell integration into the shell's RC file |
| `u:shtl:<shell>` | Remove shell integration from the shell's RC file  |

The shell name can also be passed as the next argument: `shtl: bash`,
`p:shtl: bash`, `u:shtl: bash`.

Return value:

- **1** - a built-in command was recognized and handled. The caller must
   return `*ret` immediately.
- **0** - `argv[1]` is not a shelltalk command. Proceed with your own
   argument parsing.

Example:

```c
int main(int argc, char* argv[]) {
    int ret;
    if (shtlArgs(argc, argv, &ret))
        return ret;
    // your own argument parsing starts here
}
```

### Supported shells

| Argument               | Shell         | RC file                          |
| ---------------------- | ------------- | -------------------------------- |
| `sh` or `posix`        | POSIX sh      | `~/.shrc` or `~/.profile`        |
| `bash`                 | Bash          | `~/.bashrc`                      |
| `zsh`                  | Zsh           | `~/.zshrc`                       |
| `fish`                 | Fish          | `~/.config/fish/config.fish`     |
| `powershell` or `pwsh` | PowerShell    | `$PROFILE`                       |
| `cmd`                  | CMD (Windows) | Creates wrapper files + registry |

---

## 3. Configuration macros

Configuration defaults live in `inc/shelltalk/shells.h` and are guarded
by `#ifndef`, so you define your values **before** the first 
`#include "shelltalk.h"`.

| Macro                     | Default                                   | Can Change? | Purpose                                          |
| ------------------------- | ----------------------------------------- | ----------- | ------------------------------------------------ |
| `SHTL_NAME`               | `"shtl"`                                  | Yes         | Program / wrapper name (**must be unique**)      |
| `SHTL_UNIQUE`             | `"ST"`                                    | Yes         | Unique tag, feeds into `SHTL_MARKER`             |
| `SHTL_FLAG_START`         | `"shtl:"`                                 | Yes         | Prefix for the init/flag CLI command             |
| `SHTL_FLAG_END`           | `"e:shtl:"`                               | Yes         | Suffix marking the end of a flag block           |
| `SHTL_FLAG_PLUG`          | `"p:shtl:"`                               | Yes         | Prefix for the plug (install) command            |
| `SHTL_FLAG_UNPLUG`        | `"u:shtl:"`                               | Yes         | Prefix for the unplug (remove) command           |
| `SHTL_END_MSG`            | `SHTL_NAME ": shell integration removed"` | Yes         | Message printed on clear                         |
| `SHTL_ADD_MARKERS`        | `0`                                       | Yes         | 0/1: tag RC-file lines with `SHTL_MARKER`        |
| `SHTL_MARKER`             | `"S<" SHTL_UNIQUE ">T"`                   | No          | Tag appended to RC-file lines                    |
| `SHTL_PROGRAM_IS_RUNTIME` | `1`                                       | Yes         | 0/1: runtime placeholder vs compile-time literal |
| `SHTL_PROGRAM`            | `\|%program%\|`                           | Not Runtime | Program path string literal/placeholder          |

`SHTL_NAME` and `SHTL_UNIQUE` must be unique to avoid collisions with
other shelltalk-based tools.

### Program path & runtime substitution

`shtlArgs` automatically resolves your program's absolute path at startup
(Windows: `GetModuleFileNameA`; POSIX: `readlink("/proc/self/exe")`). 
The resolved path is stored internally and used to replace the `|%program%|`
placeholder in setup lines and init scripts.

**`shtlSetProgramPath`**: Set the program path used for runtime substitution:

```c
void shtlSetProgramPath(ShString path);
```

The path is stored internally and used to replace `SHTL_PROGRAM`
("|%program%|") in setup lines and init scripts when 
`SHTL_PROGRAM_IS_RUNTIME` is `1`.

---

## 4. Sending instructions

Queue instructions into the internal buffer, then flush with `shtlEnd(0)`.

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

---

## 5. shtlEnd

`shtlEnd(int code)` ends shelltalk and returns the exit code.
You return this value from `main()`.

- **`code != 0`** (error path): Returns `code` as-is. No pipe flush.
   Any queued instructions are discarded.
- **`code == 0`** (success path): Writes the accumulated pipe buffer
   to stderr, then returns exit code 69. The shell wrapper intercepts
   this code and reads the data from stderr.
- **Pipe is empty, `code == 0`**: Returns 0. No stderr write. This 
   is the common case when your program runs normally without
   sending any env vars or commands.

```c
// Normal run, nothing sent
return shtlEnd(0); // returns 0

// Normal run, instructions sent
shtStVar(SHSL("X"), SHSL("1"));
return shtlEnd(0); // writes "10|X=1\n" to stderr, returns 69

// Error
return shtlEnd(1); // returns 1, no pipe flush
```

---

## 6. Shell lookup (shtlShellFrom)

Parses a user-supplied shell name string into a `ShellKind` enum value.

```c
ShellKind s;

s = shtlShellFrom(SHSL("bash"));       // ShellKind_Bash
s = shtlShellFrom(SHSL("zsh"));        // ShellKind_Zsh
s = shtlShellFrom(SHSL("fish"));       // ShellKind_Fish
s = shtlShellFrom(SHSL("sh"));         // ShellKind_Sh
s = shtlShellFrom(SHSL("powershell")); // ShellKind_Pwsh
s = shtlShellFrom(SHSL("cmd"));        // ShellKind_Cmd

// Aliases
s = shtlShellFrom(SHSL("pwsh"));       // ShellKind_Pwsh
s = shtlShellFrom(SHSL("posix"));      // ShellKind_Sh

// Unrecognized
s = shtlShellFrom(SHSL("xyz"));        // ShellKind_Unknown

// Convert back to a human-readable name
printf("Shell: %s\n", ShellKind_names[ShellKind_Bash]); // "bash"
```

**Parameters:**

| Parameter | Description                                          |
| --------- | ---------------------------------------------------- |
| `name`    | String to parse (e.g. `"bash"`, `"pwsh"`, `"posix"`) |
| `nameLen` | Length of `name` in bytes                            |

**Returns:** The matching `ShellKind`, or `ShellKind_Unknown` if not
recognized.

**Aliases:** `"posix"` -> `ShellKind_Sh`, `"pwsh"` -> `ShellKind_Pwsh`.

You typically do not need to call this yourself, `shtlArgs` calls it
internally when parsing built-in commands. Use it when you need to 
accept a shell name from your own configuration or CLI flags.

---

## 7. Init script (shtlInitScript)

Copies the init template for a shell into a buffer. Typically you
print it to stdout when the user passes `shtl:<shell>` (though
`shtlArgs` does this for you).

```c
char buf[8192];
uint32_t n = shtlInitScript(ShellKind_Bash, buf, sizeof(buf));
buf[n] = '\0';
fputs(buf, stdout);
```

The buffer is **NOT NUL-terminated**, the caller must do that.
The output flows through `|%program%|` runtime substitution 
before being printed.

---

## 8. Plug / Unplug

`shtlPlug(shell)` installs shell integration. `shtlUnplug(shell)` removes it.

| Shell         | RC file                                |
| ------------- | -------------------------------------- |
| bash          | `~/.bashrc`                            |
| zsh           | `~/.zshrc`                             |
| sh (POSIX)    | `~/.profile` or `~/.shrc`              |
| fish          | `~/.config/fish/config.fish`           |
| PowerShell    | `$PROFILE`                             |
| cmd (Windows) | `<home>\init.cmd` via AutoRun registry |

Both are idempotent: plugging when already set up does nothing; unplugging
when nothing is installed reports "already ok."

```c
shtlPlug(ShellKind_Bash);    // adds to ~/.bashrc
shtlUnplug(ShellKind_Zsh);   // removes from ~/.zshrc
```

For CMD on Windows, `init.cmd` is created with an `@echo off` prefix and
setup blocks are appended to existing content rather than overwriting it.

---

## 9. ShString and SHSL macros

`ShString` is a counted string view:

```c
typedef struct ShString ShString;
struct ShString {
    const char* const   str;
    uint32_t            len;
};
```

Construct with `SHSL("literal")` (excludes the NUL terminator) or 
`SHS(ptr, length)`:

```c
shtStVar(SHSL("KEY"), SHSL("value"));    // from string literals
shtStVar(SHS(ptr, len), SHS(val, vlen)); // from pointer + length
```

`SHSL` is the most common form - it computes the length automatically 
using `sizeof(string) - 1`, so you don't need to count bytes by hand.

---

## 10. shtlKill

`shtlKill()` releases all shelltalk internal state without exiting or
flushing. Calls `_shtlDestroy()` and `_shtEnd()` to free the bump arena,
pipe buffer, and any other held resources. Use this when your program
will no longer communicate with the parent shell and wants to release 
memory before continuing with other work.

Does not flush any pending protocol data and does not exit the process.

```c
shtlKill();
```

---

## 11. Protocol reference

ShellTalk v2 uses exit code **69** with `NN|payload` lines on stderr.
Each line is self-describing: a two-digit opcode prefix followed by 
a pipe and payload. This allows mixing multiple instruction types 
in a single invocation.

| Category                 | Opcode | Function       | Signature                                                            |
| ------------------------ | ------ | -------------- | -------------------------------------------------------------------- |
| 0x Internal / Meta       | 00     | `shtPing`      | `res_t shtPing(void)`                                                |
| 0x Internal / Meta       | 01     | `shtUninstall` | `res_t shtUninstall(void)`                                           |
| 0x Internal / Meta       | 02     | `shtRefresh`   | `res_t shtRefresh(void)`                                             |
| 1x Environment Variables | 10     | `shtStVar`     | `res_t shtStVar(ShString key, ShString val)`                         |
| 1x Environment Variables | 11     | `shtUnVar`     | `res_t shtUnVar(ShString key)`                                       |
| 1x Environment Variables | 12     | `shtApPath`    | `res_t shtApPath(ShString path)`                                     |
| 1x Environment Variables | 13     | `shtPpPath`    | `res_t shtPpPath(ShString path)`                                     |
| 1x Environment Variables | 14     | `shtVarFile`   | `res_t shtVarFile(ShString key, ShString path)`                      |
| 1x Environment Variables | 15     | `shtReloadEnv` | `res_t shtReloadEnv(ShString path)`                                  |
| 2x Shell Commands        | 20     | `shtCmd`       | `res_t shtCmd(ShString command)`                                     |
| 2x Shell Commands        | 21     | `shtCd`        | `res_t shtCd(ShString dir)`                                          |
| 2x Shell Commands        | 22     | `shtMkDir`     | `res_t shtMkDir(ShString path)`                                      |
| 2x Shell Commands        | 23     | `shtMkFile`    | `res_t shtMkFile(ShString path)`                                     |
| 2x Shell Commands        | 24     | `shtRmDir`     | `res_t shtRmDir(ShString path)`                                      |
| 2x Shell Commands        | 25     | `shtRmFile`    | `res_t shtRmFile(ShString path)`                                     |
| 2x Shell Commands        | 26     | `shtCopy`      | `res_t shtCopy(ShString src, ShString dst)`                          |
| 2x Shell Commands        | 27     | `shtMove`      | `res_t shtMove(ShString oPath, ShString nPath)`                      |
| 3x User-Facing Output    | 30     | `shtError`     | `res_t shtError(ShString message)`                                   |
| 3x User-Facing Output    | 31     | `shtFmtError`  | `res_t shtFmtError(ShString title, ShString message, uint32_t code)` |
| 3x User-Facing Output    | 32     | `shtWarning`   | `res_t shtWarning(ShString message)`                                 |
| 3x User-Facing Output    | 33     | `shtInfo`      | `res_t shtInfo(ShString message)`                                    |
| 3x User-Facing Output    | 34     | `shtSuccess`   | `res_t shtSuccess(ShString message)`                                 |

Opcodes use a two-digit decimal number. The first digit identifies the
**category**, the second digit identifies the **specific operation**
within that category:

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
