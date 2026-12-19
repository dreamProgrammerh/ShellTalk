#ifndef SHELLTALK_H
#define SHELLTALK_H 1
#include <stdint.h>

/* %%%%%%%%%%%%%%%%%%%%%%%%%%% shstr.h %%%%%%%%%%%%%%%%%%%%%%%%%%%% */
/*
 * ShString - a counted string view used throughout ShellTalk.
 *
 *   str - pointer to the string data (not NUL-terminated, may be NULL if len is 0)
 *   len - number of bytes in the string
 *
 * SHS(string, length) builds a ShString from a pointer + explicit length.
 * SHSL(string) builds a ShString from a string literal (excludes the NUL).
 */
typedef struct ShString ShString;
struct ShString {
    const char* const   str;
    uint32_t            len;
};

#define SHS(string, length) ((ShString){string,length})
#define SHSL(string) ((ShString){string,sizeof(string)-1})

/* %%%%%%%%%%%%%%%%%%%%%%%%% protocol.h %%%%%%%%%%%%%%%%%%%%%%%%%%% */
typedef int res_t;
enum {
  ResT_Fail     = -1,
  ResT_Success  =  0,
};

#define SHTC_RETURN    69
#define SHTC_PING      00
#define SHTC_UNINSTALL 01
#define SHTC_REFRESH   02

#define SHTC_STVAR     10
#define SHTC_UNVAR     11
#define SHTC_AP_PATH   12
#define SHTC_PP_PATH   13
#define SHTC_VAR_FILE  14
#define SHTC_RELOAD_EN 15

#define SHTC_CMD       20
#define SHTC_CD        21
#define SHTC_MKDIR     22
#define SHTC_MKFILE    23
#define SHTC_RMDIR     24
#define SHTC_RMFILE    25
#define SHTC_COPY      26
#define SHTC_MOVE      27

#define SHTC_ERROR     30
#define SHTC_FMT_ERROR 31
#define SHTC_WARNING   32
#define SHTC_INFO      33
#define SHTC_SUCCESS   34

/*
Opcodes use a two-digit decimal number. The first digit identifies the
**category**, the second digit identifies the **specific operation** within
that category.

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
*/

// Category 0x
res_t shtPing(void);                                                // 00
res_t shtUninstall(void);                                           // 01
res_t shtRefresh(void);                                             // 02

// Category 1x
res_t shtStVar(ShString key, ShString val);                         // 10
res_t shtUnVar(ShString key);                                       // 11
res_t shtApPath(ShString path);                                     // 12
res_t shtPpPath(ShString path);                                     // 13
res_t shtVarFile(ShString key, ShString path);                      // 14
res_t shtReloadEnv(ShString path);                                  // 15

// Category 2x
res_t shtCmd(ShString command);                                     // 20
res_t shtCd(ShString dir);                                          // 21
res_t shtMkDir(ShString path);                                      // 22
res_t shtMkFile(ShString path);                                     // 23
res_t shtRmDir(ShString path);                                      // 24
res_t shtRmFile(ShString path);                                     // 25
res_t shtCopy(ShString src, ShString dst);                          // 26
res_t shtMove(ShString oPath, ShString nPath);                      // 27

// Category 3x
res_t shtError(ShString message);                                   // 30
res_t shtFmtError(ShString title, ShString message, uint32_t code); // 31
res_t shtWarning(ShString message);                                 // 32
res_t shtInfo(ShString message);                                    // 33
res_t shtSuccess(ShString message);                                 // 34

/* %%%%%%%%%%%%%%%%%%%%%%%%%% plugin.h %%%%%%%%%%%%%%%%%%%%%%%%%%%% */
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

#endif /* SHELLTALK_H */
#if SHELLTALK_C
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* %%%%%%%%%%%%%%%%%%%%%%% stringbuilder.h %%%%%%%%%%%%%%%%%%%%%%%% */
typedef struct {
    uint32_t len;
    uint32_t cap;
    char* buf;
} StringBuilder;

#define self StringBuilder* sb

int strbInit(self, uint32_t cap);
void strbRelease(self);
int strbEnsure(self, uint32_t newLen);

int strbAp(self, const char* data, uint32_t len);
int strbApChr(self, char ch);
int strbApU32(self, uint32_t val);
int strbApI32(self, int32_t val);

#undef self

/* %%%%%%%%%%%%%%%%%%%%%%%%%% shells.h %%%%%%%%%%%%%%%%%%%%%%%%%%%% */
/* ============================================================ *
 * Macros                                                       *
 * ============================================================ */

#define SHTL_COMMENT_BASH "#"
#define SHTL_COMMENT_SH "#"
#define SHTL_COMMENT_ZSH "#"
#define SHTL_COMMENT_FISH "#"
#define SHTL_COMMENT_PWSH "#"
#define SHTL_COMMENT_CMD "::"
#define SHTL_COMMENT_CMD_INLINE "&::"

/*
 * User-overridable config macros (define before including shells.h,
 * or in config.h). Defaults apply if left undefined.
 *
 *   SHTL_NAME              - program name, becomes the shell wrapper function name
 *   SHTL_UNIQUE            - unique tag, feeds into SHTL_MARKER for RC-file line tagging
 *   SHTL_FLAG_START        - prefix for the init/flag CLI command
 *   SHTL_FLAG_END          - suffix marking the end of a flag block
 *   SHTL_FLAG_PLUG         - prefix for the plug (install) command
 *   SHTL_FLAG_UNPLUG       - prefix for the unplug (remove) command
 *   SHTL_END_MSG           - message printed when integration is removed (unplug)
 *   SHTL_ADD_MARKERS       - 0/1: whether to tag RC-file lines with SHTL_MARKER
 *   SHTL_MARKER            - tag appended to RC-file lines (built from SHTL_UNIQUE)
 *   SHTL_PROGRAM           - program path: "|%program%|" placeholder when SHTL_PROGRAM_IS_RUNTIME=1,
 *                               literal name (SHTL_NAME) when 0.
 *   SHTL_PROGRAM_IS_RUNTIME - 0/1: when 1 (default), SHTL_PROGRAM is the runtime
 *                                 placeholder "|%program%|" replaced at program start;
 *                                 when 0, SHTL_PROGRAM is a compile-time literal
 *                                 (defaults to SHTL_NAME if undefined).
 */
#ifndef SHTL_NAME
#  define SHTL_NAME "shtl"
#endif

#ifndef SHTL_UNIQUE
#  define SHTL_UNIQUE "ST"
#endif

#ifndef SHTL_PROGRAM_IS_RUNTIME
#  define SHTL_PROGRAM_IS_RUNTIME 1
#endif

#if SHTL_PROGRAM_IS_RUNTIME
#  ifdef SHTL_PROGRAM
#    undef SHTL_PROGRAM
#  endif
#  define SHTL_PROGRAM "|%program%|"
#else
#  ifndef SHTL_PROGRAM
#    ifdef _WIN32
#      define SHTL_PROGRAM SHTL_NAME ".exe"
#    else
#      define SHTL_PROGRAM SHTL_NAME
#    endif
#  endif
#endif

#ifndef SHTL_FLAG_START
#  define SHTL_FLAG_START "shtl:"
#endif

#ifndef SHTL_FLAG_END
#  define SHTL_FLAG_END "e:shtl:"
#endif

#ifndef SHTL_FLAG_PLUG
#  define SHTL_FLAG_PLUG "p:shtl:"
#endif

#ifndef SHTL_FLAG_UNPLUG
#  define SHTL_FLAG_UNPLUG "u:shtl:"
#endif

#ifndef SHTL_END_MSG
#  define SHTL_END_MSG SHTL_NAME ": shell integration removed"
#endif

#ifndef SHTL_ADD_MARKERS
#  define SHTL_ADD_MARKERS 0
#endif

#define SHTL_MARKER "S<" SHTL_UNIQUE ">T"

/* ============================================================ *
 * Embedded shell init config                                   *
 * ============================================================ */

extern const char* g_startScriptBash;
extern const char* g_startScriptSh;
extern const char* g_startScriptZsh;
extern const char* g_startScriptFish;
extern const char* g_startScriptPwsh;
extern const char* g_startScriptCmd;

/* ============================================================ *
 * Setup lines (what gets written into each shell's RC file)    *
 * ============================================================ */

#define SHTL_SETUP_BASH   "eval \"$(" SHTL_PROGRAM " " SHTL_FLAG_START "bash)\""
#define SHTL_SETUP_SH     "eval \"$(" SHTL_PROGRAM " " SHTL_FLAG_START "sh)\""
#define SHTL_SETUP_ZSH    "eval \"$(" SHTL_PROGRAM " " SHTL_FLAG_START "zsh)\""
#define SHTL_SETUP_FISH   SHTL_PROGRAM " " SHTL_FLAG_START "fish | source"
#define SHTL_SETUP_PWSH   "Invoke-Expression ((" SHTL_PROGRAM " " SHTL_FLAG_START "pwsh) -join \"`n\")"
/* CMD uses init.cmd as RC file, registered via Windows AutoRun.
 * The AutoRun value (HKCU\Software\Microsoft\Command Processor\AutoRun)
 * is set to `call "<home>\init.cmd"` so every CMD session sources it.
 * Inline scripts from AutoRun are written to init.cmd prefixed with `@echo off`.
 *
 *   reg add "HKCU\Software\Microsoft\Command Processor" \
 *      /v AutoRun /t REG_EXPAND_SZ /d 'call "<home>\init.cmd"' /f
 */
#define SHTL_SETUP_CMD    "set \"SHTLSCRIPT=%TEMP%\\.shtl_%RANDOM%.cmd\"\n" \
                          "doskey " SHTL_NAME "=" SHTL_PROGRAM " " SHTL_FLAG_START "cmd $G \"%SHTLSCRIPT%\" " \
                          "$T call \"%SHTLSCRIPT%\" $* $T del \"%SHTLSCRIPT%\" 2$G nul"

/* %%%%%%%%%%%%%%%%%%%%%%% stringbuilder.c %%%%%%%%%%%%%%%%%%%%%%%% */
#define self StringBuilder* sb

int strbEnsure(self, uint32_t newLen) {
    if (newLen <= sb->cap) return 0;
    char* newBuf = realloc(sb->buf, (size_t)sb->cap * 2);
    if (!newBuf) return 1;
    sb->buf = newBuf;
    sb->cap *= 2;
    return 0;
}

int strbInit(self, uint32_t cap) {
    sb->buf = malloc(cap);
    if (!sb->buf) return 1;
    sb->cap = cap;
    sb->len = 0;
    return 0;
}

void strbRelease(self) {
    free(sb->buf);
    sb->buf = NULL;
    sb->cap = 0;
    sb->len = 0;
}

int strbAp(self, const char* restrict data, uint32_t len) {
    if (strbEnsure(sb, sb->len + len)) return 1;
    for (uint32_t i = 0; i < len; i++) {
        sb->buf[sb->len++] = data[i];
    }
    return 0;
}

int strbApChr(self, char ch) {
    if (strbEnsure(sb, sb->len + 1)) return 1;
    sb->buf[sb->len++] = ch;
    return 0;
}

int strbApU32(self, uint32_t val) {
    // u32 (sizeof("4294967295") - 1) = 10

    if (val == 0) {
        if (strbEnsure(sb, sb->len + 1)) return 1;
        sb->buf[sb->len++] = '0';
        return 0;
    }

    char buf[10];
    uint32_t idx = 0;

    while (val > 0) {
        uint32_t digit = val % 10;
        buf[idx++] = (char)('0' + digit);
        val /= 10;
    }

    if (strbEnsure(sb, sb->len + idx)) return 1;
    for (uint32_t i = idx; i-- > 0;) {
        sb->buf[sb->len++] = buf[i];
    }

    return 0;
}

int strbApI32(self, int32_t val) {
    // i32 (sizeof("-2147483647") - 1) = 11

    if (val == 0) {
        if (strbEnsure(sb, sb->len + 1)) return 1;
        sb->buf[sb->len++] = '0';
        return 0;
    }

    char buf[11];
    uint32_t idx = 0;

    int sign = val < 0 ? -1 : 1;

    if (val == INT32_MIN) val = INT32_MAX;
    else                  val *= sign;

    if (sign == -1) {
        buf[idx++] = '-';
    }

    while (val > 0) {
        uint32_t digit = val % 10;
        buf[idx++] = (char)('0' + digit);
        val /= 10;
    }

    if (strbEnsure(sb, sb->len + idx)) return 1;

    uint32_t stop = 0;
    if (sign == -1) {
        stop = 1;
        sb->buf[sb->len++] = '-';
    }

    for (uint32_t i = idx; i-- > stop;) {
        sb->buf[sb->len++] = buf[i];
    }

    return 0;
}

#undef self

/* %%%%%%%%%%%%%%%%%%%%%%%%% protocol.c %%%%%%%%%%%%%%%%%%%%%%%%%%% */
StringBuilder shtSb = {0};

#define SHSS(x) #x

#define AP_CODE(code) \
    strbAp(&shtSb, SHSS(code) "|", sizeof(SHSS(code)))

#define AP_SHS(s) \
    strbAp(&shtSb, (s).str, (s).len)

#define AP_STR(s) \
    strbAp(&shtSb, s, sizeof(s)-1)

#define AP_CHR(c) \
    strbApChr(&shtSb, c)


res_t shtPing(void) {
    AP_CODE(SHTC_PING);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtUninstall(void) {
    AP_CODE(SHTC_UNINSTALL);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtRefresh(void) {
    AP_CODE(SHTC_REFRESH);
    AP_CHR('\n');
    return ResT_Success;
}


res_t shtStVar(ShString key, ShString val) {
    AP_CODE(SHTC_STVAR);
    AP_SHS(key);
    AP_CHR('=');
    AP_SHS(val);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtUnVar(ShString key) {
    AP_CODE(SHTC_UNVAR);
    AP_SHS(key);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtApPath(ShString path) {
    AP_CODE(SHTC_AP_PATH);
    AP_SHS(path);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtPpPath(ShString path) {
    AP_CODE(SHTC_PP_PATH);
    AP_SHS(path);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtVarFile(ShString key, ShString path) {
    AP_CODE(SHTC_VAR_FILE);
    AP_SHS(key);
    AP_CHR(':');
    AP_SHS(path);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtReloadEnv(ShString path) {
    AP_CODE(SHTC_RELOAD_ENV);
    AP_SHS(path);
    AP_CHR('\n');
    return ResT_Success;
}


res_t shtCmd(ShString command) {
    AP_CODE(SHTC_CMD);
    AP_SHS(command);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtCd(ShString dir) {
    AP_CODE(SHTC_CD);
    AP_SHS(dir);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtMkDir(ShString path) {
    AP_CODE(SHTC_MKDIR);
    AP_SHS(path);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtMkFile(ShString path) {
    AP_CODE(SHTC_MKFILE);
    AP_SHS(path);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtRmDir(ShString path) {
    AP_CODE(SHTC_RMDIR);
    AP_SHS(path);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtRmFile(ShString path) {
    AP_CODE(SHTC_RMFILE);
    AP_SHS(path);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtCopy(ShString src, ShString dst) {
    AP_CODE(SHTC_COPY);
    AP_CHR('\'');
    AP_SHS(src);
    AP_STR("' '");
    AP_SHS(dst);
    AP_CHR('\'');
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtMove(ShString oPath, ShString nPath) {
    AP_CODE(SHTC_MOVE);
    AP_CHR('\'');
    AP_SHS(oPath);
    AP_STR("' '");
    AP_SHS(nPath);
    AP_CHR('\'');
    AP_CHR('\n');
    return ResT_Success;
}


res_t shtError(ShString message) {
    AP_CODE(SHTC_ERROR);
    AP_SHS(message);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtFmtError(ShString title, ShString message, uint32_t code) {
    AP_CODE(SHTC_FMT_ERROR);
    AP_SHS(title);
    AP_CHR(':');
    AP_SHS(message);
    AP_CHR(':');
    strbApU32(&shtSb, code);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtWarning(ShString message) {
    AP_CODE(SHTC_WARNING);
    AP_SHS(message);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtInfo(ShString message) {
    AP_CODE(SHTC_INFO);
    AP_SHS(message);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtSuccess(ShString message) {
    AP_CODE(SHTC_SUCCESS);
    AP_SHS(message);
    AP_CHR('\n');
    return ResT_Success;
}


int _shtStart(void) {
    if (strbInit(&shtSb, 256)) return 1;
    return 0;
}

void _shtEnd(void) {
    strbRelease(&shtSb);
}

int _shtFlush(void) {
    if (shtSb.buf == NULL) return 1;
    if (shtSb.len == 0) return 0;
    if (fprintf(stderr, "%.*s", shtSb.len, shtSb.buf) < 0)
        return 1;
    shtSb.len = 0;
    return 0;
}

int _shtExit(int code) {
    if (shtSb.buf == NULL) return code;
    if (shtSb.len == 0) return code;
    return SHTC_RETURN;
}

#undef AP_CODE
#undef AP_SHS
#undef AP_STR
#undef AP_CHR

/* %%%%%%%%%%%%%%%%%%%%%%%%%% plugin.c %%%%%%%%%%%%%%%%%%%%%%%%%%%% */
/* ================================================================== *
 *  Platform detection                                                *
 * ================================================================== */

#define SHTL_WIN    0
#define SHTL_POSIX  0

#ifdef _WIN32
#  undef SHTL_WIN
#  define SHTL_WIN    1
#else
#  undef SHTL_POSIX
#  define SHTL_POSIX  1
#endif

/* Platform path separator. */
#if SHTL_WIN
#  define SHTL_SEP '\\'
#  define SHTL_ALT_SEP '/'
#  define SHTL_IS_SEP(c) ((c) == '\\' || (c) == '/')
#else
#  define SHTL_SEP '/'
#  define SHTL_IS_SEP(c) ((c) == '/')
#endif

#if SHTL_WIN
#  include <windows.h>
#  include <direct.h> // for mkdir()
#  ifdef _MSC_VER
#    pragma comment(lib, "advapi32")
#  endif
#else
#  include <sys/stat.h>
#  include <sys/types.h> // for ssize_t
#endif

/* ================================================================== *
 *  Macros                                                            *
 * ================================================================== */

#define _SHTL_INIT_MEMORY 8192/*KB*/

/* ================================================================== *
 *  Protocol Internal API                                             *
 * ================================================================== */

extern int _shtStart(void);
extern void _shtEnd(void);
extern int _shtFlush(void);
extern int _shtExit(int code);

/* ================================================================== *
 *  ShellKind Names                                                   *
 * ================================================================== */

const char* ShellKind_names[ShellKind_COUNT] = {
  "unknown",
  "sh",
  "bash",
  "zsh",
  "fish",
  "pwsh",
  "cmd",
};

const char* ShtlErr_names[ShellKind_COUNT] = {
  "Success",
  "AlreadyOk",
  "NoOp",
  "Failed",
  "FailedToSetup",
  "UnsupportedShell",
  "UnsupportedShellForOs",
};

/* ================================================================== *
 *  Logging                                                           *
 * ================================================================== */

static struct {
    bool error;
    bool info;
    bool verbose;
    bool log;
} _shtlLogSettings = {
    .error = true,
    .info  = true,
    .verbose = false,
};

static void _shtlVLog(FILE* stream, const char* fmt, va_list args) {
    fprintf(stream, SHTL_NAME ": ");
    vfprintf(stream, fmt, args);
    fputc('\n', stream);
}

static void _shtlError(const char* fmt, ...) {
    if (!_shtlLogSettings.error) return;
    va_list args;
    va_start(args, fmt);
    _shtlVLog(stderr, fmt, args);
    va_end(args);
}

static void _shtlInfo(const char* fmt, ...) {
    if (!_shtlLogSettings.info) return;
    va_list args;
    va_start(args, fmt);
    _shtlVLog(stdout, fmt, args);
    va_end(args);
}

static void _shtlVerbose(const char* fmt, ...) {
    if (!_shtlLogSettings.verbose) return;
    va_list args;
    va_start(args, fmt);
    _shtlVLog(stdout, fmt, args);
    va_end(args);
}

static void _shtlLog(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    _shtlVLog(stdout, fmt, args);
    va_end(args);
}

/* ================================================================== *
 *  Internal State                                                    *
 * ================================================================== */

/* Bump allocator - used for transient paths during plug/unplug. */
static struct {
    uint8_t* mem;
    uint32_t usd;
    uint32_t cap;
} _shtlArena = { NULL, 0, 0 };

/* Resolved once at init time. */
static struct {
    const char* home;   // user's home directory
    const char* program;
    uint32_t homeL;
    uint32_t programL;
} _shtlPath = { NULL, NULL, 0, 0 };

/* ================================================================== *
 *  Arena Allocator                                                   *
 *                                                                    *
 *  A simple bump allocator used for building file paths and other    *
 *  short-lived strings during plug / unplug.  Not general-purpose;   *
 *  call _shtlDestroy() to release everything at once.                *
 * ================================================================== */

/* Initialize bump allocator with `size` bytes.  Returns 0 on success, 1 on failure. */
static int _shtlArenaInit(uint32_t size) {
    _shtlArena.mem = malloc(size);
    if (!_shtlArena.mem) return 1;
    _shtlArena.cap = size;
    _shtlArena.usd = 0;
    return 0;
}

/* Free all arena memory and reset state. */
static void _shtlArenaDestroy(void) {
    free(_shtlArena.mem);
    _shtlArena.mem = NULL;
    _shtlArena.usd = 0;
    _shtlArena.cap = 0;
}

/* Return pointer to next free byte in the arena. */
static uint8_t* _shtlArenaPointer(void) {
    return _shtlArena.mem + _shtlArena.usd;
}

/* Bump-allocate `size` bytes.  Returns NULL if out of space. */
static uint8_t* _shtlArenaAlloc(uint32_t size) {
    if (_shtlArena.usd + size > _shtlArena.cap) {
        return NULL;
    }
    uint8_t* p = _shtlArena.mem + _shtlArena.usd;
    _shtlArena.usd += size;
    return p;
}

/* Release `size` bytes from the top of the arena bump pointer. */
static void _shtlArenaDealloc(uint32_t size) {
    if (_shtlArena.usd < size) {
        _shtlArena.usd = 0;
        return;
    }
    _shtlArena.usd -= size;
}

/* Peek at the next `size` bytes without committing. */
static uint8_t* _shtlArenaWant(uint32_t size) {
    if (_shtlArena.usd + size > _shtlArena.cap) return NULL;
    return _shtlArena.mem + _shtlArena.usd;
}

/* Return remaining space in arena. */
static uint32_t _shtlArenaSpace(void) {
    return _shtlArena.cap - _shtlArena.usd;
}

/* ================================================================== *
 *  Platform Initialization / Teardown                                *
 * ================================================================== */

/* Resolve user's home directory into _shtlPath.home.  Returns 0 on success, 1 on failure. */
static int _shtlResolveHome(void) {
    _shtlPath.home = getenv("HOME");
    #if SHTL_WIN
        if (!_shtlPath.home) _shtlPath.home = getenv("USERPROFILE");
        if (_shtlPath.home) goto success;

        const char* drive = getenv("HOMEDRIVE");
        const char* path  = getenv("HOMEPATH");
        if (!drive || !path) goto failed;

        _shtlPath.home = (char*)_shtlArenaPointer();
        if (!_shtlArenaAlloc(snprintf(
            (char*)_shtlPath.home, _shtlArenaSpace(), "%s%s", drive, path) + 1))
            goto failed;
    #else
        if (!_shtlPath.home) goto failed;
        else goto success;
    #endif

    success:
    _shtlVerbose("home resolved to %s", _shtlPath.home);
    _shtlPath.homeL = strlen(_shtlPath.home);
    return 0;

    failed:
    _shtlError("failed to resolve home directory");
    return 1;
}

/* Free all internal state. Called after every public API call that
 * touches the arena (plug, unplug, arg handling). */
static void _shtlDestroy(void) {
    _shtlArenaDestroy();
    _shtlPath.home = NULL;
    _shtlPath.homeL = 0;
    _shtlPath.program = NULL;
    _shtlPath.programL = 0;
}

/* Resolve _shtlPath.home.
 * Must be called before any operation that needs the user's home directory. */
static int _shtlInit(void) {
    if (_shtlArenaInit(8192)) return 1;

    if (_shtlResolveHome()) {
        _shtlDestroy();
        return 1;
    }

    return 0;
}

/* Single-directory create.  Ignores EEXIST. */
static void _shtlMkdir(const char* path) {
    int rc;
    #if SHTL_WIN
        rc = _mkdir(path);
    #else
        rc = mkdir(path, 0755);
    #endif
    if (rc != 0) {
        _shtlVerbose("mkdir failed for %s (may already exist)", path);
    }
}

/* ================================================================== *
 *  File I/O                                                          *
 * ================================================================== */

/*
 * Ensure all parent directories of `path` exist, creating them as needed.
 * Returns true on success, false on failure.
 */
static bool _shtlEnsureParentDirs(const char* path, const uint32_t pathLen) {
    char* tmp = (char*)_shtlArenaWant(pathLen+1);
    if (!tmp) return false;
    uint32_t n = pathLen;

    for (uint32_t i = 0; i < n; i++)
        tmp[i] = path[i];
    tmp[n] = '\0';

    // Find the last path separator
    while (n > 0 && !SHTL_IS_SEP(tmp[n])) n--;
    if (n == 0) return true;
    tmp[n] = '\0';

    for (char* p = tmp + 1; *p; p++) {
        if (SHTL_IS_SEP(*p)) {
            *p = '\0';
            _shtlMkdir(tmp);
            *p = SHTL_SEP;
        }
    }
    _shtlMkdir(tmp);
    return true;
}

/*
 * Write `data` to `path`, creating parent directories as needed.
 * Returns true on success, false on failure.
 */
static bool _shtlWriteFile(const char* path, const uint32_t pathLen, const char* data, size_t len) {
    if (!_shtlEnsureParentDirs(path, pathLen)) return false;

    FILE* f = fopen(path, "wb");
    if (!f) {
        _shtlError("failed to open file for write: %s", path);
        return false;
    }
    size_t w = fwrite(data, 1, len, f);
    fclose(f);
    return w == len;
}

/*
 * Append `data` to `path`, creating parent directories as needed.
 * Returns true on success, false on failure.
 */
static bool _shtlAppendFile(const char* path, const uint32_t pathLen, const char* data, size_t len) {
    if (!_shtlEnsureParentDirs(path, pathLen)) return false;

    FILE* f = fopen(path, "ab");
    if (!f) {
        _shtlError("failed to open file for append: %s", path);
        return false;
    }
    size_t w = fwrite(data, 1, len, f);
    fclose(f);
    return w == len;
}

/*
 * Read an entire file into an allocated, NUL-terminated buffer.
 * Sets *outLen when non-NULL.  Returns 0 on any failure.
 *
 * Uses malloc/free instead of the arena: file sizes are not bounded
 * and could easily exhaust the small bump allocator.
 */
static size_t _shtlReadFile(const char* path, const uint32_t pathLen, char** out) {
    (void) pathLen;
    FILE* f = fopen(path, "rb");
    if (!f) {
        _shtlVerbose("file not found or cannot open for read: %s", path);
        return 0;
    }

    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (len < 0) {
        fclose(f);
        _shtlError("failed to stat file: %s", path);
        return 0;
    }

    char* buf = malloc((size_t)len + 1);
    if (!buf) {
        fclose(f);
        _shtlError("failed to allocate %zu bytes for file: %s", (size_t)len + 1, path);
        return 0;
    }

    size_t n = fread(buf, 1, (size_t)len, f);
    if (n != (size_t)len) {
        fclose(f);
        free(buf);
        _shtlError("failed to read file: %s", path);
        return 0;
    }
    buf[n] = '\0';
    fclose(f);

    *out = buf;
    _shtlVerbose("read %zu bytes from %s", n, path);
    return n;
}

/*
 * Returns true if `path` exists on disk. Used to distinguish "file missing"
 * (expected, create it) from "file unreadable" (genuine error) in shtlPlug.
 */
static bool _shtlFileExists(const char* path) {
#if SHTL_WIN
    DWORD attr = GetFileAttributesA(path);
    return attr != INVALID_FILE_ATTRIBUTES;
#else
    struct stat st;
    return stat(path, &st) == 0;
#endif
}

/* ================================================================== *
 *  CMD Integration (Windows only)                                    *
 *                                                                    *
 *  CMD uses "<home>/init.cmd" as its RC file.  The Windows registry  *
 *  AutoRun value (HKCU\Software\Microsoft\Command Processor\AutoRun) *
 *  is set to `call "<home>\init.cmd"` so every CMD session sources   *
 *  it.  If the AutoRun value holds an inline script rather than a    *
 *  path to an existing .cmd/.bat/.exe, the script is written to      *
 *  init.cmd prefixed with `@echo off`.                               *
 *                                                                    *
 *  Registration:                                                     *
 *    reg add "HKCU\Software\Microsoft\Command Processor"             *
 *          /v AutoRun /t REG_EXPAND_SZ /d 'call "<home>\init.cmd"' /f*
 * ================================================================== */

#if SHTL_WIN

/* Read CMD AutoRun registry value into `out`.  Returns bytes written,
 * or 0 if not found or on failure. */
static uint32_t _shtlCmdGetAutoRun(char* out, uint32_t outMax) {
    DWORD size = 0;
    LSTATUS st;

    st = RegGetValueA(HKEY_CURRENT_USER, "Software\\Microsoft\\Command Processor",
                      "AutoRun", RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ,
                      NULL, NULL, &size);

    if (st != ERROR_SUCCESS) {
        _shtlVerbose("CMD AutoRun registry value not found (code %ld)", (long)st);
        return 0;
    }
    if (size > outMax) {
        _shtlError("CMD AutoRun value too large (%lu bytes > %u)", (unsigned long)size, outMax);
        return 0;
    }

    size = outMax;
    st = RegGetValueA(HKEY_CURRENT_USER, "Software\\Microsoft\\Command Processor",
                      "AutoRun", RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ,
                      NULL, out, &size);

    if (st != ERROR_SUCCESS) {
        _shtlVerbose("CMD AutoRun registry value read failed (code %ld)", (long)st);
        return 0;
    }

    return (uint32_t)size;
}

/*
 * Set the CMD AutoRun registry value for the current user.
 * Returns true on success, false on failure.
 */
static bool _shtlCmdSetAutoRun(const char* content, uint32_t contentL) {
    HKEY key;
    LONG rc = RegOpenKeyExA(HKEY_CURRENT_USER,
            "Software\\Microsoft\\Command Processor",
            0, KEY_SET_VALUE, &key);

    if (rc == ERROR_FILE_NOT_FOUND) {
        DWORD disp = 0;
        rc = RegCreateKeyExA(HKEY_CURRENT_USER,
                "Software\\Microsoft\\Command Processor",
                0, NULL, REG_OPTION_NON_VOLATILE,
                KEY_SET_VALUE, NULL, &key, &disp);
    } else if (rc != ERROR_SUCCESS) {
        _shtlError("failed to open CMD AutoRun registry key (code %ld)", (long)rc);
        return false;
    }

    if (rc != ERROR_SUCCESS)
        return false;

    LONG setRc = RegSetValueExA(key, "AutoRun", 0, REG_EXPAND_SZ,
                                (const BYTE*)content, (DWORD)contentL + 1);
    RegCloseKey(key);
    if (setRc != ERROR_SUCCESS) {
        _shtlError("failed to set CMD AutoRun registry value (code %ld)", (long)setRc);
        return false;
    }
    return true;
}

/* Helper: case-insensitive extension comparison (ASCII paths) */
static int _shtlExtMatch(const char* name, uint32_t nameLen, const char* ext) {
    uint32_t extLen = (uint32_t)strlen(ext);
    if (nameLen < extLen) return 0;
    const char* p = name + nameLen - extLen;
    for (uint32_t i = 0; i < extLen; i++) {
        char a = p[i], b = ext[i];
        if (a >= 'A' && a <= 'Z') a += 32;
        if (b >= 'A' && b <= 'Z') b += 32;
        if (a != b) return 0;
    }
    return 1;
}

/*
 * Find whether AutoRun content is a path to an existing .cmd/.bat/.exe
 * Returns pointer into `content` and its length via out params.
 * Returns length 0 if not a path (i.e., it's a script/command line).
 */
static uint32_t _shtlCmdFindPath(const char* content, uint32_t contentLen,
                                 const char** outPath, uint32_t* outPathLen) {
    *outPath = NULL;
    *outPathLen = 0;
    if (!content || contentLen == 0) return 0;

    const char* p = content;
    uint32_t remaining = contentLen;

    // Skip leading whitespace
    while (remaining > 0 && (*p == ' ' || *p == '\t')) { p++; remaining--; }
    if (remaining == 0) return 0;

    // Skip "call" prefix if present (e.g. AutoRun: call "C:\path\init.cmd")
    //  using | 32 on char make it lowercase
    if (remaining >= 5 &&
        ((p[0] | 32) == 'c' &&
         (p[1] | 32) == 'a' &&
         (p[2] | 32) == 'l' &&
         (p[3] | 32) == 'l' &&
         (p[4] == ' ' || p[4] == '\t'))) {
        p += 5; remaining -= 5;
        while (remaining > 0 && (*p == ' ' || *p == '\t')) { p++; remaining--; }
        if (remaining == 0) return 0;
    }

    // If it starts with a quote, extract the quoted segment
    const char* pathStart;
    uint32_t pathLen;

    if (*p == '"') {
        p++; remaining--; // skip opening quote
        pathStart = p;
        while (remaining > 0 && *p != '"') { p++; remaining--; }
        if (remaining == 0) return 0; // unmatched quote, not a valid path
        pathLen = (uint32_t)(p - pathStart);
        // p now points at closing quote; skip it for trailing check
        p++; remaining--;
    } else {
        // Unquoted: take the first token (up to whitespace)
        pathStart = p;
        while (remaining > 0 && *p != ' ' && *p != '\t') { p++; remaining--; }
        pathLen = (uint32_t)(p - pathStart);
    }

    if (pathLen == 0 || pathLen >= MAX_PATH) return 0;

    // Make a null-terminated copy for Windows API
    char pathBuf[MAX_PATH];
    memcpy(pathBuf, pathStart, pathLen);
    pathBuf[pathLen] = '\0';

    // Must have a recognized script/executable extension
    if (!_shtlExtMatch(pathBuf, pathLen, ".cmd") &&
        !_shtlExtMatch(pathBuf, pathLen, ".bat") &&
        !_shtlExtMatch(pathBuf, pathLen, ".exe")) {
        return 0;
    }

    // Must actually exist on disk
    DWORD attr = GetFileAttributesA(pathBuf);
    if (attr == INVALID_FILE_ATTRIBUTES) return 0;
    if (attr & FILE_ATTRIBUTE_DIRECTORY) return 0; // directory, not a script

    // At this point it's a genuine path. Optionally: ensure nothing meaningful follows.
    // If there's leftover non-whitespace (e.g., "script.cmd /arg"), still treat as path
    // (arguments are allowed). For your rc-file use-case, returning the path is fine.

    *outPath = pathStart;
    *outPathLen = pathLen;
    return pathLen;
}

#define _CMDRC_ON_HOME "init.cmd"

/* Build CMD RC file path and ensure AutoRun registry is set.
 * Writes the resolved path to outBuf on success.  Returns length
 * written (>0), or -1 on failure. */
static int32_t _shtlMakeCmdRcPath(char* outBuf, uint32_t bufCap) {
    int32_t res = -1;
    uint32_t da = 0;
    char* autorunContent = (char*)_shtlArenaAlloc(1024);
    uint32_t autorunLen = _shtlCmdGetAutoRun(autorunContent, 1024);
    da += 1024;

    if (autorunLen == 0) {
        char* buf = (char*)_shtlArenaAlloc(256);
        da += 256;
        int32_t n = snprintf(
            buf, 256, "call \"%.*s%c" _CMDRC_ON_HOME "\"",
            _shtlPath.homeL, _shtlPath.home, SHTL_SEP
        );

        if (n > 256 || n < 0) {
            _shtlError("failed to build CMD AutoRun command string");
            goto end;
        }
        if (!_shtlCmdSetAutoRun(buf, n)) {
            goto end;
        }

        // Create init.cmd with @echo off at the top.
        int32_t pathLen = snprintf(
            buf, 256, "%.*s%c" _CMDRC_ON_HOME,
            _shtlPath.homeL, _shtlPath.home, SHTL_SEP
        );

        if (pathLen < 0 || (uint32_t)pathLen >= 256) {
            _shtlError("failed to build CMD init.cmd path");
            goto end;
        }
        if (!_shtlWriteFile(buf, (uint32_t)pathLen, "@echo off\n", 10)) {
            _shtlError("failed to write CMD init.cmd");
            goto end;
        }

        if (pathLen < 0 || (uint32_t)pathLen >= bufCap) {
            _shtlError("CMD RC output buffer too small (%u bytes)", bufCap);
            goto end;
        }

        memcpy(outBuf, buf, pathLen);
        outBuf[pathLen] = '\0';
        res = pathLen;
        goto end;
    }

    const char* p = NULL;
    uint32_t pL = 0;
    _shtlCmdFindPath(autorunContent, autorunLen, &p, &pL);

    if (pL == 0) { // it's not a path, it's a script
        char* buf = (char*)_shtlArenaAlloc(256);
        da += 256;
        int32_t n = snprintf(
            buf, 256, "%.*s%c" _CMDRC_ON_HOME,
           _shtlPath.homeL, _shtlPath.home, SHTL_SEP
        );

        if (n > 256 || n < 0) {
            _shtlError("failed to build CMD init.cmd path");
            goto end;
        }
        if (!_shtlWriteFile(buf, n, "@echo off\n", 10) ||
            !_shtlAppendFile(buf, n, autorunContent, autorunLen)) {
            goto end;
        }

        int32_t pathLen = snprintf(
            outBuf, bufCap, "%.*s%c" _CMDRC_ON_HOME,
            _shtlPath.homeL, _shtlPath.home, SHTL_SEP
        );

        if (pathLen < 0 || (uint32_t)pathLen >= bufCap) {
            _shtlError("CMD RC output buffer too small (%u bytes)", bufCap);
            goto end;
        }

        res = pathLen;
        goto end;
    }

    // it's a path - return it for use
    if (pL >= bufCap) {
        _shtlError("CMD AutoRun path too long (%u bytes > %u)", pL, bufCap);
        goto end;
    }

    memcpy(outBuf, p, pL);
    outBuf[pL] = '\0';
    res = (int32_t)pL;

    end:
    _shtlArenaDealloc(da);
    return res;
}

#undef _CMDRC_ON_HOME

#endif /* SHTL_WIN */

/* ================================================================== *
 *  Shell Metadata                                                    *
 *                                                                    *
 *  Helpers that map a ShellKind to its comment prefix, RC file path, *
 *  setup line, and init template string.                             *
 * ================================================================== */

/* Comment prefix used in RC-file marker lines for each shell. */
static const char* _shtlComment(const ShellKind shell) {
    if (shell == ShellKind_Cmd) return SHTL_COMMENT_CMD_INLINE;
    return SHTL_COMMENT_BASH; // bash, zsh, fish, and powershell all use '#'
}

/* RC file path for a given shell.  Returns the length written to outBuf,
 * or a negative value on failure. */
static int32_t _shtlGetRcPath(const ShellKind shell, char* outBuf, uint32_t bufCap) {
    char* path = NULL;
    switch (shell) {
        case ShellKind_Bash:  path = "%.*s%c.bashrc"; break;
        case ShellKind_Zsh:   path = "%.*s%c.zshrc"; break;
        case ShellKind_Sh:    path = "%.*s%c.profile"; break;
        case ShellKind_Fish:
        #if SHTL_WIN
            path = "%.*s%c.config\\fish\\config.fish";
        #else
            path = "%.*s%c.config/fish/config.fish";
        #endif
            break;
        case ShellKind_Pwsh:
        #if SHTL_WIN
            path = "%.*s%cDocuments\\PowerShell\\Microsoft.PowerShell_profile.ps1";
        #else
            path = "%.*s%c.config/powershell/Microsoft.PowerShell_profile.ps1";
        #endif
            break;

        #if SHTL_WIN
        case ShellKind_Cmd:
            // CMD uses init.cmd as RC file, registered via Windows AutoRun
            return _shtlMakeCmdRcPath(outBuf, bufCap);
        #endif
        default:
            return 0;
    }

    int32_t r = snprintf(outBuf, bufCap, path, _shtlPath.homeL, _shtlPath.home, SHTL_SEP);
    if (r >= (int32_t)bufCap) return -1;
    return r;
}

/* Setup string written into an RC file (eval / source / Invoke-Expression).
 * May contain embedded newlines for multi-line setups (e.g. CMD). */
static const char* _shtlGetSetup(const ShellKind shell) {
    switch (shell) {
        case ShellKind_Bash:  return SHTL_SETUP_BASH;
        case ShellKind_Zsh:   return SHTL_SETUP_ZSH;
        case ShellKind_Sh:    return SHTL_SETUP_SH;
        case ShellKind_Fish:  return SHTL_SETUP_FISH;
        case ShellKind_Pwsh:  return SHTL_SETUP_PWSH;
        case ShellKind_Cmd:   return SHTL_SETUP_CMD;
        default:              return NULL;
    }
}

/* Init template for a given shell, or NULL. */
static const char* _shtlGetTemplateInit(const ShellKind shell) {
    switch (shell) {
        case ShellKind_Bash:       return g_startScriptBash;
        case ShellKind_Zsh:        return g_startScriptZsh;
        case ShellKind_Sh:         return g_startScriptSh;
        case ShellKind_Fish:       return g_startScriptFish;
        case ShellKind_Pwsh:       return g_startScriptPwsh;
        case ShellKind_Cmd:        return g_startScriptCmd;
        default:                   return NULL;
    }
}

#if SHTL_PROGRAM_IS_RUNTIME
/* Replace every occurrence of SHTL_PROGRAM ("|%program%|") in `buf`
 * with _shtlPath.program.  Updates *bufLen to the new length.
 * Returns 0 on success, 1 on failure (buffer too small, program unset).
 * Done in-place with memmove - zero arena allocation. */
int _shtlInsertProgram(char* buf, uint32_t* bufLen, uint32_t bufMax) {
    const char* placeholder = SHTL_PROGRAM;
    const uint32_t placeholderL = (uint32_t)sizeof(SHTL_PROGRAM) - 1;
    const char* path = _shtlPath.program;
    const uint32_t pathL = _shtlPath.programL;

    if (!path || pathL == 0) {
        _shtlError("program path not set");
        return 1;
    }

    uint32_t i = 0;
    while (i + placeholderL <= *bufLen) {
        if (memcmp(buf + i, placeholder, placeholderL) != 0) {
            i++;
            continue;
        }

        if (pathL > placeholderL) {
            /* Expansion: shift tail forward, then insert path. */
            uint32_t tmpL = pathL - placeholderL;
            if (*bufLen + tmpL + 1 > bufMax) {
                _shtlError("insert program: result too large (%u > %u)",
                            *bufLen + tmpL, bufMax - 1);
                return 1;
            }
            uint32_t tailLen = *bufLen - i - placeholderL;
            memmove(buf + i + placeholderL + tmpL, buf + i + placeholderL, tailLen);
            memcpy(buf + i, path, pathL);
            *bufLen += tmpL;
        } else if (pathL < placeholderL) {
            /* Contraction: insert path, shift tail left. */
            uint32_t diff = placeholderL - pathL;
            uint32_t tailLen = *bufLen - i - placeholderL;
            memcpy(buf + i, path, pathL);
            memmove(buf + i + pathL, buf + i + placeholderL, tailLen);
            *bufLen -= diff;
        } else {
            /* Same length: overwrite in place. */
            memcpy(buf + i, path, pathL);
        }

        i += pathL;
    }

    return 0;
}
#endif

/* ================================================================== *
 *  RC File Management                                                *
 *                                                                    *
 *  The setup block written into an RC file looks like this (bash):   *
 *                                                                    *
 *      eval "$(shtl shtl:bash)" #S<ST>T                              *
 *                                                                    *
 *  Every line ends with SHTL_LINE_END_MARKER so that u:shtl:<shell>  *
 *  can strip them safely without range-based deletion (which could   *
 *  corrupt nearby config from other tools).                          *
 * ================================================================== */

/* Does the file already contain a shelltalk line-end marker? */
static bool _shtlHasSetup(const char* data) {
    if (!data) return false;
    return strstr(data, SHTL_MARKER) != NULL;
}

/*
 * Append the 3-line setup block to an RC file.
 * Returns 0 on success, -1 on failure.
 */
static int32_t _shtlAppendSetup(const char* path, const ShellKind shell, const char* data, size_t dataLen) {
    const char* setup = _shtlGetSetup(shell);
    const char* cmt  = _shtlComment(shell);
    if (!setup) return -1;

    // Ensure the file ends with a newline before appending the block.
    if (dataLen > 0 && data[dataLen - 1] != '\n') {
        if (!_shtlAppendFile(path, (uint32_t)strlen(path), "\n", 1))
            return -1;
    }

    // Split setup by '\n', append comment + marker to each line, write all.
    int32_t res = -1;
    uint32_t da = 0;
    char* block = (char*)_shtlArenaAlloc(1024);
    if (!block) return -1;

    da += 1024;
    size_t blockL = 0;
    const char* start = setup;

    for (const char* p = setup; ; p++) {
        if (*p != '\n' && *p != '\0') continue;

        size_t lineL = (size_t)(p - start);
        if (lineL == 0) goto emptyline;

        int remaining = (int)(1024 - blockL);
        int32_t idx = snprintf(
            block + blockL, (size_t)remaining,
            "%.*s %s" SHTL_MARKER "\n",
            (int)lineL, start, cmt
        );

        if (idx < 0) goto end;
        if ((size_t)idx >= (size_t)remaining) goto end;
        blockL += (size_t)idx;

        emptyline:
        if (*p == '\0') break;
        start = p + 1;
    }

    #if SHTL_PROGRAM_IS_RUNTIME
    if (_shtlInsertProgram(block, (uint32_t*)&blockL, 1024)) {
        _shtlError("failed to insert program path for setup");
        goto end;
    }
    #endif

    if (_shtlAppendFile(path, (uint32_t)strlen(path), block, blockL)) {
        res = 0;
    }

    end:
    _shtlArenaDealloc(da);
    return res;
}

/*
 * Remove every line whose tail matches SHTL_LINE_END_MARKER.
 * Returns the number of lines removed, or -1 if the file can't be read.
 *
 * Uses malloc/free instead of the arena: file sizes are not bounded
 * and could easily exhaust the small bump allocator.
 */
static int32_t _shtlStripMarkedLines(const char* path, const uint32_t pathLen) {
    char* data = NULL;
    size_t len = _shtlReadFile(path, pathLen, &data);
    if (!data) return -1;

    char* out = malloc(len + 1);
    if (!out) { free(data); return -1; }

    const size_t mlen = sizeof(SHTL_MARKER) - 1;
    size_t idx = 0, removed = 0;
    const char* lineStart = data;

    for (const char* p = data; ; p++) {
        /* Not at end of line - keep scanning. */
        if (*p != '\n' && *p != '\0') continue;

        const size_t llen = (size_t)(p - lineStart);
        bool marked = false;
        if (llen >= mlen) {
            marked = memcmp(p - mlen, SHTL_MARKER, mlen) == 0;
        }

        if (marked) {
            removed++;
        } else {
            memcpy(out + idx, lineStart, llen);
            idx += llen;
            if (*p == '\n') out[idx++] = '\n';
        }

        lineStart = p + 1;

        /* End of file - stop. */
        if (*p == '\0') break;
    }

    out[idx] = '\0';
    int32_t rc = _shtlWriteFile(path, pathLen, out, idx);

    free(data);
    free(out);
    return rc < 0 ? -1 : (int32_t)removed;
}

/* ================================================================== *
 *  Public API                                                        *
 * ================================================================== */

ShString shtlGetProgramAbsPath(void) {
    /* Returns the running program's absolute path as a ShString.
     * The string lives in the bump arena and is valid until _shtlDestroy(). */
    char* buf = (char*)_shtlArenaAlloc(4096);
    if (!buf) {
        _shtlError("failed to allocate buffer for program path");
        return SHS(NULL, 0);
    }

#if SHTL_WIN
    DWORD n = GetModuleFileNameA(NULL, buf, 4096);
    if (n == 0 || n >= 4096) {
        _shtlError("failed to get module file name");
        _shtlArenaDealloc(4096);
        return SHS(NULL, 0);
    }
    _shtlArenaDealloc(4096 - n);
    return SHS(buf, (uint32_t)n);
#else
    extern ssize_t readlink(const char* pathname, char* buf, size_t bufsiz);

    ssize_t n = readlink("/proc/self/exe", buf, 4096 - 1);
    if (n < 0) {
        _shtlError("failed to readlink /proc/self/exe");
        _shtlArenaDealloc(4096);
        return SHS(NULL, 0);
    }
    buf[n] = '\0';
    _shtlArenaDealloc(4096 - (uint32_t)n - 1);
    return SHS(buf, (uint32_t)n);
#endif
}

void shtlSetProgramPath(ShString path) {
    _shtlPath.program = path.str;
    _shtlPath.programL = path.len;
}

ShellKind shtlShellFrom(ShString name) {
    if (name.len == 0) return ShellKind_Unknown;

    if (strncmp(name.str, "sh", name.len) == 0)      return ShellKind_Sh;
    if (strncmp(name.str, "posix", name.len) == 0)   return ShellKind_Sh;
    if (strncmp(name.str, "bash", name.len) == 0)    return ShellKind_Bash;
    if (strncmp(name.str, "zsh", name.len) == 0)     return ShellKind_Zsh;
    if (strncmp(name.str, "fish", name.len) == 0)    return ShellKind_Fish;
    if (strncmp(name.str, "pwsh", name.len) == 0)    return ShellKind_Pwsh;
    if (strncmp(name.str, "powershell", name.len) == 0) return ShellKind_Pwsh;
    if (strncmp(name.str, "cmd", name.len) == 0)     return ShellKind_Cmd;

    return ShellKind_Unknown;
}

int shtlArgs(uint32_t argCount, char** argValue, int* ret) {
    if (_shtStart()) {
        *ret = 1;
        _shtlError("failed to initialize shelltalk protocol");
        return 1;
    }
    *ret = 0;
    if (argCount <= 1) return false;

    const char* key = argValue[1],* val = key,* flag = NULL;
    uint32_t keyL = strlen(key), valL = keyL, flagL = 0;

    flag = SHTL_FLAG_START;
    flagL = strlen(flag);
    if (strncmp(key, flag, flagL) == 0) goto found;

    flag = SHTL_FLAG_PLUG;
    flagL = strlen(flag);
    if (strncmp(key, flag, flagL) == 0) goto found;

    flag = SHTL_FLAG_UNPLUG;
    flagL = strlen(flag);
    if (strncmp(key, flag, flagL) != 0) return 0;

    found:
    if (keyL == flagL) { // value at next arg
        if (argCount <= 2) {
            *ret = 2;
            _shtlError("missing argument after %s", flag);
            _shtEnd();
            return 1;
        }
        val = argValue[2];
        valL = strlen(val);
    } else if (keyL > flagL) { // value at same arg
        val += flagL;
        valL -= flagL;
        keyL = flagL;
    }

    ShellKind shell = shtlShellFrom(SHS(val, valL));

    if (_shtlInit()) {
        *ret = 1;
        _shtlError("failed to initialize and resolve global variables");
        _shtEnd();
        return 1;
    }

    if (_shtlPath.programL == 0) {
        ShString selfPath = shtlGetProgramAbsPath();

        // empty mean error
        if (selfPath.len == 0) {
            _shtlError("failed to get program abs path");
            *ret = 1;
            goto finish;
        }

        shtlSetProgramPath(selfPath);
    }

    if (strcmp(flag, SHTL_FLAG_START) == 0) {
        char* buf = malloc(_SHTL_INIT_MEMORY);
        if (!buf) {
            _shtlError("failed to allocate memory for init template!");
            *ret = 1;
            goto finish;
        }

        uint32_t n = shtlInitScript(shell, buf, _SHTL_INIT_MEMORY - 1);
        if (n == 0) {
            free(buf);
            _shtlError("failed to get start script for shell (%s)", ShellKind_names[shell]);
            *ret = 1;
            goto finish;
        }

        #if SHTL_PROGRAM_IS_RUNTIME
        if (_shtlInsertProgram(buf, &n, _SHTL_INIT_MEMORY)) {
            _shtlError("failed to insert program path for shell (%s)", ShellKind_names[shell]);
            *ret = 1;
            goto finish;
        }
        #endif

        buf[n] = '\0';
        _shtlLog(buf);
        free(buf);
    } else if (strcmp(flag, SHTL_FLAG_PLUG) == 0) {
        ShtlErr e;
        switch (e = shtlPlug(shell)) {
            case ShtlErr_Success:
            case ShtlErr_AlreadyOk:
            case ShtlErr_NoOp:
                goto finish;

            case ShtlErr_Failed:
            case ShtlErr_FailedToSetup:
            case ShtlErr_UnsupportedShell:
            case ShtlErr_UnsupportedShellForOs:
                _shtlError("failed to plug shelltalk (%s)", ShtlErr_names[e]);
                break;

            default: ;
        }

        *ret = 1;
    } else if (strcmp(flag, SHTL_FLAG_UNPLUG) == 0) {
        ShtlErr e;
        switch (e = shtlUnplug(shell)) {
            case ShtlErr_Success:
            case ShtlErr_AlreadyOk:
            case ShtlErr_NoOp:
                goto finish;

            case ShtlErr_Failed:
            case ShtlErr_FailedToSetup:
            case ShtlErr_UnsupportedShell:
            case ShtlErr_UnsupportedShellForOs:
                _shtlError("failed to unplug shelltalk (%s)", ShtlErr_names[e]);
                break;

            default: ;
        }

        *ret = 1;
    }

    finish:
    _shtlDestroy();
    _shtEnd();
    return 1;
}

int shtlExit(int code) {
    code = _shtExit(code);
    if (_shtFlush()) {
        _shtlError("failed to flush to stderr");
        return 1;
    }
    _shtlDestroy();
    _shtEnd();
    return code;
}

void shtlExitNow(void) {
    int code = _shtExit(0);
    if (_shtFlush()) {
        _shtlError("failed to flush to stderr");
        exit(1);
    }
    _shtlDestroy();
    _shtEnd();
    exit(code);
}

uint32_t shtlInitScript(ShellKind shell, char *outBuf, uint32_t bufSize) {
    const char *src = _shtlGetTemplateInit(shell);
    if (!src || bufSize == 0) return 0;

    uint32_t len = (uint32_t)strlen(src);
    if (len >= bufSize) // no room for '\0'
        len = bufSize - 1;

    memcpy(outBuf, src, len);
    outBuf[len] = '\0';
    return len;
}

ShtlErr shtlPlug(ShellKind shell) {
    ShtlErr ret = ShtlErr_Success;

    size_t dataLen = 0;
    char* data = NULL;
    char* rc = (char*)_shtlArenaAlloc(512);
    const int32_t rcLen = _shtlGetRcPath(shell, rc, 512);

    if (rcLen <= 0) {
        _shtlError("unsupported shell '%s' for plug", ShellKind_names[shell]);
        ret = ShtlErr_UnsupportedShell;
        goto end;
    }

    if (!_shtlFileExists(rc)) {
        _shtlInfo("RC file does not exist, creating: %s", rc);
        if (_shtlAppendSetup(rc, shell, "", 0) < 0) {
            _shtlError("failed to write %s", rc);
            ret = ShtlErr_FailedToSetup;
            goto end;
        }
        _shtlInfo("set up in %s", rc);
        goto end;
    }

    dataLen = _shtlReadFile(rc, rcLen, &data);
    if (dataLen == 0) {
        _shtlError("failed to read RC file: %s", rc);
        goto end;
    }

    if (_shtlHasSetup(data)) {
        _shtlInfo("already set up in %s", rc);
        ret = ShtlErr_AlreadyOk;
        goto end;
    }

    if (_shtlAppendSetup(rc, shell, data, dataLen) < 0) {
        _shtlError("failed to write %s", rc);
        ret = ShtlErr_FailedToSetup;
        goto end;
    }

    _shtlInfo("set up in %s", rc);

    end:
    if (data) free(data);
    _shtlArenaDealloc(512);
    return ret;
}

ShtlErr shtlUnplug(ShellKind shell) {
    char* rc = (char*)_shtlArenaPointer();
    const int32_t rcLen = _shtlGetRcPath(shell, rc, _shtlArenaSpace());

    if (rcLen == 0) {
        _shtlError("unsupported shell '%s'", ShellKind_names[shell]);
        return ShtlErr_UnsupportedShell;
    }

    _shtlArenaAlloc(rcLen + 1);
    const int32_t n = _shtlStripMarkedLines(rc, rcLen);

    if (n < 0) {
        _shtlInfo("%s not found (already clean)", rc);
        return ShtlErr_AlreadyOk;
    }
    if (n == 0) {
        _shtlInfo("no marked lines in %s", rc);
        return ShtlErr_NoOp;
    }
    _shtlInfo("removed %d lines from %s", n, rc);
    return ShtlErr_Success;
}

/* %%%%%%%%%%%%%%%%%%%%%%%%%% shells.c %%%%%%%%%%%%%%%%%%%%%%%%%%%% */
#define SHTL_CODE SHTC_RETURN

/* ============================================================ *
 * Shells InitConfigurations                                    *
 * ============================================================ */

// Shorthands
#if SHTL_ADD_MARKERS
#  define LineEnd " " Comment SHTL_MARKER "\n"
#  define CmdInlineEnd " " SHTL_COMMENT_CMD_INLINE SHTL_MARKER "\n"
#  define InitConfig(S) S
#else
#  define LineEnd "\n"
#  define CmdInlineEnd "\n"
#  define InitConfig(S) S
#endif

#define _ToString(x) #x
#define ToString(x) _ToString(x)

/* ============================== Bash ============================== */
#define Comment SHTL_COMMENT_BASH
const char* g_startScriptBash = InitConfig(
"if [ -z \"${_" SHTL_UNIQUE "_guard:-}\" ]; then" LineEnd
"  _" SHTL_UNIQUE "_guard=1" LineEnd
"  " SHTL_NAME "() {" LineEnd
"    if [ \"$1\" = \"" SHTL_FLAG_END "\" ]; then" LineEnd
"      unset -f " SHTL_NAME "" LineEnd
"      unset _" SHTL_UNIQUE "_guard" LineEnd
"      printf '%s\\n' " SHTL_END_MSG "" LineEnd
"      return 0" LineEnd
"    fi" LineEnd
"    local _st_stderr" LineEnd
"    _st_stderr=$(command \"" SHTL_PROGRAM "\" \"$@\" 2>&1 1>/dev/tty)" LineEnd
"    local _st_code=$?" LineEnd
"    if [ \"$_st_code\" -ne " ToString(SHTL_CODE) " ]; then" LineEnd
"      if [ -n \"$_st_stderr\" ]; then" LineEnd
"        printf '%s\\n' \"$_st_stderr\" >&2" LineEnd
"      fi" LineEnd
"      return \"$_st_code\"" LineEnd
"    fi" LineEnd
"    [ -z \"$_st_stderr\" ] && return 0" LineEnd
"    local _st_line _st_op _st_payload _st_t _st_r _st_c _st_m" LineEnd
"    while IFS= read -r _st_line || [ -n \"$_st_line\" ]; do" LineEnd
"      [ -n \"$_st_line\" ] || continue" LineEnd
"      [ \"${#_st_line}\" -ge 3 ] || continue" LineEnd
"      [ \"${_st_line:2:1}\" = \"|\" ] || continue" LineEnd
"      _st_op=\"${_st_line:0:2}\"" LineEnd
"      _st_payload=\"${_st_line:3}\"" LineEnd
"      case \"$_st_op\" in" LineEnd
"        00)" LineEnd
"          continue ;;" LineEnd
"        01)" LineEnd
"          unset -f " SHTL_NAME "" LineEnd
"          unset _" SHTL_UNIQUE "_guard" LineEnd
"          printf '%s\\n' " SHTL_END_MSG "" LineEnd
"          return 0 ;;" LineEnd
"        02)" LineEnd
"          unset _" SHTL_UNIQUE "_guard" LineEnd
"          eval \"$(command " SHTL_NAME " " SHTL_FLAG_START "bash)\"" LineEnd
"          return 0 ;;" LineEnd
"        *) ;;" LineEnd
"      esac" LineEnd
"      [ -z \"$_st_payload\" ] && continue" LineEnd
"      case \"$_st_op\" in" LineEnd
"        10)" LineEnd
"          case \"$_st_payload\" in" LineEnd
"            *=*) export \"$_st_payload\" ;;" LineEnd
"          esac ;;" LineEnd
"        11)" LineEnd
"          unset \"$_st_payload\" ;;" LineEnd
"        12)" LineEnd
"          export PATH=\"$PATH:$_st_payload\" ;;" LineEnd
"        13)" LineEnd
"          export PATH=\"$_st_payload:$PATH\" ;;" LineEnd
"        14)" LineEnd
"          _st_var=\"${_st_payload%%:*}\"" LineEnd
"          _st_file=\"${_st_payload#*:}\"" LineEnd
"          [ -n \"$_st_var\" ] && [ -n \"$_st_file\" ] && printf '%s\\n' \"${!_st_var}\" > \"$_st_file\" ;;" LineEnd
"        15)" LineEnd
"          [ -f \"$_st_payload\" ] && {" LineEnd
"            set -a" LineEnd
"            . \"$_st_payload\"" LineEnd
"            set +a" LineEnd
"          } ;;" LineEnd
"        20)" LineEnd
"          eval \"$_st_payload\" ;;" LineEnd
"        21)" LineEnd
"          cd \"$_st_payload\" ;;" LineEnd
"        22)" LineEnd
"          mkdir -p \"$_st_payload\" ;;" LineEnd
"        23)" LineEnd
"          rmdir \"$_st_payload\" ;;" LineEnd
"        24)" LineEnd
"          : > \"$_st_payload\" ;;" LineEnd
"        25)" LineEnd
"          rm -f \"$_st_payload\" ;;" LineEnd
"        26)" LineEnd
"          eval \"cp -- $_st_payload\" ;;" LineEnd
"        27)" LineEnd
"          eval \"mv -- $_st_payload\" ;;" LineEnd
"        30)" LineEnd
"          printf '%s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        31)" LineEnd
"          _st_t=\"${_st_payload%%:*}\"" LineEnd
"          _st_r=\"${_st_payload#*:}\"" LineEnd
"          _st_c=\"${_st_r##*:}\"" LineEnd
"          _st_m=\"${_st_r%:*}\"" LineEnd
"          printf '%s: %s (code %s)\\n' \"$_st_t\" \"$_st_m\" \"$_st_c\" >&2 ;;" LineEnd
"        32)" LineEnd
"          printf 'warning: %s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        33)" LineEnd
"          printf 'info: %s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        34)" LineEnd
"          printf 'success: %s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        *) ;;" LineEnd
"      esac" LineEnd
"    done <<< \"$_st_stderr\"" LineEnd
"  }" LineEnd
"fi" LineEnd
);

/* ============================== Sh ============================== */
#undef Comment
#define Comment SHTL_COMMENT_SH
const char* g_startScriptSh = InitConfig(
"if [ -z \"${_" SHTL_UNIQUE "_guard:-}\" ]; then" LineEnd
"  _" SHTL_UNIQUE "_guard=1" LineEnd
"  " SHTL_NAME "() {" LineEnd
"    if [ \"$1\" = \"" SHTL_FLAG_END "\" ]; then" LineEnd
"      unset -f " SHTL_NAME "" LineEnd
"      unset _" SHTL_UNIQUE "_guard" LineEnd
"      printf '%s\\n' " SHTL_END_MSG "" LineEnd
"      return 0" LineEnd
"    fi" LineEnd
"    local _st_stderr" LineEnd
"    _st_stderr=$(command \"" SHTL_PROGRAM "\" \"$@\" 2>&1 1>/dev/tty)" LineEnd
"    local _st_code=$?" LineEnd
"    if [ \"$_st_code\" -ne " ToString(SHTL_CODE) " ]; then" LineEnd
"      if [ -n \"$_st_stderr\" ]; then" LineEnd
"        printf '%s\\n' \"$_st_stderr\" >&2" LineEnd
"      fi" LineEnd
"      return \"$_st_code\"" LineEnd
"    fi" LineEnd
"    [ -z \"$_st_stderr\" ] && return 0" LineEnd
"    local _st_line _st_op _st_payload _st_t _st_r _st_c _st_m" LineEnd
"    while IFS= read -r _st_line || [ -n \"$_st_line\" ]; do" LineEnd
"      [ -n \"$_st_line\" ] || continue" LineEnd
"      [ \"${#_st_line}\" -ge 3 ] || continue" LineEnd
"      [ \"${_st_line:2:1}\" = \"|\" ] || continue" LineEnd
"      _st_op=\"${_st_line:0:2}\"" LineEnd
"      _st_payload=\"${_st_line:3}\"" LineEnd
"      case \"$_st_op\" in" LineEnd
"        00)" LineEnd
"          continue ;;" LineEnd
"        01)" LineEnd
"          unset -f " SHTL_NAME "" LineEnd
"          unset _" SHTL_UNIQUE "_guard" LineEnd
"          printf '%s\\n' " SHTL_END_MSG "" LineEnd
"          return 0 ;;" LineEnd
"        02)" LineEnd
"          unset _" SHTL_UNIQUE "_guard" LineEnd
"          eval \"$(command " SHTL_NAME " " SHTL_FLAG_START "sh)\"" LineEnd
"          return 0 ;;" LineEnd
"        *) ;;" LineEnd
"      esac" LineEnd
"      [ -z \"$_st_payload\" ] && continue" LineEnd
"      case \"$_st_op\" in" LineEnd
"        10)" LineEnd
"          case \"$_st_payload\" in" LineEnd
"            *=*) export \"$_st_payload\" ;;" LineEnd
"          esac ;;" LineEnd
"        11)" LineEnd
"          unset \"$_st_payload\" ;;" LineEnd
"        12)" LineEnd
"          export PATH=\"$PATH:$_st_payload\" ;;" LineEnd
"        13)" LineEnd
"          export PATH=\"$_st_payload:$PATH\" ;;" LineEnd
"        14)" LineEnd
"          _st_var=\"${_st_payload%%:*}\"" LineEnd
"          _st_file=\"${_st_payload#*:}\"" LineEnd
"          [ -n \"$_st_var\" ] && [ -n \"$_st_file\" ] && printf '%s\\n' \"${!_st_var}\" > \"$_st_file\" ;;" LineEnd
"        15)" LineEnd
"          [ -f \"$_st_payload\" ] && {" LineEnd
"            set -a" LineEnd
"            . \"$_st_payload\"" LineEnd
"            set +a" LineEnd
"          } ;;" LineEnd
"        20)" LineEnd
"          eval \"$_st_payload\" ;;" LineEnd
"        21)" LineEnd
"          cd \"$_st_payload\" ;;" LineEnd
"        22)" LineEnd
"          mkdir -p \"$_st_payload\" ;;" LineEnd
"        23)" LineEnd
"          rmdir \"$_st_payload\" ;;" LineEnd
"        24)" LineEnd
"          : > \"$_st_payload\" ;;" LineEnd
"        25)" LineEnd
"          rm -f \"$_st_payload\" ;;" LineEnd
"        26)" LineEnd
"          eval \"cp -- $_st_payload\" ;;" LineEnd
"        27)" LineEnd
"          eval \"mv -- $_st_payload\" ;;" LineEnd
"        30)" LineEnd
"          printf '%s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        31)" LineEnd
"          _st_t=\"${_st_payload%%:*}\"" LineEnd
"          _st_r=\"${_st_payload#*:}\"" LineEnd
"          _st_c=\"${_st_r##*:}\"" LineEnd
"          _st_m=\"${_st_r%:*}\"" LineEnd
"          printf '%s: %s (code %s)\\n' \"$_st_t\" \"$_st_m\" \"$_st_c\" >&2 ;;" LineEnd
"        32)" LineEnd
"          printf 'warning: %s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        33)" LineEnd
"          printf 'info: %s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        34)" LineEnd
"          printf 'success: %s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        *) ;;" LineEnd
"      esac" LineEnd
"    done <<< \"$_st_stderr\"" LineEnd
"  }" LineEnd
"fi" LineEnd
);

/* ============================== Zsh ============================== */
#undef Comment
#define Comment SHTL_COMMENT_ZSH
const char* g_startScriptZsh = InitConfig(
"if [ -z \"${_" SHTL_UNIQUE "_guard:-}\" ]; then" LineEnd
"  _" SHTL_UNIQUE "_guard=1" LineEnd
"  " SHTL_NAME "() {" LineEnd
"    if [ \"$1\" = \"" SHTL_FLAG_END "\" ]; then" LineEnd
"      unset -f " SHTL_NAME "" LineEnd
"      unset _" SHTL_UNIQUE "_guard" LineEnd
"      printf '%s\\n' " SHTL_END_MSG "" LineEnd
"      return 0" LineEnd
"    fi" LineEnd
"    local _st_stderr" LineEnd
"    _st_stderr=$(command \"" SHTL_PROGRAM "\" \"$@\" 2>&1 1>/dev/tty)" LineEnd
"    local _st_code=$?" LineEnd
"    if [ \"$_st_code\" -ne " ToString(SHTL_CODE) " ]; then" LineEnd
"      if [ -n \"$_st_stderr\" ]; then" LineEnd
"        printf '%s\\n' \"$_st_stderr\" >&2" LineEnd
"      fi" LineEnd
"      return \"$_st_code\"" LineEnd
"    fi" LineEnd
"    [ -z \"$_st_stderr\" ] && return 0" LineEnd
"    local _st_line _st_op _st_payload _st_t _st_r _st_c _st_m" LineEnd
"    while IFS= read -r _st_line || [ -n \"$_st_line\" ]; do" LineEnd
"      [ -n \"$_st_line\" ] || continue" LineEnd
"      [ \"${#_st_line}\" -ge 3 ] || continue" LineEnd
"      [ \"${_st_line:2:1}\" = \"|\" ] || continue" LineEnd
"      _st_op=\"${_st_line:0:2}\"" LineEnd
"      _st_payload=\"${_st_line:3}\"" LineEnd
"      case \"$_st_op\" in" LineEnd
"        00)" LineEnd
"          continue ;;" LineEnd
"        01)" LineEnd
"          unset -f " SHTL_NAME "" LineEnd
"          unset _" SHTL_UNIQUE "_guard" LineEnd
"          printf '%s\\n' " SHTL_END_MSG "" LineEnd
"          return 0 ;;" LineEnd
"        02)" LineEnd
"          unset _" SHTL_UNIQUE "_guard" LineEnd
"          eval \"$(command " SHTL_NAME " " SHTL_FLAG_START "zsh)\"" LineEnd
"          return 0 ;;" LineEnd
"        *) ;;" LineEnd
"      esac" LineEnd
"      [ -z \"$_st_payload\" ] && continue" LineEnd
"      case \"$_st_op\" in" LineEnd
"        10)" LineEnd
"          case \"$_st_payload\" in" LineEnd
"            *=*) export \"$_st_payload\" ;;" LineEnd
"          esac ;;" LineEnd
"        11)" LineEnd
"          unset \"$_st_payload\" ;;" LineEnd
"        12)" LineEnd
"          export PATH=\"$PATH:$_st_payload\" ;;" LineEnd
"        13)" LineEnd
"          export PATH=\"$_st_payload:$PATH\" ;;" LineEnd
"        14)" LineEnd
"          _st_var=\"${_st_payload%%:*}\"" LineEnd
"          _st_file=\"${_st_payload#*:}\"" LineEnd
"          [ -n \"$_st_var\" ] && [ -n \"$_st_file\" ] && printf '%s\\n' \"${!_st_var}\" > \"$_st_file\" ;;" LineEnd
"        15)" LineEnd
"          [ -f \"$_st_payload\" ] && {" LineEnd
"            set -a" LineEnd
"            . \"$_st_payload\"" LineEnd
"            set +a" LineEnd
"          } ;;" LineEnd
"        20)" LineEnd
"          eval \"$_st_payload\" ;;" LineEnd
"        21)" LineEnd
"          cd \"$_st_payload\" ;;" LineEnd
"        22)" LineEnd
"          mkdir -p \"$_st_payload\" ;;" LineEnd
"        23)" LineEnd
"          rmdir \"$_st_payload\" ;;" LineEnd
"        24)" LineEnd
"          : > \"$_st_payload\" ;;" LineEnd
"        25)" LineEnd
"          rm -f \"$_st_payload\" ;;" LineEnd
"        26)" LineEnd
"          eval \"cp -- $_st_payload\" ;;" LineEnd
"        27)" LineEnd
"          eval \"mv -- $_st_payload\" ;;" LineEnd
"        30)" LineEnd
"          printf '%s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        31)" LineEnd
"          _st_t=\"${_st_payload%%:*}\"" LineEnd
"          _st_r=\"${_st_payload#*:}\"" LineEnd
"          _st_c=\"${_st_r##*:}\"" LineEnd
"          _st_m=\"${_st_r%:*}\"" LineEnd
"          printf '%s: %s (code %s)\\n' \"$_st_t\" \"$_st_m\" \"$_st_c\" >&2 ;;" LineEnd
"        32)" LineEnd
"          printf 'warning: %s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        33)" LineEnd
"          printf 'info: %s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        34)" LineEnd
"          printf 'success: %s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        *) ;;" LineEnd
"      esac" LineEnd
"    done <<< \"$_st_stderr\"" LineEnd
"  }" LineEnd
"fi" LineEnd
);

/* ============================== Fish ============================== */
#undef Comment
#define Comment SHTL_COMMENT_FISH
const char* g_startScriptFish = InitConfig(
"if not set -q _" SHTL_UNIQUE "_guard" LineEnd
"  set -g _" SHTL_UNIQUE "_guard 1" LineEnd
"  function _" SHTL_NAME "" LineEnd
"    if test \"$argv[1]\" = \"" SHTL_FLAG_END "\"" LineEnd
"      functions -e _" SHTL_NAME "" LineEnd
"      set -e _" SHTL_UNIQUE "_guard" LineEnd
"      echo " SHTL_END_MSG "" LineEnd
"      return 0" LineEnd
"    end" LineEnd
"    set -l _st_stderr (command \"" SHTL_PROGRAM "\" $argv 2>&1 >/dev/tty)" LineEnd
"    set -l _st_code $status" LineEnd
"    if test \"$_st_code\" -ne " ToString(SHTL_CODE) "" LineEnd
"      if test -n \"$_st_stderr\"" LineEnd
"        printf '%s\\n' \"$_st_stderr\" >&2" LineEnd
"      end" LineEnd
"      return $_st_code" LineEnd
"    end" LineEnd
"    if test -z \"$_st_stderr\"" LineEnd
"      return 0" LineEnd
"    end" LineEnd
"    for _st_line in $_st_stderr" LineEnd
"      if test -z \"$_st_line\"" LineEnd
"        continue" LineEnd
"      end" LineEnd
"      if test (string length \"$_st_line\") -lt 3" LineEnd
"        continue" LineEnd
"      end" LineEnd
"      if test \"$_st_line[3]\" != \"|\"" LineEnd
"        continue" LineEnd
"      end" LineEnd
"      set -l _st_op \"$_st_line[1,2]\"" LineEnd
"      set -l _st_payload \"$_st_line[4..-1]\"" LineEnd
"      switch \"$_st_op\"" LineEnd
"        case 00" LineEnd
"          continue" LineEnd
"        case 01" LineEnd
"          functions -e _" SHTL_NAME "" LineEnd
"          set -e _" SHTL_UNIQUE "_guard" LineEnd
"          echo " SHTL_END_MSG "" LineEnd
"          return 0" LineEnd
"        case 02" LineEnd
"          set -e _" SHTL_UNIQUE "_guard" LineEnd
"          eval (command _" SHTL_NAME " " SHTL_FLAG_START "fish)" LineEnd
"          return 0" LineEnd
"      end" LineEnd
"      if test -z \"$_st_payload\"" LineEnd
"        continue" LineEnd
"      end" LineEnd
"      switch \"$_st_op\"" LineEnd
"        case 10" LineEnd
"          set -l _kv (string split -m 1 = \"$_st_payload\")" LineEnd
"          if test (count $_kv) -ge 2" LineEnd
"            set -gx \"$_kv[1]\" \"$_kv[2]\"" LineEnd
"          end" LineEnd
"        case 11" LineEnd
"          set -e \"$_st_payload\"" LineEnd
"        case 12" LineEnd
"          set -gx PATH \"$PATH:$_st_payload\"" LineEnd
"        case 13" LineEnd
"          set -gx PATH \"$_st_payload:$PATH\"" LineEnd
"        case 14" LineEnd
"          set -l _kv (string split -m 1 : \"$_st_payload\")" LineEnd
"          set -l _st_var \"$_kv[1]\"" LineEnd
"          set -l _st_file \"$_kv[2]\"" LineEnd
"          if test -n \"$_st_var\" -a -n \"$_st_file\"" LineEnd
"            eval \"printf '%s\\n' \\$$_st_var > \\\"$_st_file\\\"\"" LineEnd
"          end" LineEnd
"        case 15" LineEnd
"          . \"$_st_payload\"" LineEnd
"        case 20" LineEnd
"          eval \"$_st_payload\"" LineEnd
"        case 21" LineEnd
"          cd \"$_st_payload\"" LineEnd
"        case 22" LineEnd
"          mkdir -p \"$_st_payload\"" LineEnd
"        case 23" LineEnd
"          rmdir \"$_st_payload\"" LineEnd
"        case 24" LineEnd
"          : > \"$_st_payload\"" LineEnd
"        case 25" LineEnd
"          rm -f \"$_st_payload\"" LineEnd
"        case 26" LineEnd
"          eval \"cp -- $_st_payload\"" LineEnd
"        case 27" LineEnd
"          eval \"mv -- $_st_payload\"" LineEnd
"        case 30" LineEnd
"          printf '%s\\n' \"$_st_payload\" >&2" LineEnd
"        case 31" LineEnd
"          set -l _kv (string split -m 2 : \"$_st_payload\")" LineEnd
"          set -l _st_t \"$_kv[1]\"" LineEnd
"          set -l _st_m \"$_kv[2]\"" LineEnd
"          set -l _st_c \"$_kv[3]\"" LineEnd
"          printf '%s: %s (code %s)\\n' \"$_st_t\" \"$_st_m\" \"$_st_c\" >&2" LineEnd
"        case 32" LineEnd
"          printf 'warning: %s\\n' \"$_st_payload\" >&2" LineEnd
"        case 33" LineEnd
"          printf 'info: %s\\n' \"$_st_payload\" >&2" LineEnd
"        case 34" LineEnd
"          printf 'success: %s\\n' \"$_st_payload\" >&2" LineEnd
"      end" LineEnd
"    end" LineEnd
"  end" LineEnd
"end" LineEnd
);

/* ============================== Pwsh ============================== */
#undef Comment
#define Comment SHTL_COMMENT_PWSH
const char* g_startScriptPwsh = InitConfig(
"if (-not (Test-Path Variable:_" SHTL_UNIQUE "_guard)) {" LineEnd
"  $_" SHTL_UNIQUE "_guard = $true" LineEnd
"  function _" SHTL_NAME " {" LineEnd
"    if ($args.Count -gt 0 -and $args[0] -eq \"" SHTL_FLAG_END "\") {" LineEnd
"      Remove-Item Function:\\_" SHTL_NAME " -ErrorAction SilentlyContinue" LineEnd
"      Remove-Item Variable:\\_" SHTL_UNIQUE "_guard -ErrorAction SilentlyContinue" LineEnd
"      Write-Host " SHTL_END_MSG "" LineEnd
"      $global:LASTEXITCODE = 0" LineEnd
"      return" LineEnd
"    }" LineEnd
"    $psi = New-Object System.Diagnostics.ProcessStartInfo" LineEnd
"    $psi.FileName = \"" SHTL_PROGRAM "\"" LineEnd
"    $psi.UseShellExecute = $false" LineEnd
"    $psi.RedirectStandardOutput = $true" LineEnd
"    $psi.RedirectStandardError = $true" LineEnd
"    $psi.CreateNoWindow = $true" LineEnd
"    $psi.StandardOutputEncoding = [System.Text.Encoding]::UTF8" LineEnd
"    $psi.StandardErrorEncoding = [System.Text.Encoding]::UTF8" LineEnd
"    if ($psi.PSObject.Properties.Name -contains 'ArgumentList') {" LineEnd
"      foreach ($arg in $args) {" LineEnd
"        $psi.ArgumentList.Add($arg)" LineEnd
"      }" LineEnd
"    } else {" LineEnd
"      $escapedArgs = $args | ForEach-Object {" LineEnd
"        if ($_ -match '[ \"&''<>|]') {" LineEnd
"          '\"' + ($_ -replace '\"', '\\\"') + '\"'" LineEnd
"        } else {" LineEnd
"          $_" LineEnd
"        }" LineEnd
"      }" LineEnd
"      $psi.Arguments = $escapedArgs -join ' '" LineEnd
"    }" LineEnd
"    $process = [System.Diagnostics.Process]::Start($psi)" LineEnd
"    $stdoutLines = [System.Collections.Generic.List[string]]::new()" LineEnd
"    while (-not $process.StandardOutput.EndOfStream) {" LineEnd
"      $line = $process.StandardOutput.ReadLine()" LineEnd
"      [Console]::Out.WriteLine($line)" LineEnd
"      $stdoutLines.Add($line)" LineEnd
"    }" LineEnd
"    $stderr = $process.StandardError.ReadToEnd()" LineEnd
"    $process.WaitForExit()" LineEnd
"    $code = $process.ExitCode" LineEnd
"    if ($code -ne " ToString(SHTL_CODE) ") {" LineEnd
"      if ($stderr) {" LineEnd
"        [Console]::Error.WriteLine($stderr)" LineEnd
"      }" LineEnd
"      $global:LASTEXITCODE = $code" LineEnd
"      return" LineEnd
"    }" LineEnd
"    if (-not $stderr) {" LineEnd
"      $global:LASTEXITCODE = 0" LineEnd
"      return" LineEnd
"    }" LineEnd
"    $lines = $stderr -split \"`r`n\" | ForEach-Object { $_.Trim() }" LineEnd
"    foreach ($line in $lines) {" LineEnd
"      if ($line -eq '') { continue }" LineEnd
"      if ($line.Length -lt 3) { continue }" LineEnd
"      if ($line[2] -ne '|') { continue }" LineEnd
"      $op = $line.Substring(0, 2)" LineEnd
"      $payload = $line.Substring(3)" LineEnd
"      switch ($op) {" LineEnd
"        '00' { continue }" LineEnd
"        '01' {" LineEnd
"          Remove-Item Function:\\_" SHTL_NAME " -ErrorAction SilentlyContinue" LineEnd
"          Remove-Item Variable:\\_" SHTL_UNIQUE "_guard -ErrorAction SilentlyContinue" LineEnd
"          Write-Host " SHTL_END_MSG "" LineEnd
"          $global:LASTEXITCODE = 0" LineEnd
"          return" LineEnd
"        }" LineEnd
"        '02' {" LineEnd
"          Remove-Item Variable:\\_" SHTL_UNIQUE "_guard -ErrorAction SilentlyContinue" LineEnd
"          & _" SHTL_NAME " " SHTL_FLAG_START "pwsh" LineEnd
"          $global:LASTEXITCODE = 0" LineEnd
"          return" LineEnd
"        }" LineEnd
"      }" LineEnd
"      if (-not $payload) { continue }" LineEnd
"      switch ($op) {" LineEnd
"        '10' {" LineEnd
"          if ($payload -match '=') {" LineEnd
"            $kv = $payload -split '=', 2" LineEnd
"            Set-Item -Path \"Env:$($kv[0])\" -Value $kv[1]" LineEnd
"            Set-Variable -Name $kv[0] -Value $kv[1] -Scope Global" LineEnd
"          }" LineEnd
"        }" LineEnd
"        '11' {" LineEnd
"          Remove-Item Env:$payload -ErrorAction SilentlyContinue" LineEnd
"          Remove-Item Variable:$payload -ErrorAction SilentlyContinue" LineEnd
"        }" LineEnd
"        '12' {" LineEnd
"          $env:PATH += \";\" + $payload" LineEnd
"          Set-Variable -Name PATH -Value $env:PATH -Scope Global" LineEnd
"        }" LineEnd
"        '13' {" LineEnd
"          $env:PATH = $payload + \";\" + $env:PATH" LineEnd
"          Set-Variable -Name PATH -Value $env:PATH -Scope Global" LineEnd
"        }" LineEnd
"        '14' {" LineEnd
"          $kv = $payload -split ':', 2" LineEnd
"          if ($kv[0] -and $kv[1]) {" LineEnd
"            $val = Get-Item Env:$kv[0] -ErrorAction SilentlyContinue" LineEnd
"            if ($val) { Set-Content -Path $kv[1] -Value $val.Value -NoNewline }" LineEnd
"            Add-Content -Path $kv[1] -Value \"`n\" -NoNewline" LineEnd
"          }" LineEnd
"        }" LineEnd
"        '15' {" LineEnd
"          . $payload" LineEnd
"        }" LineEnd
"        '20' {" LineEnd
"          Invoke-Expression $payload" LineEnd
"        }" LineEnd
"        '21' {" LineEnd
"          Set-Location $payload" LineEnd
"        }" LineEnd
"        '22' {" LineEnd
"          New-Item -ItemType Directory -Path $payload -Force" LineEnd
"        }" LineEnd
"        '23' {" LineEnd
"          Remove-Item -ItemType Directory -Path $payload -Force" LineEnd
"        }" LineEnd
"        '24' {" LineEnd
"          New-Item -ItemType File -Path $payload -Force" LineEnd
"        }" LineEnd
"        '25' {" LineEnd
"          Remove-Item -ItemType File -Path $payload -Force" LineEnd
"        }" LineEnd
"        '26' {" LineEnd
"          $parts = $payload -split ' ', 2" LineEnd
"          Copy-Item -Path $parts[0] -Destination $parts[1] -Force" LineEnd
"        }" LineEnd
"        '27' {" LineEnd
"          $parts = $payload -split ' ', 2" LineEnd
"          Move-Item -Path $parts[0] -Destination $parts[1] -Force" LineEnd
"        }" LineEnd
"        '30' {" LineEnd
"          [Console]::Error.WriteLine($payload)" LineEnd
"        }" LineEnd
"        '31' {" LineEnd
"          $kv = $payload -split ':', 3" LineEnd
"          [Console]::Error.WriteLine(\"{0}: {1} (code {2})\" -f $kv[0], $kv[1], $kv[2])" LineEnd
"        }" LineEnd
"        '32' {" LineEnd
"          [Console]::Error.WriteLine(\"warning: $payload\")" LineEnd
"        }" LineEnd
"        '33' {" LineEnd
"          [Console]::Error.WriteLine(\"info: $payload\")" LineEnd
"        }" LineEnd
"        '34' {" LineEnd
"          [Console]::Error.WriteLine(\"success: $payload\")" LineEnd
"        }" LineEnd
"      }" LineEnd
"    }" LineEnd
"    $global:LASTEXITCODE = 0" LineEnd
"  }" LineEnd
"}" LineEnd
);

/* ============================== Cmd ============================== */
#undef Comment
#define Comment SHTL_COMMENT_CMD
const char* g_startScriptCmd = InitConfig(
"@echo off" CmdInlineEnd
"set \"_st_tmp=%TEMP%\\_st_%RANDOM%_%TIME:~-5,2%%TIME:~-2%.txt\"" CmdInlineEnd
"setlocal enabledelayedexpansion" CmdInlineEnd
"if /i \"%~1\"==\"" SHTL_FLAG_END "\" (" CmdInlineEnd
"  doskey _" SHTL_NAME "=" CmdInlineEnd
"  echo " SHTL_END_MSG "" CmdInlineEnd
"  exit /b 0" CmdInlineEnd
")" CmdInlineEnd
"\"" SHTL_PROGRAM "\" %* 2>\"%_st_tmp%\"" CmdInlineEnd
"set \"_st_code=%errorlevel%\"" CmdInlineEnd
"if not \"%_st_code%\"==\"" ToString(SHTL_CODE) "\" (" CmdInlineEnd
"  type \"%_st_tmp%\" 2>nul" CmdInlineEnd
"  del /q \"%_st_tmp%\" 2>nul" CmdInlineEnd
"  exit /b %_st_code%" CmdInlineEnd
")" CmdInlineEnd
"set \"_st_stderr=\"" CmdInlineEnd
"for /f \"usebackq delims=\" %%i in (\"%_st_tmp%\") do (" CmdInlineEnd
"  set \"_st_stderr=!_st_stderr!%%i" CmdInlineEnd
"\"" CmdInlineEnd
")" CmdInlineEnd
"del /q \"%_st_tmp%\" 2>nul" CmdInlineEnd
"if \"!_st_stderr!\"==\"\" (" CmdInlineEnd
"  exit /b 0" CmdInlineEnd
")" CmdInlineEnd
"for %%L in (!_st_stderr!) do (" CmdInlineEnd
"  set \"_st_line=%%L\"" CmdInlineEnd
"  if not \"!_st_line!\"==\"\" (" CmdInlineEnd
"    if \"!_st_line:~2,1!\"==\"|\" (" CmdInlineEnd
"      set \"_st_op=!_st_line:~0,2!\"" CmdInlineEnd
"      set \"_st_payload=!_st_line:~3!\"" CmdInlineEnd
"      if \"!_st_op!\"==\"00\" (" CmdInlineEnd
"        rem ping: no-op" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"01\" (" CmdInlineEnd
"        doskey _" SHTL_NAME "=" CmdInlineEnd
"        echo " SHTL_END_MSG "" CmdInlineEnd
"        exit /b 0" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"02\" (" CmdInlineEnd
"        " SHTL_NAME " " SHTL_FLAG_START "cmd" CmdInlineEnd
"        exit /b 0" CmdInlineEnd
"      ) else if \"!_st_payload!\"==\"\" (" CmdInlineEnd
"        rem skip: 1x/2x/3x require payload" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"10\" (" CmdInlineEnd
"        for /f \"tokens=1,* delims==\" %%a in (\"!_st_payload!\") do (" CmdInlineEnd
"          endlocal & set \"%%a=%%b\" & setlocal enabledelayedexpansion" CmdInlineEnd
"        )" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"11\" (" CmdInlineEnd
"        endlocal & set \"_st_payload=!_st_payload!\" & setlocal enabledelayedexpansion" CmdInlineEnd
"        for %%v in (!_st_payload!) do set \"%%v=\"" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"12\" (" CmdInlineEnd
"        endlocal & set \"PATH=!PATH!!_st_payload!\" & setlocal enabledelayedexpansion" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"13\" (" CmdInlineEnd
"        endlocal & set \"PATH=!_st_payload!!PATH!\" & setlocal enabledelayedexpansion" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"14\" (" CmdInlineEnd
"        for /f \"tokens=1,* delims=:\" %%a in (\"!_st_payload!\") do (" CmdInlineEnd
"          if not \"%%a\"==\"\" if not \"%%b\"==\"\" (" CmdInlineEnd
"            echo !%%a!>\"%%b\"" CmdInlineEnd
"          )" CmdInlineEnd
"        )" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"15\" (" CmdInlineEnd
"        if exist \"!_st_payload!\" (" CmdInlineEnd
"          call \"!_st_payload!\"" CmdInlineEnd
"        )" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"20\" (" CmdInlineEnd
"        !_st_payload!" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"21\" (" CmdInlineEnd
"        cd /d \"!_st_payload!\"" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"22\" (" CmdInlineEnd
"        mkdir \"!_st_payload!\"" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"23\" (" CmdInlineEnd
"        rd \"!_st_payload!\"" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"24\" (" CmdInlineEnd
"        type nul > \"!_st_payload!\"" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"25\" (" CmdInlineEnd
"        del /q \"!_st_payload!\"" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"26\" (" CmdInlineEnd
"        for /f \"tokens=1,* delims= \" %%a in (\"!_st_payload!\") do (" CmdInlineEnd
"          copy \"%%a\" \"%%b\"" CmdInlineEnd
"        )" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"27\" (" CmdInlineEnd
"        for /f \"tokens=1,* delims= \" %%a in (\"!_st_payload!\") do (" CmdInlineEnd
"          ren \"%%a\" \"%%b\"" CmdInlineEnd
"        )" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"30\" (" CmdInlineEnd
"        echo !_st_payload! >&2" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"31\" (" CmdInlineEnd
"        for /f \"tokens=1,2,3 delims=:\" %%a in (\"!_st_payload!\") do (" CmdInlineEnd
"          echo %%a: %%b (code %%c) >&2" CmdInlineEnd
"        )" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"32\" (" CmdInlineEnd
"        echo warning: !_st_payload! >&2" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"33\" (" CmdInlineEnd
"        echo info: !_st_payload! >&2" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"34\" (" CmdInlineEnd
"        echo success: !_st_payload! >&2" CmdInlineEnd
"      )" CmdInlineEnd
"    )" CmdInlineEnd
"  )" CmdInlineEnd
")" CmdInlineEnd
"exit /b 0" CmdInlineEnd
);

/* ============================================================ *
 * Undef Extra Macros                                           *
 * ============================================================ */

#undef LineEnd
#undef CmdInLineEnd
#undef InitConfig
#undef _ToString
#undef ToString
#undef Comment

#undef SHTL_CODE

#undef SHELLTALK_C
#define SHELLTALK_C 0
#endif /* SHELLTALK_C */
