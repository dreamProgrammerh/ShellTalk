/*%RM%*/#ifndef SHELLTALK_SHSTR_H
/*%RM%*/#define SHELLTALK_SHSTR_H 1
/*%RM%*/#include <stdint.h>
/*%RM%*/
typedef struct ShString ShString;
struct ShString {
    const char* const   str;
    uint32_t            len;
};

#define SHS(string, length) ((ShString){string,length})
#define SHSL(string) ((ShString){string,sizeof(string)-1})
/*%RM%*/
/*%RM%*/#endif /* SHELLTALK_SHSTR_H */
