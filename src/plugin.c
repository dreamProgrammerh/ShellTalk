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
    .log   = true,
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
    if (!_shtlLogSettings.log) return;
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

/* Resolve user's home directory into _shtlSelf.home.  Returns 0 on success, 1 on failure. */
static int _shtlResolveHome(void) {
    _shtlSelf.home = getenv("HOME");
    #if SHTL_WIN
        if (!_shtlSelf.home) _shtlSelf.home = getenv("USERPROFILE");
        if (_shtlSelf.home) goto success;

        const char* drive = getenv("HOMEDRIVE");
        const char* path  = getenv("HOMEPATH");
        if (!drive || !path) goto failed;

        _shtlSelf.home = (char*)_shtlArenaPointer();
        if (!_shtlArenaAlloc(snprintf(
            (char*)_shtlSelf.home, _shtlArenaSpace(), "%s%s", drive, path) + 1))
            goto failed;
    #else
        if (!_shtlSelf.home) goto failed;
    #endif

    success:
    _shtlVerbose("home resolved to %s", _shtlSelf.home);
    _shtlSelf.homeL = strlen(_shtlSelf.home);
    return 0;

    failed:
    _shtlError("failed to resolve home directory");
    return 1;
}

/* Resolve running executable's path into _shtlSelf.file and _shtlSelf.dir.
 * Returns 0 on success, 1 on failure. */
static int _shtlResolveSelfPath(void) {
     _shtlSelf.file = (char*)_shtlArenaPointer();

    #if SHTL_WIN
        DWORD n = GetModuleFileNameA(NULL, (char*)_shtlSelf.file, (DWORD)(_shtlArenaSpace()));
        if (n == 0 || n >= (DWORD)(_shtlArenaSpace())) {
            _shtlError("failed to resolve executable path via GetModuleFileNameA");
            return 1;
        }
        ((char*)_shtlSelf.file)[n] = '\0';
        _shtlArenaAlloc(n+1);
    #else
        ssize_t n = readlink("/proc/self/exe", _shtlSelf.file, (size_t)(_shtlArenaSpace()));
        if (n <= 0) {
            _shtlError("failed to resolve executable path via readlink");
            return 1;
        }
        _shtlSelf.file[n] = '\0';
        _shtlArenaAlloc(n+1);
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
    _shtlSelf.file = NULL;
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
    if (!f) return 0;

    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (len < 0) { fclose(f); return 0; }

    char* buf = malloc((size_t)len + 1);
    if (!buf) { fclose(f); return 0; }

    size_t n = fread(buf, 1, (size_t)len, f);
    buf[n] = '\0';
    fclose(f);

    *out = buf;
    return (size_t)len;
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
                      NULL, out, &size);

    if (st != ERROR_SUCCESS) {
        _shtlVerbose("CMD AutoRun registry value not found (code %ld)", (long)st);
        return 0;
    }
    if (size > outMax) {
        _shtlError("CMD AutoRun value too large (%lu bytes > %u)", (unsigned long)size, outMax);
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

#endif /* SHTL_WIN */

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

#define _CMDRC_ON_HOME "init.cmd"

/* Build CMD RC file path and ensure AutoRun registry is set.
 * Writes the resolved path to outBuf on success.  Returns length
 * written (>0), or -1 on failure. */
static int32_t _shtlMakeCmdRcPath(char* outBuf, uint32_t bufCap) {
    #if SHTL_WIN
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
            _shtlSelf.homeL, _shtlSelf.home, SHTL_SEP
        );

        if (n > 256 || n < 0) {
            _shtlError("failed to build CMD AutoRun command string");
            goto end;
        }
        if (!_shtlCmdSetAutoRun(buf, n)) {
            goto end;
        }

        int32_t pathLen = snprintf(
            outBuf, bufCap, "%.*s%c" _CMDRC_ON_HOME,
            _shtlSelf.homeL, _shtlSelf.home, SHTL_SEP
        );

        if (pathLen < 0 || (uint32_t)pathLen >= bufCap) {
            _shtlError("CMD RC output buffer too small (%u bytes)", bufCap);
            goto end;
        }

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
           _shtlSelf.homeL, _shtlSelf.home, SHTL_SEP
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
            _shtlSelf.homeL, _shtlSelf.home, SHTL_SEP
        );

        if (pathLen < 0 || (uint32_t)pathLen >= bufCap) {
            _shtlError("CMD RC output buffer too small (%u bytes)", bufCap);
            goto end;
        }

        res = pathLen;
        goto end;
    }

    // it's a path — return it for use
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
    #endif
    return -1;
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

    int32_t r = snprintf(outBuf, bufCap, path, _shtlSelf.homeL, _shtlSelf.home, SHTL_SEP);
    if (r >= (int32_t)bufCap) return -1;
    return r;
}

#undef _CMDRC_ON_HOME

/* The one-liner that gets written into an RC file (eval / source / Invoke-Expression). */
static const char* _shtlGetSetupLine(const ShellKind shell) {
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

    // Ensure the file ends with a newline before appending the block.
    if (dataLen > 0 && data[dataLen - 1] != '\n') {
        if (!_shtlAppendFile(path, (uint32_t)strlen(path), "\n", 1)) return -1;
    }

    char block[1024];
    int32_t idx = snprintf(block, sizeof(block),
        "%s %s" SHTL_MARKER "\n",
        line, cmt
    );

    if (idx > 1024) return -1;

    if (!_shtlAppendFile(path, (uint32_t)strlen(path), block, (size_t)idx)) return -1;
    return 0;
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

    if (strcmp(flag, SHTL_FLAG_START) == 0) {
        char* buf = malloc(_SHTL_INIT_MEMORY);
        if (!buf) {
            _shtlError("failed to allocate memory for init template!");
            *ret = 1;
            goto finish;
        }

        const uint32_t n = shtlInitScript(shell, buf, _SHTL_INIT_MEMORY - 1);
        if (n == 0) {
            free(buf);
            _shtlError("failed to get start script for shell (%s)", ShellKind_names[shell]);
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
