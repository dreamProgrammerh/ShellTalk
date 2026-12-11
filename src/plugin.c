/*%RM%*/#include "shelltalk/plugin.h"
/*%RM%*/#include "shelltalk/shells.h"
/*%RM%*/#include <stdarg.h>
/*%RM%*/#include <stddef.h>
/*%RM%*/#include <stdint.h>
/*%RM%*/#include <stdbool.h>
/*%RM%*/#include <stdio.h>
/*%RM%*/#include <stdlib.h>
/*%RM%*/#include <string.h>
/*%RM%*/
/* ================================================================== *
 *  Platform detection                                                *
 * ================================================================== */

#define _SHTL_INIT_MEMORY 8192/*KB*/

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
#  ifndef _POSIX_C_SOURCE
#    define _POSIX_C_SOURCE 200809L
#  endif
#  include <sys/stat.h>
#  include <unistd.h>
#endif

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
    const char* file;   // absolute path of the running executable
    const char* dir;    // directory containing the executable
    const char* home;   // user's home directory
    uint32_t fileL;
    uint32_t dirL;
    uint32_t homeL;
} _shtlSelf = { NULL, NULL, NULL, 0, 0, 0 };

/* ================================================================== *
 *  Arena Allocator                                                   *
 *                                                                    *
 *  A simple bump allocator used for building file paths and other    *
 *  short-lived strings during plug / unplug.  Not general-purpose;   *
 *  call _shtlDestroy() to release everything at once.                *
 * ================================================================== */

static int _shtlArenaInit(uint32_t size) {
    _shtlArena.mem = malloc(size);
    if (!_shtlArena.mem) return 1;
    _shtlArena.cap = size;
    _shtlArena.usd = 0;
    return 0;
}

static void _shtlArenaDestroy(void) {
    free(_shtlArena.mem);
    _shtlArena.mem = NULL;
    _shtlArena.usd = 0;
    _shtlArena.cap = 0;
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

static int _shtlResolveHome(void) {
    _shtlSelf.home = getenv("HOME");
    #if SHTL_WIN
        if (!_shtlSelf.home) _shtlSelf.home = getenv("USERPROFILE");
        if (_shtlSelf.home) goto success;

        const char* drive = getenv("HOMEDRIVE");
        const char* path  = getenv("HOMEPATH");
        if (!drive || !path) goto failed;

        _shtlSelf.home = (char*)_shtlArena.mem + _shtlArena.usd;
        _shtlArena.usd += snprintf((char*)_shtlSelf.home, _shtlArenaSpace(), "%s%s", drive, path) + 1;
    #else
        if (!_shtlSelf.home) goto failed;
    #endif

    success:
    _shtlSelf.homeL = strlen(_shtlSelf.home);
    return 0;

    failed:
    return 1;
}

static int _shtlResolveSelfPath(void) {
     _shtlSelf.file = (char*)_shtlArena.mem + _shtlArena.usd;

    #if SHTL_WIN
        DWORD n = GetModuleFileNameA(NULL, (char*)_shtlSelf.file, (DWORD)(_shtlArenaSpace()));
        if (n == 0 || n >= (DWORD)(_shtlArenaSpace())) return 1;
        ((char*)_shtlSelf.file)[n] = '\0';
        _shtlArena.usd += n+1;
    #else
        ssize_t n = readlink("/proc/self/exe", _shtlSelf.file, (size_t)(_shtlArenaSpace()));
        if (n <= 0) return 1;
        _shtlSelf.file[n] = '\0';
        arena.usd += n+1;
    #endif

    if (n == 0) return 1;
    _shtlSelf.fileL = n;
    _shtlSelf.dirL = n;

    while (_shtlSelf.dirL > 0 && !SHTL_IS_SEP(_shtlSelf.file[_shtlSelf.dirL-1])) {
        --_shtlSelf.dirL;
    }

    // Remove last separator
    if (SHTL_IS_SEP(_shtlSelf.file[_shtlSelf.dirL-1])) --_shtlSelf.dirL;

    _shtlSelf.dir = (char*)_shtlArenaAlloc(_shtlSelf.dirL+1);

    for (unsigned int i = 0; i < _shtlSelf.dirL; i++)
        ((char*)_shtlSelf.dir)[i] = _shtlSelf.file[i];

    ((char*)_shtlSelf.dir)[_shtlSelf.dirL] = '\0';

    return 0;
}

/* Free all internal state. Called after every public API call that   *
 * touches the arena (plug, unplug, arg handling).                    */
static void _shtlDestroy(void) {
    _shtlArenaDestroy();
    _shtlSelf.file= NULL;
    _shtlSelf.dir = NULL;
    _shtlSelf.home = NULL;
    _shtlSelf.fileL = 0;
    _shtlSelf.dirL = 0;
    _shtlSelf.homeL = 0;
}

/* Resolve _shtlSelf.file, _shtlSelf.dir, and _shtlSelf.home.
 * Must be called before any operation that needs the executable path
 * or the user's home directory. */
static int _shtlInit(void) {
    if (_shtlArenaInit(8192)) return 1;

    if (_shtlResolveSelfPath()) {
        _shtlDestroy();
        return 1;
    }

    if (_shtlResolveHome()) {
        _shtlDestroy();
        return 1;
    }

    return 0;
}

/* Single-directory create.  Ignores EEXIST. */
static void _shtlMkdir(const char* path) {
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
static bool _shtlWriteFile(const char* path, const uint32_t pathLen, const char* data, size_t len) {
    {   // Ensure Parents exists
        char* tmp = (char*)_shtlArenaWant(pathLen+1);
        if (!tmp) return false;
        uint32_t n = pathLen;

        for (uint32_t i = 0; i < n; i++)
            tmp[i] = path[i];
        tmp[n] = '\0';

        // Find the last path separator
        while (n > 0 && !SHTL_IS_SEP(tmp[n])) n--;
        if (n == 0) goto parentsEnd;
        tmp[n] = '\0';

        for (char* p = tmp + 1; *p; p++) {
            if (SHTL_IS_SEP(*p)) {
                *p = '\0';
                _shtlMkdir(tmp);
                *p = SHTL_SEP;
            }
        }
        _shtlMkdir(tmp);
    }
    parentsEnd: ;

    FILE* f = fopen(path, "wb");
    if (!f) return false;
    size_t w = fwrite(data, 1, len, f);
    fclose(f);
    return w == len;
}

/*
 * Read an entire file into an allocated, NUL-terminated buffer.
 * Sets *outLen when non-NULL.  Returns NULL on any failure.
 */
static char* _shtlReadFile(const char* path, size_t* outLen) {
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;

    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (len < 0) { fclose(f); return NULL; }

    char* buf = malloc((size_t)len + 1);
    if (!buf) { fclose(f); return NULL; }

    size_t n = fread(buf, 1, (size_t)len, f);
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
static const char* _shtlComment(const ShellKind shell) {
    if (shell == ShellKind_Cmd) return SHTL_COMMENT_CMD;
    return SHTL_COMMENT_BASH; // bash, zsh, fish, and powershell all use '#'
}

/* RC file path for a given shell.  Returns 0 if the shell has no RC,
 * otherwise returns the length written to outBuf. */
static int32_t _shtlGetRcPath(const ShellKind shell, char* outBuf, uint32_t bufCap) {
    char* path = NULL;
    switch (shell) {
        case ShellKind_Bash:  path = "%.*s%c.bashrc"; break;
        case ShellKind_Zsh:   path = "%.*s%c.zshrc"; break;
        case ShellKind_Sh:    path = "%.*s%c.profile"; break;
        case ShellKind_Fish:
        #if SHTL_WIN
            path = "%.*s%c.config\\fish\\config.fish"; break;
        #else
            path = "%.*s%c.config/fish/config.fish"; break;
        #endif
        case ShellKind_Pwsh:
        #if SHTL_WIN
            path = "%.*s%cDocuments\\PowerShell\\Microsoft.PowerShell_profile.ps1";
        #else
            path = "%.*s%c.config/powershell/Microsoft.PowerShell_profile.ps1";
        #endif
            break;
        case ShellKind_Cmd: // CMD has no RC file, handled differently
        default:
            return 0;
    }

    return snprintf(outBuf, bufCap, path, _shtlSelf.homeL, _shtlSelf.home, SHTL_SEP);
}

/* The one-liner that gets written into an RC file (eval / source / Invoke-Expression). */
static const char* _shtlGetSetupLine(const ShellKind shell) {
    switch (shell) {
        case ShellKind_Bash:  return SHTL_SETUP_BASH;
        case ShellKind_Zsh:   return SHTL_SETUP_ZSH;
        case ShellKind_Sh:    return SHTL_SETUP_SH;
        case ShellKind_Fish:  return SHTL_SETUP_FISH;
        case ShellKind_Pwsh:  return SHTL_SETUP_PWSH;
        case ShellKind_Cmd:   // CMD has no RC, neither an eval command...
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
    const char* line = _shtlGetSetupLine(shell);
    const char* cmt  = _shtlComment(shell);
    if (!line) return -1;

    size_t prev = dataLen;
    int32_t needNewLine = (prev > 0 && data[prev - 1] != '\n');

    char block[1024];
    int32_t idx = 0; // block index

    if (needNewLine) block[idx++] = '\n';
    idx += snprintf(block + idx, (size_t)(sizeof(block) - (size_t)idx),
        "%s %s" SHTL_MARKER "\n",
        line, cmt
    );

    size_t total = prev + (size_t)idx;
    char* combined = malloc(total + 1);
    if (!combined) return -1;

    size_t idx2 = 0; // combined index
    if (data && prev > 0) {
        memcpy(combined, data, prev);
        idx2 = prev;
    }
    memcpy(combined + idx2, block, (size_t)idx);
    idx2 += (size_t)idx;
    combined[idx2] = '\0';

    int32_t rc = _shtlWriteFile(path, strlen(path), combined, idx2);
    free(combined);
    return rc;
}

/*
 * Remove every line whose tail matches SHTL_LINE_END_MARKER.
 * Returns the number of lines removed, or -1 if the file can't be read.
 */
static int32_t _shtlStripMarkedLines(const char* path) {
    size_t len;
    char* data = _shtlReadFile(path, &len);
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
    int32_t rc = _shtlWriteFile(path, strlen(path), out, idx);

    free(data);
    free(out);
    return rc < 0 ? -1 : (int32_t)removed;
}

/* ================================================================== *
 *  CMD Integration (Windows only)                                    *
 *                                                                    *
 *  CMD has no RC file.  Instead, p:shtl:cmd creates two files next   *
 *  to the running executable and registers a doskey macro in the     *
 *  Windows registry (HKCU AutoRun):                                  *
 *                                                                    *
 *    <exe-dir>/SHTL_NAME-wrapper.cmd  Protocol wrapper (batch file)  *
 *    <exe-dir>/SHTL_NAME-macro.cmd    doskey alias -> wrapper        *
 *                                                                    *
 *  The macro file is registered via:                                 *
 *    reg add "HKCU\Software\Microsoft\Command Processor"             *
 *          /v AutoRun /t REG_EXPAND_SZ /d "<macro-path>" /f          *
 * ================================================================== */

#if SHTL_WIN

/*
 * Set the CMD AutoRun registry value for the current user.
 * Returns true on success, false on failure.
 */
static bool _shtlCmdSetAutoRun(const char* macroPath) {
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
 * Returns true on success, false if the value doesn't match or
 * can't be read.
 */
static bool _shtlCmdClearAutoRun(const char* expectedPath) {
    HKEY key;
    if (RegOpenKeyExA(HKEY_CURRENT_USER,
            "Software\\Microsoft\\Command Processor",
            0, KEY_QUERY_VALUE | KEY_SET_VALUE, &key) != ERROR_SUCCESS)
        return false;

    char* existing = (char*)_shtlArena.mem + _shtlArena.usd;
    DWORD sz = _shtlArenaSpace();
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
static bool _shtlCmdSetup(void) {
    const uint32_t arenaSave = _shtlArena.usd;

    char* wrapper = (char*)_shtlArena.mem + _shtlArena.usd;
    const int32_t wrapperLen = snprintf(
        wrapper, _shtlArenaSpace(),
        "%.*s%c" SHTL_NAME "-wrapper.cmd",
        _shtlSelf.dirL, _shtlSelf.dir, SHTL_SEP
    );

    char* macro = (char*)_shtlArena.mem + _shtlArena.usd + wrapperLen + 1;
    const int32_t macroLen = snprintf(
        macro, _shtlArenaSpace() - wrapperLen,
        "%.*s%c" SHTL_NAME "-macro.cmd",
        _shtlSelf.dirL, _shtlSelf.dir, SHTL_SEP
    );

    if (wrapperLen <= 0 || macroLen <= 0) {
        fputs(SHTL_NAME ": failed to build script paths", stderr);
        return false;
    }

    wrapper[wrapperLen] = '\0';
    macro[macroLen] = '\0';
    _shtlArena.usd += wrapperLen + macroLen + 2;

    // 1. Write the protocol wrapper (g_startScriptCmd).
    if (!_shtlWriteFile(wrapper, wrapperLen,
        g_startScriptCmd,
        (uint32_t)strlen(g_startScriptCmd)
    )) {
        fprintf(stderr, SHTL_NAME ": failed to write %s\n", wrapper);
        _shtlArena.usd = arenaSave;
        return false;
    }

    // 2. Write the doskey macro file.
    //    Uses absolute path to the wrapper so the alias works
    //    regardless of the user's current directory.
    {
        int32_t setupLen = (int32_t)sizeof(SHTL_SETUP_CMD) - 1 + wrapperLen;
        char* content = (char*)_shtlArenaWant(setupLen);
        if (!content) {
            fputs(SHTL_NAME ": failed to allocate memory for macro content", stderr);
            _shtlArena.usd = arenaSave;
            return false;
        }

        setupLen = snprintf(content, setupLen, SHTL_SETUP_CMD, wrapperLen, wrapper);
        _shtlArena.usd += setupLen + 1; // + 1 null

        if (setupLen < 0 || !_shtlWriteFile(macro, macroLen, content, setupLen)) {
            fprintf(stderr, SHTL_NAME ": failed to write %s\n", macro);
            _shtlArena.usd = arenaSave;
            return false;
        }
    }

    /* 3. Register the macro file in CMD AutoRun. */
    if (!_shtlCmdSetAutoRun(macro)) {
        fprintf(stderr,
            SHTL_NAME ": files written but failed to register AutoRun\n"
            SHTL_NAME ": run this manually:\n"
            "  reg add \"HKCU\\Software\\Microsoft\\Command Processor\""
            " /v AutoRun /t REG_EXPAND_SZ /d \"%s\" /f\n",
            macro);
        _shtlArena.usd = arenaSave;
        return false;
    }

    fprintf(stdout,
        SHTL_NAME ": CMD integration installed:\n"
        "  wrapper : %s\n"
        "  macro   : %s\n"
        "  autorun : HKCU\\Software\\Microsoft\\Command Processor\\AutoRun\n",
        wrapper, macro
    );

    _shtlArena.usd = arenaSave;
    return true;
}

/* Remove wrapper.cmd + macro.cmd and clear HKCU AutoRun. */
static bool _shtlCmdTakedown(void) {
    const uint32_t arenaSave = _shtlArena.usd;

    char* wrapper = (char*)_shtlArena.mem + _shtlArena.usd;
    const int32_t wrapperLen = snprintf(
        wrapper, _shtlArenaSpace(),
        "%.*s%c" SHTL_NAME "-wrapper.cmd",
        _shtlSelf.dirL, _shtlSelf.dir, SHTL_SEP
    );

    char* macro = (char*)_shtlArena.mem + _shtlArena.usd + wrapperLen + 1;
    const int32_t macroLen = snprintf(
        macro, _shtlArenaSpace() - wrapperLen,
        "%.*s%c" SHTL_NAME "-macro.cmd",
        _shtlSelf.dirL, _shtlSelf.dir, SHTL_SEP
    );

    if (wrapperLen <= 0 || macroLen <= 0) {
        fputs(SHTL_NAME ": failed to build script paths", stderr);
        return false;
    }

    wrapper[wrapperLen] = '\0';
    macro[macroLen] = '\0';
    _shtlArena.usd += wrapperLen + macroLen + 2;

    /* Remove the AutoRun entry (only if it points to our macro). */
    _shtlCmdClearAutoRun(macro);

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
        fputs(SHTL_NAME ": CMD files not found (already clean)", stdout);
    }

    _shtlArena.usd = arenaSave;
    return true;
}

#endif /* SHTL_WIN */

/* ================================================================== *
 *  Public API                                                        *
 * ================================================================== */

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
        fputs("failed to initialize shelltalk protocol", stderr);
        return 1;
    }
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
            fprintf(stderr, "missing argument after %s\n", flag);
            _shtEnd();
            return 1;
        }
        val = argValue[2];
        valL = strlen(val);
    } else if (keyL > flagL) { // value at same arg
        val += keyL - flagL + 1;
        valL -= flagL;
        keyL = flagL;
    }

    ShellKind shell = shtlShellFrom(SHS(val, valL));

    *ret = 0;

    if (_shtlInit()) {
        *ret = 1;
        fputs("failed to initialize and resolve global variables", stderr);
        _shtEnd();
        return 1;
    }

    if (strcmp(flag, SHTL_FLAG_START) == 0) {
        char* buf = malloc(_SHTL_INIT_MEMORY);
        if (!buf) {
            fputs("failed to allocate memory for init template!", stderr);
            *ret = 1;
            goto finish;
        }

        const uint32_t n = shtlInitScript(shell, buf, _SHTL_INIT_MEMORY - 1);
        if (n == 0) {
            free(buf);
            fprintf(stderr, "failed to get start script for shell (%s)\n", ShellKind_names[shell]);
            *ret = 1;
            goto finish;
        }

        buf[n] = '\0';
        fputs(buf, stdout);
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
                fprintf(stderr, "failed to plug shelltalk (%s)\n", ShtlErr_names[e]);
                break;

            default: while (1); // unreachable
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
                fprintf(stderr, "failed to unplug shelltalk (%s)\n", ShtlErr_names[e]);
                break;

            default: while (1); // unreachable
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
        fputs("failed to flush to stderr", stderr);
        return 1;
    }
    _shtlDestroy();
    _shtEnd();
    return code;
}

void shtlExitNow(void) {
    int code = _shtExit(0);
    if (_shtFlush()) {
        fputs("failed to flush to stderr", stderr);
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
    if (shell == ShellKind_Cmd) {
        #if SHTL_WIN
            return _shtlCmdSetup();
        #else
            fputs(SHTL_NAME ": unsupported shell 'cmd' for current platform\n", stderr);
            return ShtlErr_UnsupportedShellForOs;
        #endif
    }

    char* rc = (char*)_shtlArena.mem + _shtlArena.usd;
    const int32_t rcLen = _shtlGetRcPath(shell, rc, _shtlArenaSpace());

    if (rcLen == 0) {
        fprintf(stderr, SHTL_NAME ": unsupported shell '%s' for plug\n", ShellKind_names[shell]);
        return ShtlErr_UnsupportedShell;
    }

    _shtlArena.usd += rcLen + 1;

    size_t dataLen;
    const char* data = _shtlReadFile(rc, &dataLen);

    if (_shtlHasSetup(data)) {
        free((void*)data);
        fprintf(stdout, SHTL_NAME ": already set up in %s\n", rc);
        return ShtlErr_AlreadyOk;
    }

    if (_shtlAppendSetup(rc, shell, data, dataLen) < 0) {
        free((void*)data);
        fprintf(stderr, SHTL_NAME ": failed to write %s\n", rc);
        return ShtlErr_FailedToSetup;
    }

    free((void*)data);
    fprintf(stdout, SHTL_NAME ": set up in %s\n", rc);
    return ShtlErr_Success;
}

ShtlErr shtlUnplug(ShellKind shell) {
    if (shell == ShellKind_Cmd) {
        #if SHTL_WIN
            return _shtlCmdTakedown();
        #else
            fputs(SHTL_NAME ": unsupported shell 'cmd' for current platform\n", stderr);
            return ShtlErr_UnsupportedShellForOs;
        #endif
    }

    char* rc = (char*)_shtlArena.mem + _shtlArena.usd;
    const int32_t rcLen = _shtlGetRcPath(shell, rc, _shtlArenaSpace());

    if (rcLen == 0) {
        fprintf(stderr, SHTL_NAME ": unsupported shell '%s'\n", ShellKind_names[shell]);
        return ShtlErr_UnsupportedShell;
    }

    _shtlArena.usd += rcLen + 1;
    const int32_t n = _shtlStripMarkedLines(rc);

    if (n < 0) {
        fprintf(stdout, SHTL_NAME ": %s not found (already clean)\n", rc);
        return ShtlErr_AlreadyOk;
    }
    if (n == 0) {
        fprintf(stdout, SHTL_NAME ": no marked lines in %s\n", rc);
        return ShtlErr_NoOp;
    }
    fprintf(stdout, SHTL_NAME ": removed %d lines from %s\n", n, rc);
    return ShtlErr_Success;
}
