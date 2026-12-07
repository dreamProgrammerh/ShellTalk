/*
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
 */

#ifndef SHELLTALK_H
#define SHELLTALK_H 1
#include "./protocol.h"
#include "./plugin.h"

#if !(SHELLTALK_PROTOCOL_H && SHELLTALK_PLUGIN_H)
#  error "shelltalk.h: missing includes"
#endif

#endif /* SHELLTALK_H */
