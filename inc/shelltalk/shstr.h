#ifndef SHELLTALK_SHSTR_H
#define SHELLTALK_SHSTR_H 1
#include <stdint.h>

typedef struct ShString ShString;
struct ShString {
    const char* const   str;
    uint32_t            len;
};

#define SHS(string, length) ((ShString){string,length})
#define SHSL(string) ((ShString){string,sizeof(string)-1})

#endif /* SHELLTALK_SHSTR_H */
