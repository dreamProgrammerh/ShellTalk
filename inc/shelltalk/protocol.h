/*%RM%*/#ifndef SHELLTALK_PROTOCOL_H
/*%RM%*/#define SHELLTALK_PROTOCOL_H 1
/*%RM%*/#include <stdint.h>
/*%RM%*/#include "./shstr.h"
/*%RM%*/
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
/*%RM%*/
/*%RM%*/#endif /* SHELLTALK_PROTOCOL_H */
