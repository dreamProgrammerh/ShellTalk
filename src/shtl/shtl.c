/*
 * shtl.c — shelltalk library implementation
 *
 * This file implements the shelltalk integration library.  It provides
 * everything a CLI program needs to hook into the user's shell via the
 * stderr-as-control-channel protocol.
 *
 * Organization:
 *   1. Type shorthands & platform detection
 *   2. Internal state (arena, pipe, paths)
 *   3. Arena allocator
 *   4. Pipe buffer  (stderr control channel)
 *   5. Platform initialization / teardown
 *   6. File I/O
 *   7. Shell metadata  (RC paths, setup lines, init templates)
 *   8. RC file management  (marker detection, append, strip)
 *   9. CMD integration  (Windows-only: wrapper, macro, registry)
 *  10. Public API  (everything declared in shtl.h)
 *
 * Compile (POSIX and Windows):
 *   gcc -std=c99 -Wall -Wextra -o bin/shtl src/main.c src/shtl.c
 *
 * Compile (MSVC):
 *   cl /W4 src/main.c src/shtl.c /link advapi32.lib
 */

#include "./shtl_config.h"
#include "./shelltalk.h"
#include "./shtl.h"

/* ================================================================== *
 *  Type Shorthands                                                   *
 * ================================================================== */

#include <stddef.h>
#include <stdbool.h>

typedef char                c8;
typedef unsigned char       u8;
typedef unsigned short      u16;
typedef unsigned int        u32;
typedef unsigned long long  u64;
typedef          char       i8;
typedef          short      i16;
typedef          int        i32;
typedef          long long  i64;
typedef float               f32;
typedef double              f64;
typedef size_t              usize;

/* ================================================================== *
 *  Shell Kind Names                                                  *
 * ================================================================== */

const char* ShellKind_names[] = {
  [SK_sh]             = "sh",
  [SK_bash]           = "bash",
  [SK_zsh]            = "zsh",
  [SK_fish]           = "fish",
  [SK_powershell]     = "powershell",
  [SK_cmd]            = "cmd",
  [SK_unknown]        = "unknown",
};


/* ================================================================== *
 *  Platform                                                          *
 * ================================================================== */

#if SHTL_WIN
#  include <windows.h>
#  include <direct.h> // for mkdir()
#  ifdef _MSC_VER
#    pragma comment(lib, "advapi32")
#  endif
#else
#  ifndef _POSIX_C_SOURCE
#    define _POSIX_C_SOURCE 200809L
#  endif
#  include <sys/stat.h>
#  include <unistd.h>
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

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ================================================================== *
 *  Internal State                                                    *
 * ================================================================== */

/* Bump allocator — used for transient paths during plug/unplug. */
static c8* arena = NULL;
static u32 arenaUsed = 0;
static u32 arenaCap = 0;

/* Resolved once at init time. */
static c8* st_selfFile = NULL;   /* absolute path of the running executable  */
static c8* st_selfDir  = NULL;   /* directory containing the executable      */
static c8* st_home     = NULL;   /* user's home directory                    */
static u32 st_selfFileLen = 0;
static u32 st_selfDirLen  = 0;
static u32 st_homeLen     = 0;

/* Dynamic buffer that accumulates env-vars / commands for the
 * stderr control channel.  Flushed by shtl_exit() / shtl_exitNow(). */
static c8* st_pipe = NULL;
static u32 st_pipeLen = 0;
static u32 st_pipeCap = 0;
static i32 st_exitCode = 0;

/* ================================================================== *
 *  Arena Allocator                                                    *
 *                                                                    *
 *  A simple bump allocator used for building file paths and other    *
 *  short-lived strings during plug / unplug.  Not general-purpose;   *
 *  call st_destroy() to release everything at once.                  *
 * ================================================================== */

static bool st_arenaInit(u32 size) {
    arena = malloc(size);
    if (!arena) return false;
    arenaCap = size;
    arenaUsed = 0;
    return true;
}

static void st_arenaDestroy(void) {
    free(arena);
    arena = NULL;
    arenaUsed = 0;
    arenaCap = 0;
}

/* Bump-allocate `size` bytes.  Returns NULL if out of space. */
static c8* st_arenaAlloc(u32 size) {
    if (arenaUsed + size > arenaCap) {
        return NULL;
    }
    c8* p = arena + arenaUsed;
    arenaUsed += size;
    return p;
}

/* Peek at the next `size` bytes without committing. */
static c8* st_arenaWant(u32 size) {
    if (arenaUsed + size > arenaCap) return NULL;
    return arena + arenaUsed;
}

/* ================================================================== *
 *  Pipe Buffer  (stderr control channel)                              *
 *                                                                    *
 *  Accumulates KEY=VALUE lines (env) or command text.  The caller    *
 *  appends via shtl_sendEnvVar / shtl_sendCmd, then                *
 *  shtl_exit() or shtl_exitNow() flushes to stderr with the         *
 *  correct exit code.                                                *
 * ================================================================== */

static bool st_pipeAppend(const c8* str, u32 len) {
    if (!str || len == 0) return false;
    if (st_pipe == NULL) { // Init
        st_pipeCap = 512;
        st_pipeLen = 0;
        st_pipe = malloc(st_pipeCap);
        if (!st_pipe) {
            st_pipeCap = 0;
            return false;
        }
    } else if (st_pipeLen + len > st_pipeCap) { // Grow
        const u32 newCap = st_pipeLen + len + (u32)((f32)st_pipeCap * 1.5f);
        c8* newPipe = realloc(st_pipe, newCap);
        if (!newPipe) return false;
        st_pipe = newPipe;
        st_pipeCap = newCap;
    }

    for (u32 i = 0; i < len; i++) {
        st_pipe[st_pipeLen+i] = str[i];
    }

    st_pipeLen += len;
    return true;
}

/* printf-style append into the pipe buffer. */
static bool st_pipeAppendFmt(const c8* str, ...) {
    va_list args;
    va_start(args, str);
    c8 buf[2048];
    u32 len = (u32)vsnprintf(buf, sizeof(buf), str, args);
    va_end(args);
    return st_pipeAppend(buf, len);
}

/* ================================================================== *
 *  Platform Initialization / Teardown                                *
 * ================================================================== */

/* Free all internal state. Called after every public API call that   *
 * touches the arena (plug, unplug, arg handling).                    */
static void st_destroy(void) {
    st_arenaDestroy();
    st_selfFile = NULL;
    st_selfDir = NULL;
    st_home = NULL;
    st_selfFileLen = 0;
    st_selfDirLen = 0;
    st_homeLen = 0;
}

/* Resolve st_selfFile, st_selfDir, and st_home.
 * Must be called before any operation that needs the executable path
 * or the user's home directory. */
static bool st_init(void) {
    if (!st_arenaInit(8192)) return false;

    st_selfFile = arena + arenaUsed;

    #if SHTL_WIN
        DWORD n = GetModuleFileNameA(NULL, st_selfFile, (DWORD)(arenaCap - arenaUsed));
        if (n == 0 || n >= (DWORD)(arenaCap - arenaUsed)) goto retFalse;
        st_selfFile[n] = '\0';
        arenaUsed += n+1;
    #else
        ssize_t n = readlink("/proc/self/exe", st_selfFile, (usize)(arenaCap - arenaUsed));
        if (n <= 0) goto retFalse;
        st_selfFile[n] = '\0';
        arenaUsed += n+1;
    #endif

    if (n == 0) goto retFalse;
    st_selfFileLen = n;
    st_selfDirLen = n;

    while (st_selfDirLen > 0 &&
                !SHTL_IS_SEP(st_selfFile[st_selfDirLen-1])) --st_selfDirLen;

    // Remove last separator
    if (SHTL_IS_SEP(st_selfFile[st_selfDirLen-1])) --st_selfDirLen;

    st_selfDir = st_arenaAlloc(st_selfDirLen+1);

    for (unsigned int i = 0; i < st_selfDirLen; i++)
        st_selfDir[i] = st_selfFile[i];
    st_selfDir[st_selfDirLen] = '\0';

    st_home = getenv("HOME");
    #if SHTL_WIN
        if (!st_home) st_home = getenv("USERPROFILE");
        if (!st_home) {
            const c8* drive = getenv("HOMEDRIVE");
            const c8* path  = getenv("HOMEPATH");
            if (drive && path) {
                st_home = arena + arenaUsed;
                arenaUsed += snprintf(st_home, arenaCap - arenaUsed, "%s%s", drive, path) + 1;
            } else {
                goto retFalse;
            }
        }
    #endif

    st_homeLen = strlen(st_home);

    return true;

    retFalse:

    st_destroy();
    return false;
}

/* Single-directory create.  Ignores EEXIST. */
static void st_mkdir(const c8* path) {
    #if SHTL_WIN
        _mkdir(path);
    #else
        mkdir(path, 0755);
    #endif
}

/* ================================================================== *
 *  File I/O                                                          *
 * ================================================================== */

/*
 * Write `data` to `path`, creating parent directories as needed.
 * Returns true on success, false on failure.
 */
static bool st_writeFile(const c8* path, const u32 pathLen, const c8* data, usize len) {
    {   // Ensure Parents exists
        c8* tmp = st_arenaWant(pathLen+1);
        if (!tmp) return false;
        u32 n = pathLen;

        for (u32 i = 0; i < n; i++)
            tmp[i] = path[i];
        tmp[n] = '\0';

        // Find the last path separator
        while (n > 0 && !SHTL_IS_SEP(tmp[n])) n--;
        if (n == 0) goto parentsEnd;
        tmp[n] = '\0';

        for (c8* p = tmp + 1; *p; p++) {
            if (SHTL_IS_SEP(*p)) {
                *p = '\0';
                st_mkdir(tmp);
                *p = SHTL_SEP;
            }
        }
        st_mkdir(tmp);
    }
    parentsEnd: ;

    FILE* f = fopen(path, "wb");
    if (!f) return false;
    usize w = fwrite(data, 1, len, f);
    fclose(f);
    return w == len;
}

/*
 * Read an entire file into a malloced, NUL-terminated buffer.
 * Sets *outLen when non-NULL.  Returns NULL on any failure.
 */
static c8* st_readFile(const c8* path, usize* outLen) {
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;

    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (len < 0) { fclose(f); return NULL; }

    c8* buf = malloc((usize)len + 1);
    if (!buf) { fclose(f); return NULL; }

    usize n = fread(buf, 1, (usize)len, f);
    buf[n] = '\0';
    fclose(f);

    if (outLen) *outLen = n;
    return buf;
}

/* ================================================================== *
 *  Shell Metadata                                                    *
 *                                                                    *
 *  Helpers that map a ShellKind to its comment prefix, RC file path, *
 *  setup line, and init template string.                             *
 * ================================================================== */

/* Comment prefix used in RC-file marker lines for each shell. */
static const c8* st_comment(const ShellKind shell) {
    if (shell == SK_cmd) return SHTL_CMD_COMMENT;
    return SHTL_BASH_COMMENT; // bash, zsh, fish, and powershell all use '#'
}

/* RC file path for a given shell.  Returns 0 if the shell has no RC,
 * otherwise returns the length written to outBuf. */
static i32 st_rcPath(const ShellKind shell, c8* outBuf, u32 bufCap) {
    c8* path = NULL;
    switch (shell) {
        case SK_bash:  path = "%.*s%c.bashrc"; break;
        case SK_zsh:   path = "%.*s%c.zshrc"; break;
        case SK_sh:    path = "%.*s%c.profile"; break;
        case SK_fish:
        #if SHTL_WIN
            path = "%.*s%c.config\\fish\\config.fish"; break;
        #else
            path = "%.*s%c.config/fish/config.fish"; break;
        #endif
        case SK_powershell:
        #if SHTL_WIN
            path = "%.*s%cDocuments\\PowerShell\\Microsoft.PowerShell_profile.ps1";
        #else
            path = "%.*s%c.config/powershell/Microsoft.PowerShell_profile.ps1";
        #endif
            break;
        case SK_cmd: // CMD has no RC file, handled differently
        default:
            return 0;
    }

    return snprintf(outBuf, bufCap, path, st_homeLen, st_home, SHTL_SEP);
}

/* The one-liner that gets written into an RC file (eval / source / Invoke-Expression). */
static const c8* st_setupLine(const ShellKind shell) {
    switch (shell) {
        case SK_bash:  return SHTL_SETUP_BASH;
        case SK_zsh:   return SHTL_SETUP_ZSH;
        case SK_sh:    return SHTL_SETUP_SH;
        case SK_fish:  return SHTL_SETUP_FISH;
        case SK_powershell: return SHTL_SETUP_PWSH;
        case SK_cmd: // CMD has no RC, neither an eval command...
        default:       return NULL;
    }
}

/* Init template for a given shell, or NULL. */
static const c8* st_initTemplate(const ShellKind shell) {
    switch (shell) {
        case SK_bash:       return SHELL_TALK_INIT_BASH;
        case SK_zsh:        return SHELL_TALK_INIT_ZSH;
        case SK_sh:         return SHELL_TALK_INIT_SH;
        case SK_fish:       return SHELL_TALK_INIT_FISH;
        case SK_powershell: return SHELL_TALK_INIT_PWSH;
        case SK_cmd:        return SHELL_TALK_INIT_CMD;
        default:            return NULL;
    }
}

/* ================================================================== *
 *  RC File Management                                                *
 *                                                                    *
 *  The setup block written into an RC file looks like this (bash):   *
 *                                                                    *
 *      #>>> shtl 0.1.0 >>><ST>                                       *
 *      eval "$(shtl --init bash)" #<ST>                              *
 *      #<<< shtl 0.1.0 >>><ST>                                       *
 *                                                                    *
 *  Every line ends with SHTL_LINE_END_MARKER so that --unplug can    *
 *  strip them safely without range-based deletion (which could       *
 *  corrupt nearby config from other tools).                          *
 * ================================================================== */

/* Does the file already contain a shelltalk line-end marker? */
static bool st_hasSetup(const c8* data) {
    if (!data) return false;
    return strstr(data, SHTL_LINE_END_MARKER) != NULL;
}

/*
 * Append the 3-line setup block to an RC file.
 * Returns 0 on success, -1 on failure.
 */
static i32 st_appendSetup(const c8* path, const ShellKind shell, const c8* data, usize dataLen) {
    const c8* line = st_setupLine(shell);
    const c8* cmt  = st_comment(shell);
    if (!line) return -1;

    usize prev = dataLen;
    i32 needNewLine = (prev > 0 && data[prev - 1] != '\n');

    c8 block[1024];
    i32 idx = 0; // block index

    if (needNewLine) block[idx++] = '\n';
    idx += snprintf(block + idx, (usize)(sizeof(block) - (usize)idx),
        "%s"  SHTL_START_MARKER SHTL_LINE_END_MARKER "\n"
        "%s %s" SHTL_LINE_END_MARKER "\n"
        "%s" SHTL_END_MARKER SHTL_LINE_END_MARKER "\n"
        , cmt, line, cmt, cmt
    );

    usize total = prev + (usize)idx;
    c8* combined = malloc(total + 1);
    if (!combined) return -1;

    usize idx2 = 0; // combined index
    if (data && prev > 0) {
        memcpy(combined, data, prev);
        idx2 = prev;
    }
    memcpy(combined + idx2, block, (usize)idx);
    idx2 += (usize)idx;
    combined[idx2] = '\0';

    i32 rc = st_writeFile(path, strlen(path), combined, idx2);
    free(combined);
    return rc;
}

/*
 * Remove every line whose tail matches SHTL_LINE_END_MARKER.
 * Returns the number of lines removed, or -1 if the file can't be read.
 */
static i32 st_stripMarkedLines(const c8* path) {
    usize len;
    c8* data = st_readFile(path, &len);
    if (!data) return -1;

    c8* out = malloc(len + 1);
    if (!out) { free(data); return -1; }

    const usize mlen = sizeof(SHTL_LINE_END_MARKER) - 1;
    usize idx = 0, removed = 0;
    const c8* lineStart = data;

    for (const c8* p = data; ; p++) {
        /* Not at end of line — keep scanning. */
        if (*p != '\n' && *p != '\0') continue;

        const usize llen = (usize)(p - lineStart);
        bool marked = false;
        if (llen >= mlen) {
            marked = memcmp(p - mlen, SHTL_LINE_END_MARKER, mlen) == 0;
        }

        if (marked) {
            removed++;
        } else {
            memcpy(out + idx, lineStart, llen);
            idx += llen;
            if (*p == '\n') out[idx++] = '\n';
        }

        lineStart = p + 1;

        /* End of file — stop. */
        if (*p == '\0') break;
    }

    out[idx] = '\0';
    i32 rc = st_writeFile(path, strlen(path), out, idx);

    free(data);
    free(out);
    return rc < 0 ? -1 : (i32)removed;
}

/* ================================================================== *
 *  CMD Integration  (Windows only)                                   *
 *                                                                    *
 *  CMD has no RC file.  Instead, --plug cmd creates two files next   *
 *  to the running executable and registers a doskey macro in the      *
 *  Windows registry (HKCU AutoRun):                                   *
 *                                                                    *
 *    <exe-dir>/SHTL_NAME-wrapper.cmd   Protocol wrapper (batch file)   *
 *    <exe-dir>/SHTL_NAME-macro.cmd     doskey alias -> wrapper         *
 *                                                                    *
 *  The macro file is registered via:                                  *
 *    reg add "HKCU\Software\Microsoft\Command Processor"              *
 *          /v AutoRun /t REG_EXPAND_SZ /d "<macro-path>" /f          *
 * ================================================================== */

#if SHTL_WIN

/*
 * Set the CMD AutoRun registry value for the current user.
 * Returns true on success, false on failure.
 */
static bool cmd_setAutoRun(const c8* macroPath) {
    HKEY key;
    if (RegOpenKeyExA(HKEY_CURRENT_USER,
            "Software\\Microsoft\\Command Processor",
            0, KEY_SET_VALUE, &key) != ERROR_SUCCESS)
        return false;

    DWORD len = (DWORD)(strlen(macroPath) + 1);
    LONG rc = RegSetValueExA(key, "AutoRun", 0, REG_EXPAND_SZ,
                             (const BYTE*)macroPath, len);
    RegCloseKey(key);
    return rc == ERROR_SUCCESS;
}

/*
 * Clear the CMD AutoRun registry value, but only if it currently
 * points to `expectedPath`.  This prevents clobbering a value
 * that was set by another tool.
 * Returns true on success, false if the value doesn't match or can't be read.
 */
static bool cmd_clearAutoRun(const c8* expectedPath) {
    HKEY key;
    if (RegOpenKeyExA(HKEY_CURRENT_USER,
            "Software\\Microsoft\\Command Processor",
            0, KEY_QUERY_VALUE | KEY_SET_VALUE, &key) != ERROR_SUCCESS)
        return false;

    c8* existing = arena + arenaUsed;
    DWORD sz = arenaCap - arenaUsed;
    DWORD type = 0;
    if (RegQueryValueExA(key, "AutoRun", NULL, &type,
                         (BYTE*)existing, &sz) != ERROR_SUCCESS) {
        RegCloseKey(key);
        return false;
    }

    if (strcmp(existing, expectedPath) != 0) {
        RegCloseKey(key);
        return false; // not ours, leave it alone
    }

    LONG rc = RegDeleteValueA(key, "AutoRun");
    RegCloseKey(key);
    return rc == ERROR_SUCCESS;
}

/* Write wrapper.cmd + macro.cmd and register in HKCU AutoRun. */
static bool cmd_setup(void) {
    const u32 arenaSave = arenaUsed;

    c8* wrapper = arena + arenaUsed;
    const i32 wrapperLen = snprintf(
        wrapper, arenaCap - arenaUsed,
        "%.*s%c" SHTL_NAME "-wrapper.cmd",
        st_selfDirLen, st_selfDir, SHTL_SEP
    );

    c8* macro = arena + arenaUsed + wrapperLen + 1;
    const i32 macroLen = snprintf(
        macro, arenaCap - arenaUsed - wrapperLen,
        "%.*s%c" SHTL_NAME "-macro.cmd",
        st_selfDirLen, st_selfDir, SHTL_SEP
    );

    if (wrapperLen <= 0 || macroLen <= 0) {
        fputs(SHTL_NAME ": failed to build script paths\n", stderr);
        return false;
    }

    wrapper[wrapperLen] = '\0';
    macro[macroLen] = '\0';
    arenaUsed += wrapperLen + macroLen + 2;

    // 1. Write the protocol wrapper (SHELL_TALK_INIT_CMD).
    if (!st_writeFile(wrapper, wrapperLen,
        SHELL_TALK_INIT_CMD,
        (u32)strlen(SHELL_TALK_INIT_CMD)
    )) {
        fprintf(stderr, SHTL_NAME ": failed to write %s\n", wrapper);
        arenaUsed = arenaSave;
        return false;
    }

    // 2. Write the doskey macro file.
    //    Uses absolute path to the wrapper so the alias works
    //    regardless of the user's current directory.
    {
        i32 setupLen = (i32)sizeof(SHTL_SETUP_CMD) - 1 + wrapperLen;
        c8* content = st_arenaWant(setupLen);
        if (!content) {
            fprintf(stderr, SHTL_NAME ": failed to allocate memory for macro content\n");
            arenaUsed = arenaSave;
            return false;
        }

        setupLen = snprintf(content, setupLen, SHTL_SETUP_CMD, wrapperLen, wrapper);
        arenaUsed += setupLen + 1; // + 1 null

        if (setupLen < 0 || !st_writeFile(macro, macroLen, content, setupLen)) {
            fprintf(stderr, "%s: failed to write %s\n", SHTL_NAME, macro);
            arenaUsed = arenaSave;
            return false;
        }
    }

    /* 3. Register the macro file in CMD AutoRun. */
    if (!cmd_setAutoRun(macro)) {
        fprintf(stderr,
            "%s: files written but failed to register AutoRun\n"
            "%s: run this manually:\n"
            "  reg add \"HKCU\\Software\\Microsoft\\Command Processor\""
            " /v AutoRun /t REG_EXPAND_SZ /d \"%s\" /f\n",
            SHTL_NAME, SHTL_NAME, macro);
        arenaUsed = arenaSave;
        return false;
    }

    fprintf(stdout,
        SHTL_NAME ": CMD integration installed:\n"
        "  wrapper : %s\n"
        "  macro   : %s\n"
        "  autorun : HKCU\\Software\\Microsoft\\Command Processor\\AutoRun\n",
        wrapper, macro
    );

    arenaUsed = arenaSave;
    return true;
}

/* Remove wrapper.cmd + macro.cmd and clear HKCU AutoRun. */
static bool cmd_takedown(void) {
    const u32 arenaSave = arenaUsed;

    c8* wrapper = arena + arenaUsed;
    const i32 wrapperLen = snprintf(
        wrapper, arenaCap - arenaUsed,
        "%.*s%c" SHTL_NAME "-wrapper.cmd",
        st_selfDirLen, st_selfDir, SHTL_SEP
    );

    c8* macro = arena + arenaUsed + wrapperLen + 1;
    const i32 macroLen = snprintf(
        macro, arenaCap - arenaUsed - wrapperLen,
        "%.*s%c" SHTL_NAME "-macro.cmd",
        st_selfDirLen, st_selfDir, SHTL_SEP
    );

    if (wrapperLen <= 0 || macroLen <= 0) {
        fputs(SHTL_NAME ": failed to build script paths\n", stderr);
        return false;
    }

    wrapper[wrapperLen] = '\0';
    macro[macroLen] = '\0';
    arenaUsed += wrapperLen + macroLen + 2;

    /* Remove the AutoRun entry (only if it points to our macro). */
    cmd_clearAutoRun(macro);

    bool removed = false;
    if (remove(wrapper) == 0) {
        fprintf(stdout, SHTL_NAME ": removed %s\n", wrapper);
        removed = true;
    }
    if (remove(macro) == 0) {
        fprintf(stdout, SHTL_NAME ": removed %s\n", macro);
        removed = true;
    }
    if (removed == false) {
        fputs(SHTL_NAME ": CMD files not found (already clean)\n", stdout);
    }

    arenaUsed = arenaSave;
    return true;
}

#endif /* SHTL_WIN */

/* ================================================================== *
 *  Public API  (declared in shtl.h)                                 *
 * ================================================================== */

ShellKind shtl_shellFromName(const c8* name, u32 nameLen) {
    if (nameLen == 0) return SK_unknown;

    if (strncmp(name, "sh", nameLen) == 0)      return SK_sh;
    if (strncmp(name, "posix", nameLen) == 0)   return SK_sh;
    if (strncmp(name, "bash", nameLen) == 0)    return SK_bash;
    if (strncmp(name, "zsh", nameLen) == 0)     return SK_zsh;
    if (strncmp(name, "fish", nameLen) == 0)    return SK_fish;
    if (strncmp(name, "pwsh", nameLen) == 0)    return SK_powershell;
    if (strncmp(name, "powershell", nameLen) == 0) return SK_powershell;
    if (strncmp(name, "cmd", nameLen) == 0)     return SK_cmd;

    return SK_unknown;
}

u32 shtl_initScript(ShellKind shell, c8* outBuf, u32 bufSize) {
    const c8* temp = st_initTemplate(shell);
    if (temp == NULL) return 0;

    u32 i = 0;
    for (; i < bufSize && *temp; i++) {
        outBuf[i] = *temp;
        temp++;
    }

    return i;
}

bool shtl_sendEnvVar(const c8* name, u32 nameLen,
                     const c8* value, u32 valueLen) {
    const u32 s = st_pipeLen;
    if (st_exitCode == 0 || st_exitCode != SHTL_ENV_CODE) {
        st_pipeLen = 0; // reset when switching to a different code
    }

    const bool res = st_pipeAppendFmt("%.*s=%.*s\n", nameLen, name, valueLen, value);
    if (res) {
        st_exitCode = SHTL_ENV_CODE;
        return true;
    } else {
        st_pipeLen = s; // restore
        return false;
    }
}

bool shtl_sendCmd(const c8* command, u32 commandLen) {
    const u32 s = st_pipeLen;
    if (st_exitCode == 0 || st_exitCode != SHTL_EXE_CODE) {
        st_pipeLen = 0; // reset when switching to a different code
    }

    const bool res = st_pipeAppendFmt("%.*s\n", commandLen, command);
    if (res) {
        st_exitCode = SHTL_EXE_CODE;
        return true;
    } else {
        st_pipeLen = s; // restore
        return false;
    }
}

bool shtl_handleArgs(const u32 argCount, c8* argValue[], i32* ret) {
    if (argCount < 2) return false;
    if (!st_init()) {
        *ret = 1;
        fprintf(stderr, "failed to initialize shtl\n");
        return true;
    }

    const bool noThirdOption = argCount < 3;
    bool res = false;

    #define ArgIs(i, s) (strcmp(argValue[(i)], (s)) == 0)
    #define errMissingShell(name, cmd) \
      fprintf(stderr, "%s: missing shell after %s\n", name, cmd);

    u8 state = 0; // 0=nomatch | 1=init | 2=plug | 3=unplug | 10=missing_shell
    if (ArgIs(1, SHTL_INIT_CMD)) {
        if (noThirdOption) { state = 10; errMissingShell(SHTL_NAME, SHTL_INIT_CMD); }
        else state = 1;
        goto handle;
    }

    if (ArgIs(1, SHTL_PLUG_IN_CMD)) {
        if (noThirdOption) { state = 10; errMissingShell(SHTL_NAME, SHTL_PLUG_IN_CMD); }
        else state = 2;
        goto handle;
    }

    if (ArgIs(1, SHTL_PLUG_OUT_CMD)) {
        if (noThirdOption) { state = 10; errMissingShell(SHTL_NAME, SHTL_PLUG_OUT_CMD); }
        else state = 3;
        goto handle;
    }

    #undef ArgIs

    if (state == 0) {
        *ret = 0;
        res = false;
        goto end;
    }

    handle: ;

    ShellKind shell = SK_unknown;
    if (!noThirdOption) shell = shtl_shellFromName(argValue[2], strlen(argValue[2]));
    #if SHTL_POSIX
        if (shell == SK_cmd) {
            *ret = 1;
            res = true;
            goto end;
        }
    #endif

    *ret = 0;
    res = true;
    switch (state) {
        case 1: {
            c8* buf = malloc(8192/*KB*/);
            if (!buf) {
                fputs("Failed to allocate memory for init template!", stderr);
                *ret = 1;
                break;
            }

            const u32 n = shtl_initScript(shell, buf, 8192);
            if (n == 0) {
                *ret = 1;
                free(buf);
                break;
            }

            buf[n] = '\0';
            fputs(buf, stdout);

            free(buf);
            break;
        }
        case 2:
            if (!shtl_plug(shell)) *ret = 1;
            break;
        case 3:
            if (!shtl_unplug(shell)) *ret = 1;
            break;
        case 10: // missing shell
            *ret = 1;
            break;
        case 0:
        default:
            res = false;
    }

    end:

    st_destroy();
    return res;
}

i32 shtl_exit(i32 code) {
    if (code != 0) return code;
    st_pipe[st_pipeLen] = '\0';
    fputs(st_pipe, stderr);

    free(st_pipe);
    st_pipe = NULL;
    st_pipeLen = 0;
    st_pipeCap = 0;
    return st_exitCode;
}

void shtl_exitNow(void) {
    if (st_pipeLen == 0 || !st_pipe) {
        free(st_pipe);
        st_pipe = NULL;
        exit(0);
    }
    st_pipe[st_pipeLen] = '\0';
    fputs(st_pipe, stderr);

    free(st_pipe);
    st_pipe = NULL;
    st_pipeLen = 0;
    st_pipeCap = 0;
    exit(st_exitCode);
}

bool shtl_plug(ShellKind shell) {
    if (shell == SK_cmd) {
        #if SHTL_WIN
            return cmd_setup();
        #else
            fputs(SHTL_NAME ": unsupported shell 'cmd' for current platform\n", stderr);
            return false;
        #endif
    }

    c8* rc = arena + arenaUsed;
    const i32 rcLen = st_rcPath(shell, rc, arenaCap - arenaUsed);

    if (rcLen == 0) {
        fprintf(stderr, SHTL_NAME ": unsupported shell '%s' for plug\n", ShellKind_names[shell]);
        return false;
    }

    arenaUsed += rcLen + 1;

    usize dataLen;
    const c8* data = st_readFile(rc, &dataLen);

    if (st_hasSetup(data)) {
        free((void*)data);
        printf("%s: already set up in %s\n", SHTL_NAME, rc);
        return true;
    }
    if (st_appendSetup(rc, shell, data, dataLen) < 0) {
        free((void*)data);
        fprintf(stderr, "%s: failed to write %s\n", SHTL_NAME, rc);
        return false;
    }

    free((void*)data);
    fprintf(stdout, SHTL_NAME ": set up in %s\n", rc);
    return true;
}

bool shtl_unplug(ShellKind shell) {
    if (shell == SK_cmd) {
        #if SHTL_WIN
            return cmd_takedown();
        #else
            fputs(SHTL_NAME ": unsupported shell 'cmd' for current platform\n", stderr);
            return false;
        #endif
    }

    c8* rc = arena + arenaUsed;
    const i32 rcLen = st_rcPath(shell, rc, arenaCap - arenaUsed);

    if (rcLen == 0) {
        fprintf(stderr, SHTL_NAME ": unsupported shell '%s'\n", ShellKind_names[shell]);
        return false;
    }

    arenaUsed += rcLen + 1;
    const i32 n = st_stripMarkedLines(rc);

    if (n < 0) {
        fprintf(stdout, SHTL_NAME ": %s not found (already clean)\n", rc);
        return true;
    }
    if (n == 0) {
        fprintf(stdout, SHTL_NAME ": no marked lines in %s\n", rc);
        return true;
    }
    fprintf(stdout, SHTL_NAME ": removed %d lines from %s\n", n, rc);
    return true;
}
