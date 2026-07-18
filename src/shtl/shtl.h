/*
 * ============================================================================
 *  shtl.h  -  Public API for the shelltalk library
 * ============================================================================
 *
 * This header declares the nine functions that make up the shelltalk
 * integration library.  Include it together with shelltalk.h in your
 * program's source files:
 *
 *   #define SHTL_USE_DEFAULT 1 // using default config - you shouldn't do that, define all manually
 *   #include "shelltalk.h"     // macros, init templates, setup lines
 *   #include "shtl.h"          // this file - library functions
 *
 * Link against shtl.c (which contains the implementations).
 *
 * USAGE PATTERN
 * -------------
 *   int main(int argc, char** argv) {
 *       int ret;
 *       if (shtl_handleArgs(argc, argv, &ret))
 *           return ret; // --init / --plug / --unplug handled
 *
 *       // ~~~ Your program logic ~~~
 *       // shtl_sendEnvVar("KEY", 3, "value", 5);
 *       // shtl_sendCmd("cd /tmp", 7);
 *
 *       return shtl_exit(0);
 *   }
 *
 * ============================================================================
 */

#ifndef SHTL_H
#define SHTL_H
#include <stdbool.h>

/* ================================================================== *
 *  Platform detection                                                *
 * ================================================================== */

#ifdef _WIN32
#  define SHTL_WIN    1
#  define SHTL_POSIX  0
#else
#  define SHTL_WIN    0
#  define SHTL_POSIX  1
#endif

/* ================================================================== *
 *  Shell Kinds                                                       *
 * ================================================================== *
 *                                                                    *
 *  Enum representing the six supported shells.  Use                  *
 *  shtl_shellFromName() to parse a user-supplied string into this.   *
 * ================================================================== */

typedef unsigned char ShellKind;
enum ShellKindE {
  SK_unknown = 0,
  SK_sh,
  SK_bash,
  SK_zsh,
  SK_fish,
  SK_powershell,
  SK_cmd,
};

/* Human-readable names, indexed by ShellKind. */
extern const char* ShellKind_names[];

/* ================================================================== *
 *  Public API                                                        *
 * ================================================================== */

/*
 * shtl_shellFromName  -  Parse a shell name string into a ShellKind.
 *
 * Parameters:
 *   name    - string to parse (e.g. "bash", "zsh", "pwsh", "posix")
 *   nameLen - length of `name` in bytes
 *
 * Returns:
 *   The matching ShellKind, or SK_unknown if not recognized.
 *
 * Aliases:  "posix" -> SK_sh,  "pwsh" -> SK_powershell.
 *
 * Example:
 *   ShellKind s = shtl_shellFromName("bash", 4);   // SK_bash
 *   ShellKind s = shtl_shellFromName("pwsh", 4);   // SK_powershell
 *   ShellKind s = shtl_shellFromName("idk", 3);    // SK_unknown
 */
ShellKind shtl_shellFromName(const char* name, unsigned int nameLen);

/*
 * shtl_sendEnvVar  -  Queue an environment variable for the
 *                      calling shell via stderr.
 *
 * Appends "name=value\n" to an internal buffer.  The buffer is flushed
 * to stderr when shtl_exit(0) or shtl_exitNow() is called, and the
 * process exits with SHTL_ENV_CODE (89) so the shell wrapper exports
 * the variables.
 *
 * Parameters:
 *   name      - variable name (e.g. "PATH")
 *   nameLen   - length of `name`
 *   value     - variable value (e.g. "/usr/local/bin:/usr/bin")
 *   valueLen  - length of `value`
 *
 * Returns:
 *   true on success, false if the internal buffer is full.
 *
 * Example:
 *   shtl_sendEnvVar("EDITOR", 6, "vim", 3);
 *   shtl_sendEnvVar("PATH",   4, "/opt/bin", 8);
 *   return shtl_exit(0);
 *   // stderr: "EDITOR=vim\nPATH=/opt/bin\n"  exit code: 89
 */
bool shtl_sendEnvVar(const char* name, unsigned int nameLen,
                     const char* value, unsigned int valueLen);

/*
 * shtl_sendCmd  -  Queue a shell command for the calling shell
 *                  via stderr.
 *
 * Appends "command\n" to an internal buffer.  The buffer is flushed
 * to stderr when shtl_exit(0) or shtl_exitNow() is called, and the
 * process exits with SHTL_EXE_CODE (90) so the shell wrapper executes
 * the commands.
 *
 * Parameters:
 *   command     - command text (e.g. "cd /tmp")
 *   commandLen  - length of `command`
 *
 * Returns:
 *   true on success, false if the internal buffer is full.
 *
 * Example:
 *   shtl_sendCmd("cd /tmp", 7);
 *   return shtl_exit(0);
 *   // stderr: "cd /tmp\n"  exit code: 90
 */
bool shtl_sendCmd(const char* command, unsigned int commandLen);

/*
 * shtl_handleArgs  -  Intercept built-in shelltalk CLI commands.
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
 *   true  - a built-in command was recognized and handled.
 *           The caller MUST return *ret immediately.
 *   false - argv[1] is not a shelltalk command.
 *           The caller should proceed with its own argument parsing.
 *
 * Example:
 *   int main(int argc, char* argv[]) {
 *       int ret;
 *       if (shtl_handleArgs(argc, argv, &ret))
 *           return ret;
 *       // ~~~ your own args ~~~
 *   }
 */
bool shtl_handleArgs(unsigned int argCount, char* argValue[], int* ret);

/*
 * shtl_exit  -  Flush the stderr pipe and return the exit code.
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
 *   return shtl_exit(0);
 */
int shtl_exit(int code);

/*
 * shtl_exitNow  -  Immediately exit the process with the protocol.
 *
 * Like shtl_exit(), but calls exit() directly instead of returning.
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
 *       shtl_exitNow();   // exits immediately, no pipe flush needed
 *   }
 *   shtl_sendEnvVar("RESULT", 6, "ok", 2);
 *   shtl_exitNow();       // flushes "RESULT=ok\n" to stderr, exits 89
 */
void shtl_exitNow(void);

/*
 * shtl_initScript  -  Copy the init template for a shell into a buffer.
 *
 * The init template is the complete shell function source code that
 * wraps the CLI program.  Typically you print it to stdout when the
 * user passes SHTL_INIT_CMD (though shtl_handleArgs does this
 * for you).
 *
 * Parameters:
 *   shell   - target shell (SK_bash, SK_zsh, etc.)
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
 *   unsigned int n = shtl_initScript(SK_bash, buf, sizeof(buf));
 *   buf[n] = '\0';
 *   fputs(buf, stdout);
 */
unsigned int shtl_initScript(ShellKind shell, char* outBuf, unsigned int bufSize);

/*
 * shtl_plug  -  Install shell integration for the given shell.
 *
 * For bash / zsh / sh / fish / powershell:
 *   Appends a 3-line eval/source block to the shell's RC file.
 *   The block is marked with SHTL_LINE_END_MARKER for safe removal.
 *   Idempotent: if the marker is already present, does nothing.
 *
 * For cmd (Windows only):
 *   Creates <name>-wrapper.cmd and <name>-macro.cmd next to the
 *   executable, then registers the macro file in
 *   HKCU\Software\Microsoft\Command Processor\AutoRun.
 *
 * Parameters:
 *   shell  - target shell
 *
 * Returns:
 *   true on success (or already installed), false on failure.
 *
 * Example:
 *   shtl_plug(SK_bash);   // adds to ~/.bashrc
 *   shtl_plug(SK_zsh);    // adds to ~/.zshrc
 *   shtl_plug(SK_fish);   // adds to ~/.config/fish/config.fish
 */
bool shtl_plug(ShellKind shell);

/*
 * shtl_unplug  -  Remove shell integration for the given shell.
 *
 * For bash / zsh / sh / fish / powershell:
 *   Strips every line ending with SHTL_LINE_END_MARKER from the
 *   shell's RC file.  This cleanly removes the setup block without
 *   affecting other content.
 *
 * For cmd (Windows only):
 *   Deletes <name>-wrapper.cmd and <name>-macro.cmd, and clears
 *   the HKCU AutoRun entry (only if it points to our macro file).
 *
 * Parameters:
 *   shell  - target shell
 *
 * Returns:
 *   true on success, false on failure.
 *
 * Example:
 *   shtl_unplug(SK_bash);  // removes marked lines from ~/.bashrc
 */
bool shtl_unplug(ShellKind shell);

#endif // SHTL_H