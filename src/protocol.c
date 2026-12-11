/*%RM%*/#include "shelltalk/protocol.h"
/*%RM%*/#include "shelltalk/stringbuilder.h"
/*%RM%*/#include <stdio.h>
/*%RM%*/
StringBuilder shtSb = {0};

#define SHSS(x) #x

#define AP_CODE(code) \
    strbAp(&shtSb, SHSS(code) "|", sizeof(SHSS(code)))

#define AP_SHS(s) \
    strbAp(&shtSb, (s).str, (s).len)

#define AP_STR(s) \
    strbAp(&shtSb, s, sizeof(s)-1)

#define AP_CHR(c) \
    strbApChr(&shtSb, c)


res_t shtPing(void) {
    AP_CODE(SHTC_PING);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtUninstall(void) {
    AP_CODE(SHTC_UNINSTALL);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtRefresh(void) {
    AP_CODE(SHTC_REFRESH);
    AP_CHR('\n');
    return ResT_Success;
}


res_t shtStVar(ShString key, ShString val) {
    AP_CODE(SHTC_STVAR);
    AP_SHS(key);
    AP_CHR('=');
    AP_SHS(val);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtUnVar(ShString key) {
    AP_CODE(SHTC_UNVAR);
    AP_SHS(key);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtApPath(ShString path) {
    AP_CODE(SHTC_AP_PATH);
    AP_SHS(path);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtPpPath(ShString path) {
    AP_CODE(SHTC_PP_PATH);
    AP_SHS(path);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtVarFile(ShString key, ShString path) {
    AP_CODE(SHTC_VAR_FILE);
    AP_SHS(key);
    AP_CHR(':');
    AP_SHS(path);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtReloadEnv(ShString path) {
    AP_CODE(SHTC_RELOAD_ENV);
    AP_SHS(path);
    AP_CHR('\n');
    return ResT_Success;
}


res_t shtCmd(ShString command) {
    AP_CODE(SHTC_CMD);
    AP_SHS(command);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtCd(ShString dir) {
    AP_CODE(SHTC_CD);
    AP_SHS(dir);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtMkDir(ShString path) {
    AP_CODE(SHTC_MKDIR);
    AP_SHS(path);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtMkFile(ShString path) {
    AP_CODE(SHTC_MKFILE);
    AP_SHS(path);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtRmDir(ShString path) {
    AP_CODE(SHTC_RMDIR);
    AP_SHS(path);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtRmFile(ShString path) {
    AP_CODE(SHTC_RMFILE);
    AP_SHS(path);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtCopy(ShString src, ShString dst) {
    AP_CODE(SHTC_COPY);
    AP_CHR('\'');
    AP_SHS(src);
    AP_STR("' '");
    AP_SHS(dst);
    AP_CHR('\'');
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtMove(ShString oPath, ShString nPath) {
    AP_CODE(SHTC_MOVE);
    AP_CHR('\'');
    AP_SHS(oPath);
    AP_STR("' '");
    AP_SHS(nPath);
    AP_CHR('\'');
    AP_CHR('\n');
    return ResT_Success;
}


res_t shtError(ShString message) {
    AP_CODE(SHTC_ERROR);
    AP_SHS(message);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtFmtError(ShString title, ShString message, uint32_t code) {
    AP_CODE(SHTC_FMT_ERROR);
    AP_SHS(title);
    AP_CHR(':');
    AP_SHS(message);
    AP_CHR(':');
    strbApU32(&shtSb, code);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtWarning(ShString message) {
    AP_CODE(SHTC_WARNING);
    AP_SHS(message);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtInfo(ShString message) {
    AP_CODE(SHTC_INFO);
    AP_SHS(message);
    AP_CHR('\n');
    return ResT_Success;
}

res_t shtSuccess(ShString message) {
    AP_CODE(SHTC_SUCCESS);
    AP_SHS(message);
    AP_CHR('\n');
    return ResT_Success;
}


int _shtStart(void) {
    if (strbInit(&shtSb, 256)) return 1;
    return 0;
}

void _shtEnd(void) {
    strbRelease(&shtSb);
}

int _shtFlush(void) {
    if (shtSb.buf == NULL) return 1;
    if (shtSb.len == 0) return 0;
    if (fprintf(stderr, "%.*s", shtSb.len, shtSb.buf) < 0)
        return 1;
    shtSb.len = 0;
    return 0;
}

int _shtExit(int code) {
    if (shtSb.buf == NULL) return code;
    if (shtSb.len == 0) return code;
    return SHTC_RETURN;
}

#undef AP_CODE
#undef AP_SHS
#undef AP_STR
#undef AP_CHR
