# Why shelltalk?

Every TUI or interactive CLI application eventually hits the same wall: it needs to talk back to the shell. The user selects a project directory in your file picker, or toggles an environment variable in your configuration manager, or picks a database connection in your switcher -- and then they expect that choice to persist after your program exits. But your program is a child process. It runs, it draws a UI, it dies. The shell that launched it is still there, unchanged, waiting for the next command. Bridging that gap -- making a child process influence its parent shell -- is a genuinely hard problem, and shelltalk exists to solve it once so that no project has to solve it again.

## The Problem: Programs Die, Shells Persist

The shell is the user's persistent context. It holds their environment variables, their current directory, their shell functions, their aliases. When you run an interactive program from the shell, that program is a child process with its own isolated environment. It can modify its own state all it wants, but none of those changes propagate upward to the parent shell. When the program exits, every modification vanishes.

This fundamental asymmetry creates a real-world problem that every TUI author eventually confronts. The user interacts with a rich interface, makes selections and decisions, and reasonably expects those decisions to have lasting effect. A file picker should change the working directory. An environment manager should set or unset variables. A project switcher should modify PATH. A version manager should activate a specific toolchain. None of these things happen automatically. Something has to carry the child's intent back into the parent shell, and that "something" has always been ad-hoc.

## The Reinvention: Every Project Solves It Differently

Without a shared library for this problem, every project that needs shell integration invents its own solution. Look across the landscape of popular CLI and TUI tools and you will find the same pattern repeated dozens of times, each with its own flavor. `lf` uses a wrapper shell function that sources a file written by the file manager. `zoxide` injects a shell function that captures the exit code and conditionally calls `cd`. `starship` and `oh-my-posh` install shell hooks and eval scripts during their setup procedures. `btop` offers a configurable shell command to run on exit. Each project maintains its own set of shell integration scripts -- one per supported shell -- with its own install logic, its own uninstall logic, and its own collection of edge-case workarounds.

The cost of this reinvention is enormous in aggregate. Each project independently maintains N separate shell scripts, where N is the number of shells they support. Each project independently handles the install and uninstall procedures for those scripts. Each project independently tests against shell version changes, platform differences, and configuration quirks. When a new shell gains popularity -- as fish did several years ago -- every one of these projects must independently add support for it. When an existing shell releases a breaking syntax change -- as fish 3.0 did -- every project must independently update and test their integration. The effort is duplicated across the entire ecosystem, and bugs are discovered and fixed independently in each project rather than once in a shared foundation.

## The Solution: Solve It Once, Reuse Everywhere

shelltalk solves this problem once, centrally, and makes the solution available to any C or C-compatible project through a single `#include`. You copy the `shtl/` folder into your project, edit three macros in `shtl_config.h`, add `#define SHTL_IMPLEMENTATION` and `#include "shtl/shelltalk.h"` to one source file, and you gain the ability to send environment variable assignments and shell commands from your program back to the parent shell with two function calls: `shtl_sendEnvVar()` and `shtl_sendCmd()`.

The library currently supports six shells out of the box: bash, zsh, sh, fish, PowerShell, and cmd.exe. Adding support for a new shell requires writing a single init script and adding a single entry to the template used by the code generator -- the rest of the machinery handles shell-specific escaping, quoting, and syntax automatically. Even better, if one project in the ecosystem contributes a new shell backend, every other project using shelltalk gains support for that shell at no additional cost. This is the core value proposition: shared maintenance burden and compounding community contributions.

## Why Not Just...

Several obvious alternatives exist, and each has real drawbacks that motivated the design of shelltalk.

**Why not just print commands to stdout and have the user eval them?** Because stdout is your TUI's rendering surface. If you are building a terminal user interface, you are writing escape sequences, drawing boxes, and positioning the cursor directly to stdout. You cannot mix UI output with control commands on the same stream and expect either to work reliably. The shell would try to eval your terminal escape sequences as commands, and your TUI would be corrupted by the eval parsing.

**Why not use a temporary file?** This approach is fragile in practice. You must choose a filename that does not collide with concurrent instances of your program, handle cleanup on both normal and abnormal exits, and ensure the file is written atomically so that a partially-written file is never sourced. Even when all of these concerns are addressed, temporary files leave garbage in the filesystem if the program crashes or is killed. They also do not work cleanly for environment variables in most shells, because the common pattern of `source tempfile` runs in a subshell context where variable assignments do not propagate to the parent.

**Why not use named pipes or Unix domain sockets?** These mechanisms work, but they are significant overkill for this problem. They require platform-specific code, they require managing background processes or listener threads, they introduce failure modes around permissions and socket lifetimes, and they add substantial complexity for what is fundamentally a simple data transfer. A named pipe solution that works on Linux may not work the same way on macOS or Windows, and the testing surface grows quickly.

**Why stderr?** stderr is the elegant choice because it exploits existing shell semantics rather than inventing new ones. Every shell already provides a mechanism to capture stderr separately from stdout. The shelltalk wrapper function redirects stdout to `/dev/tty` so that the TUI renders correctly on the terminal, while capturing stderr into a variable. After the child process exits, the wrapper parses the captured stderr for shelltalk control commands and executes them in the current shell context. No new protocols, no IPC, no background processes, no socket files -- just a function wrapper and two existing file descriptors doing exactly what they were designed to do.

## When to Use shelltalk

shelltalk is the right tool when your program needs to affect the user's shell state after it exits. This includes:

- **TUI applications** such as file pickers, project switchers, environment managers, configuration browsers, or any interactive interface where the user makes selections that should persist.
- **CLI tools** that conditionally modify PATH, change the working directory, set or unset environment variables, or execute commands in the user's shell context based on internal logic or user interaction.
- **Any project** that wants to support multiple shells without taking on the maintenance burden of writing and testing separate integration scripts for each one.

If your program fits any of these patterns, shelltalk eliminates an entire category of peripheral work that would otherwise consume your development time without advancing your project's core purpose.

## When NOT to Use shelltalk

shelltalk is not a universal dependency, and there are many programs for which it is unnecessary:

- **Text-output programs** that only print information and do not need to modify the shell state. A simple `echo` or `printf` does not need shelltalk.
- **Pipe-based filters** that read from stdin, transform data, and write to stdout. These programs are part of a pipeline, not shell-state managers.
- **Shell implementations themselves.** shelltalk is designed for programs that run *inside* a shell and need to communicate back to it. If you are building a shell, you already control the execution environment and do not need this library.

shelltalk is a focused tool for a specific problem. When that problem is yours, it solves it cleanly. When it is not, you should not use it.
