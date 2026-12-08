/*%RM%*/#include "shelltalk/stringbuilder.h"
/*%RM%*/#include <stdlib.h>
/*%RM%*/
#define self StringBuilder* sb

int strbEnsure(self, uint32_t newLen) {
    if (newLen <= sb->cap) return 0;
    char* newBuf = realloc(sb->buf, (size_t)sb->cap * 2);
    if (!newBuf) return 1;
    sb->buf = newBuf;
    sb->cap *= 2;
    return 0;
}

int strbInit(self, uint32_t cap) {
    sb->buf = malloc(cap);
    if (!sb->buf) return 1;
    sb->cap = cap;
    sb->len = 0;
    return 0;
}

void strbRelease(self) {
    free(sb->buf);
    sb->buf = NULL;
    sb->cap = 0;
    sb->len = 0;
}

int strbAp(self, const char* restrict data, uint32_t len) {
    if (strbEnsure(sb, sb->len + len)) return 1;
    for (uint32_t i = 0; i < len; i++) {
        sb->buf[sb->len++] = data[i];
    }
    return 0;
}

int strbApChr(self, char ch) {
    if (strbEnsure(sb, sb->len + 1)) return 1;
    sb->buf[sb->len++] = ch;
    return 0;
}

int strbApU32(self, uint32_t val) {
    // u32 (sizeof("4294967295") - 1) = 10

    if (val == 0) {
        if (strbEnsure(sb, sb->len + 1)) return 1;
        sb->buf[sb->len++] = '0';
        return 0;
    }

    char buf[10];
    uint32_t idx = 0;

    while (val > 0) {
        uint32_t digit = val % 10;
        buf[idx++] = (char)('0' + digit);
        val /= 10;
    }

    if (strbEnsure(sb, sb->len + idx)) return 1;
    for (uint32_t i = idx; i-- > 0;) {
        sb->buf[sb->len++] = buf[i];
    }

    return 0;
}

int strbApI32(self, int32_t val) {
    // i32 (sizeof("-2147483647") - 1) = 11

    if (val == 0) {
        if (strbEnsure(sb, sb->len + 1)) return 1;
        sb->buf[sb->len++] = '0';
        return 0;
    }

    char buf[11];
    uint32_t idx = 0;

    int sign = val < 0 ? -1 : 1;

    if (val == INT32_MIN) val = INT32_MAX;
    else                  val *= sign;

    if (sign == -1) {
        buf[idx++] = '-';
    }

    while (val > 0) {
        uint32_t digit = val % 10;
        buf[idx++] = (char)('0' + digit);
        val /= 10;
    }

    if (strbEnsure(sb, sb->len + idx)) return 1;

    uint32_t stop = 0;
    if (sign == -1) {
        stop = 1;
        sb->buf[sb->len++] = '-';
    }

    for (uint32_t i = idx; i-- > stop;) {
        sb->buf[sb->len++] = buf[i];
    }

    return 0;
}

#undef self
