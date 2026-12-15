/*%RM%*/#ifndef SHELLTALK_SHSTR_H
/*%RM%*/#define SHELLTALK_SHSTR_H 1
/*%RM%*/#include <stdint.h>
/*%RM%*/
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
/*%RM%*/
/*%RM%*/#endif /* SHELLTALK_SHSTR_H */
