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
  ShtlErr_AlreadyOk = -1,
  ShtlErr_NoOp = -2,
  ShtlErr_Failed = 1,
  ShtlErr_FailedToSetup,
  ShtlErr_UnsupportedShell,
  ShtlErr_UnsupportedShellForOs,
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
 *   The matching ShellKind, or ShellTalk_Unknown if not recognized.
 *
 * Aliases:  "posix" -> ShellTalk_Sh,  "pwsh" -> ShellTalk_Pwsh.
 *
 * Example:
 *   ShellKind s = shtlShellFrom(SHSL("bash"));   // ShellTalk_Bash
 *   ShellKind s = shtlShellFrom(SHSL("pwsh"));   // ShellTalk_Pwsh
 *   ShellKind s = shtlShellFrom(SHSL("idk"));    // ShellTalk_Unknown
 */
ShellKind shtlShellFrom(ShString name);

/*
 * shtlGetProgramAbsPath - Get the running program's absolute path.
 *
 * Returns:
 *   ShString with the program's absolute path, or SHS(NULL, 0) on failure.
 *   The string lives in the bump arena and is valid until _shtlDestroy().
 *
 * Example:
 *   ShString path = shtlGetProgramAbsPath();   // "/usr/bin/shtl" or "C:\\Program Files\\shtl.exe"
 */
ShString shtlGetProgramAbsPath(void);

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
 * shtlExit - Flush the stderr pipe and return the exit code.
 *
 * If `code` is non-zero, returns it immediately (error / normal exit,
 * nothing to flush to the shell).
 *
 * If `code` is 0, writes the accumulated pipe buffer to stderr and
 * returns the stored exit code (SHTL_ENV_CODE or SHTL_EXE_CODE),
 * which was set by shtl_sendEnvVar / shtl_sendCmd.
 * The pipe buffer is freed after flushing.
 *
 * Parameters:
 *   code  - your program's return value (0 if pipe should flush)
 *
 * Returns:
 *   `code` if non-zero, otherwise the protocol exit code.
 *
 * Example:
 *   return shtlExit(0);
 */
int shtlExit(int code);

/*
 * shtlExitNow - Immediately exit the process with the protocol.
 *
 * Like shtlExit(), but calls exit() directly instead of returning.
 * Useful for early returns deep in call stacks where propagating
 * a return value back to main() is impractical.
 *
 * If the pipe buffer is empty (nothing was sent), exits with code 0
 * without writing anything to stderr.
 *
 * Does not return.
 *
 * Example:
 *   if (error) {
 *       fprintf(stderr, "fatal: %s\n", msg);
 *       shtlExitNow();   // exits immediately, no pipe flush needed
 *   }
 *   shtStVar(SHSL("RESULT"), SHSL("ok"));
 *   shtlExitNow();       // flushes "RESULT=ok\n" to stderr, exits 89
 */
void shtlExitNow(void);

/*
 * shtlInitScript - Copy the init template for a shell into a buffer.
 *
 * The init template is the complete shell function source code that
 * wraps the CLI program.  Typically you print it to stdout when the
 * user passes SHTL_INIT_CMD (though shtlArgs does this
 * for you).
 *
 * Parameters:
 *   shell   - target shell (ShellTalk_Bash, ShellTalk_Zsh, etc.)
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
 *   uint32_t n = shtlInitScript(ShellTalk_Bash, buf, sizeof(buf));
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
 *   shtlPlug(ShellTalk_Bash); // adds to ~/.bashrc
 *   shtlPlug(ShellTalk_Zsh);  // adds to ~/.zshrc
 *   shtlPlug(ShellTalk_Fish); // adds to ~/.config/fish/config.fish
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
 *   shtlUnplug(ShellTalk_Bash);  // removes marked lines from ~/.bashrc
 */
ShtlErr shtlUnplug(ShellKind shell);
/*%RM%*/
/*%RM%*/#endif /* SHELLTALK_PLUGIN_H */
