#include "shelltalk/shelltalk.h"

int main(int argc, char* argv[]) {
    int ret;
    if (shtlArgs(argc, argv, &ret))
        return ret;

    shtStVar(SHSL("KEY"), SHSL("value"));
    shtCmd(SHSL("cd /tmp"));

    return shtlExit(0);
}

#define SHELLTALK_C 1
#include "shelltalk/shelltalk.h"
