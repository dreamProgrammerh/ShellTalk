// shtl_config.h -- shelltalk configuration
// Edit this file.  It is included by both shelltalk.h and shtl.c,
// so your macros are visible to every translation unit.
//
// IMPORTANT:
//   for production, at least you should overwrite this three macros
//     1. `SHTL_NAME` -- Program / Wrapper name
//     2. `SHTL_GUARD` -- Shell guard variable
//     2. `SHTL_LINE_END_MARKER` -- Per-line marker
//
//     * More information on USAGE.md (Section 8)

#ifndef SHTL_CONFIG_H
#define SHTL_CONFIG_H

#define SHTL_NAME             "shtl"                  // <MUST be unique>
#define SHTL_VERSION          "0.1.0"
#define SHTL_GUARD            "_SHELLTALK_GUARD"      // <MUST be unique>
#define SHTL_START_MARKER     ">>> shtl 0.1.0 >>>"
#define SHTL_END_MARKER       "<<< shtl 0.1.0 <<<"
#define SHTL_LINE_END_MARKER  "<ST>"                  // <MUST be unique>
#define SHTL_ENV_CODE         89
#define SHTL_EXE_CODE         90
#define SHTL_CLEAR_CMD        "--clear"
#define SHTL_CLEAR_MSG        "shtl: shell integration removed"
#define SHTL_INIT_CMD         "--init"
#define SHTL_PLUG_IN_CMD      "--plug"
#define SHTL_PLUG_OUT_CMD     "--unplug"

#endif // SHTL_CONFIG_H
