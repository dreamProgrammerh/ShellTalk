/*%RM%*/#ifndef SHELLTALK_PLUGIN_H
/*%RM%*/#define SHELLTALK_PLUGIN_H 1
/*%RM%*/#include <stdint.h>
/*%RM%*/#include "./shstr.h"
/*%RM%*/
/* ================================================================== *
 *  Shell Kinds                                                       *
 * ================================================================== *
 *                                                                    *
 *  Enum representing the six supported shells.  Use                  *
 *  shtlShellFrom() to parse a user-supplied string into this.        *
 * ================================================================== */

typedef uint8_t ShellKind;
enum {
  ShellKind_Unknown = 0,
  ShellKind_Sh,
  ShellKind_Bash,
  ShellKind_Zsh,
  ShellKind_Fish,
  ShellKind_Pwsh,
  ShellKind_Cmd,
  ShellKind_COUNT
};

/* Human-readable names, indexed by ShellKind. */
extern const char* ShellKind_names[];

typedef int ShtlErr;
enum {
  ShtlErr_Success = 0,
  ShtlErr_AlreadyOk,
  ShtlErr_NoOp,
  ShtlErr_Failed,
  ShtlErr_FailedToSetup,
  ShtlErr_UnsupportedShell,
  ShtlErr_UnsupportedShellForOs,
  ShtlErr_COUNT 
};

/* Human-readable names, indexed by ShtlErr. */
extern const char* ShtlErr_names[];

/* ================================================================== *
 *  Public API                                                        *
 * ================================================================== */

/*
 * shtlShellFrom - Parse a shell name string into a ShellKind.
 *
 * Parameters:
 *   name    - string to parse (e.g. "bash", "zsh", "pwsh", "posix")
 *
 * Returns:
 *   The matching ShellKind, or ShellKind_Unknown if not recognized.
 *
 * Aliases:  "posix" -> ShellKind_Sh,  "pwsh" -> ShellKind_Pwsh.
 *
 * Example:
 *   ShellKind s = shtlShellFrom(SHSL("bash"));   // ShellKind_Bash
 *   ShellKind s = shtlShellFrom(SHSL("pwsh"));   // ShellKind_Pwsh
 *   ShellKind s = shtlShellFrom(SHSL("idk"));    // ShellKind_Unknown
 */
ShellKind shtlShellFrom(ShString name);

/*
 * shtlSetProgramPath - Set the program path used for runtime substitution.
 *
 * Parameters:
 *   path  - program path as a ShString
 *
 * The path is stored internally and used to replace SHTL_PROGRAM ("|%program%|")
 * in setup lines and init scripts when SHTL_PROGRAM_IS_RUNTIME is 1.
 */
void shtlSetProgramPath(ShString path);

/*
 * shtlArgs - Intercept built-in shelltalk CLI commands.
 *
 * Call this at the very top of main().  It checks argv[1] against
 * the built-in flags (SHTL_INIT_CMD, SHTL_PLUG_IN_CMD, SHTL_PLUG_OUT_CMD)
 * and handles them completely - init / plug / unplug are done
 * internally, and *ret is set to the appropriate exit code.
 *
 * Parameters:
 *   argCount  - argc from main()
 *   argValue  - argv from main()
 *   ret       - [out] exit code if the function returns true
 *
 * Returns:
 *   1 - a built-in command was recognized and handled.
 *           The caller MUST return *ret immediately.
 *   0 - argv[1] is not a shelltalk command.
 *           The caller should proceed with its own argument parsing.
 *
 * Example:
 *   int main(int argc, char* argv[]) {
 *       int ret;
 *       if (shtlArgs(argc, argv, &ret))
 *           return ret;
 *       // ~~~ your own args ~~~ //
 *   }
 */
int shtlArgs(uint32_t argCount, char** argValue, int* ret);

/*
 * shtlEnd - End shelltalk and return the exit code.
 *
 * Flushes the accumulated pipe buffer to stderr, releases all internal
 * state (bump arena, pipe buffer), and returns the appropriate exit code.
 * If `code` is non-zero, returns it immediately without flushing.
 * If `code` is 0, writes the pipe buffer to stderr and returns exit code 69.
 *
 * This does not call exit(); it returns the code for the caller to return
 * from main().
 *
 * Parameters:
 *   code  - your program's return value (0 if pipe should flush)
 *
 * Returns:
 *   `code` if non-zero, otherwise the protocol exit code (69).
 *
 * Example:
 *   return shtlEnd(0);
 */
int shtlEnd(int code);

/*
 * shtlKill - Release all shelltalk internal state without exiting.
 *
 * Calls _shtlDestroy() and _shtEnd() to free the bump arena, pipe
 * buffer, and any other held resources.  Use this when you know your
 * program will no longer communicate with the parent shell and want
 * to release memory before continuing with other work.
 *
 * Does not flush any pending protocol data and does not exit the
 * process.
 */
void shtlKill(void);

/*
 * shtlInitScript - Copy the init template for a shell into a buffer.
 *
 * The init template is the complete shell function source code that
 * wraps the CLI program.  Typically you print it to stdout when the
 * user passes SHTL_INIT_CMD (though shtlArgs does this
 * for you).
 *
 * Parameters:
 *   shell   - target shell (ShellKind_Bash, ShellKind_Zsh, etc.)
 *   outBuf  - destination buffer
 *   bufSize - size of `outBuf` in bytes
 *
 * Returns:
 *   Number of bytes written (excluding NUL), or 0 on error
 *   (unknown shell or empty template).
 *   The buffer is NOT NUL-terminated - the caller must do that.
 *
 * Example:
 *   char buf[8192];
 *   uint32_t n = shtlInitScript(ShellKind_Bash, buf, sizeof(buf));
 *   buf[n] = '\0';
 *   fputs(buf, stdout);
 */
uint32_t shtlInitScript(ShellKind shell, char* outBuf, uint32_t bufSize);

/*
 * shtlPlug - Install shell integration for the given shell.
 *
 * For bash / zsh / sh / fish / powershell:
 *   Appends a 3-line eval/source block to the shell's RC file.
 *   The block is marked with SHTL_LINE_END_MARKER for safe removal.
 *   Idempotent: if the marker is already present, does nothing.
 *
 * For cmd (Windows only):
 *   Registers `call "<home>\init.cmd"` in the Windows AutoRun value
 *   so every CMD session sources the RC file, then appends the setup
 *   block to <home>/init.cmd.
 *
 * Parameters:
 *   shell - target shell
 *
 * Returns:
 *   ShtlErr_UnsupportedShellForOs - bad
 *   ShtlErr_UnsupportedShell - bad
 *   ShtlErr_FailedToSetup - bad
 *   ShtlErr_AlreadyOk - good
 *   ShtlErr_Success - good
 *
 * Example:
 *   shtlPlug(ShellKind_Bash); // adds to ~/.bashrc
 *   shtlPlug(ShellKind_Zsh);  // adds to ~/.zshrc
 *   shtlPlug(ShellKind_Fish); // adds to ~/.config/fish/config.fish
 */
ShtlErr shtlPlug(ShellKind shell);

/*
 * shtlUnplug - Remove shell integration for the given shell.
 *
 * For bash / zsh / sh / fish / powershell:
 *   Strips every line ending with SHTL_LINE_END_MARKER from the
 *   shell's RC file.  This cleanly removes the setup block without
 *   affecting other content.
 *
 * For cmd (Windows only):
 *   Strips marked lines from <home>/init.cmd.
 *
 * Parameters:
 *   shell - target shell
 *
 * Returns:
 *   ShtlErr_UnsupportedShellForOs - bad
 *   ShtlErr_UnsupportedShell - bad
 *   ShtlErr_NoOP - good
 *   ShtlErr_AlreadyOk - good
 *   ShtlErr_Success - good
 *
 * Example:
 *   shtlUnplug(ShellKind_Bash);  // removes marked lines from ~/.bashrc
 */
ShtlErr shtlUnplug(ShellKind shell);
/*%RM%*/
/*%RM%*/#endif /* SHELLTALK_PLUGIN_H */
