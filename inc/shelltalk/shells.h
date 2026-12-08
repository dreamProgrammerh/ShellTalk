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

#ifndef SHTL_NAME
#  define SHTL_NAME "shtl"
#endif

#ifndef SHTL_UNIQUE
#  define SHTL_UNIQUE "ST"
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
 * Setup lines (what gets written into each shell's RC file)   *
 * ============================================================ */

#define SHTL_SETUP_BASH   "eval \"$(" SHTL_NAME " " SHTL_FLAG_START "bash)\""
#define SHTL_SETUP_SH     "eval \"$(" SHTL_NAME " " SHTL_FLAG_START "sh)\""
#define SHTL_SETUP_ZSH    "eval \"$(" SHTL_NAME " " SHTL_FLAG_START "zsh)\""
#define SHTL_SETUP_FISH   SHTL_NAME " " SHTL_FLAG_START "fish | source"
#define SHTL_SETUP_PWSH   "Invoke-Expression ((" SHTL_NAME " " SHTL_FLAG_START "pwsh) -join \"`n\")"
/* CMD has no RC file
 *  p:shtl:cmd adds <%SHTL_NAME%>-wrapper.cmd next to the executable
 *  with doskey alias registered in AutoRun of current user
 */
#define SHTL_SETUP_CMD    "@echo off\ndoskey " SHTL_NAME "=call \"%.*s\" $*\n"
/* Include this in `<%SHTL_NAME%>_macro.cmd` file
 *  next to wrapper and executable files, also you need to add it to registry like this:
 *
 * ```cmd
 * reg add "HKCU\Software\Microsoft\Command Processor" /v AutoRun /t REG_EXPAND_SZ /d "C:\path\to\shtl\bin\shtl-macro.cmd" /f
 * ```
 *
 * Note:
 * > Use HKCU for current user only, or HKLM for all users (requires admin)
 * > The /d value must be the full absolute path to your macro file.
 */
/*%RM%*/
/*%RM%*/#endif /* SHELLTALK_SHELLS_H */
