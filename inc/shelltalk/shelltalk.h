/*%RM%*//*
 * ==================================================================
 *  shelltalk.h - Shelltalk Public API
 * ==================================================================
 *
 * This header ...
 *
 * USAGE PATTERN
 * ------------------------------------------------------------------
 *
 *   int main(int argc, char** argv) {
 *       int ret;
 *       if (shtlArgs(argc, argv, &ret))
 *           return ret;
 *
 *       // ~~~ Your program logic ~~~ //
 *
 *       shtStVar(SHSL("KEY"), SHSL("value"));
 *       shtCmd(SHSL("cd /tmp"));
 *
 *       return shtlExit(0);
 *   }
 *
 * ------------------------------------------------------------------
 *//*%RM%*/
/*%RM%*/
/*%RM%*/#ifndef SHELLTALK_H
/*%RM%*/#define SHELLTALK_H 1
/*%RM%*/#include "./protocol.h"
/*%RM%*/#include "./plugin.h"
/*%RM%*/
/*%RM%*/#if !(SHELLTALK_PROTOCOL_H && SHELLTALK_PLUGIN_H)
/*%RM%*/#  error "shelltalk.h: missing includes"
/*%RM%*/#endif
/*%RM%*/
/*%RM%*/#endif /* SHELLTALK_H */
/*%RM%*/
/*%PT%*///#include <stdint.h>
/*%RM%*/
/*%EP%*///./shstr.h
/*%EP%*///./protocol.h
/*%EP%*///./plugin.h
