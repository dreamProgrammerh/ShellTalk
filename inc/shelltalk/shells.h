/*%RM%*/#ifndef SHELLTALK_SHELLS_H
/*%RM%*/#define SHELLTALK_SHELLS_H 1
/*%RM%*/#include "config.h"
/*%RM%*/#if !SHELLTALK_CONFIG_H
/*%RM%*/#  error "shells.h: missing config.h include"
/*%RM%*/#endif
/*%RM%*/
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
/*%RM%*/
/*%RM%*/#endif /* SHELLTALK_SHELLS_H */
