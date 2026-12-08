/*%RM%*/#ifndef SHELLTALK_STRB_H
/*%RM%*/#define SHELLTALK_STRB_H 1
/*%RM%*/#include <stdint.h>
/*%RM%*/
typedef struct {
    uint32_t len;
    uint32_t cap;
    char* buf;
} StringBuilder;

#define self StringBuilder* sb

int strbInit(self, uint32_t cap);
void strbRelease(self);
int strbEnsure(self, uint32_t newLen);

int strbAp(self, const char* data, uint32_t len);
int strbApChr(self, char ch);
int strbApU32(self, uint32_t val);
int strbApI32(self, int32_t val);

#undef self
/*%RM%*/
/*%RM%*/#endif /* SHELLTALK_STRB_H */
