// ))_
#define SHTL_ASCII_LOGO \
  "██╗  ██╗         \n" \
  "╚██╗ ╚██╗        \n" \
  " ██║  ██║        \n" \
  " ██║  ██║        \n" \
  "██╔╝ ██╔╝███████╗\n" \
  "╚═╝  ╚═╝ ╚══════╝\n"

// SHELLTALK
#define SHTL_ASCII_NAME \
  "███████╗██╗  ██╗███████╗██╗     ██╗  ████████╗ █████╗ ██╗     ██╗  ██╗\n" \
  "██╔════╝██║  ██║██╔════╝██║     ██║  ╚══██╔══╝██╔══██╗██║     ██║ ██╔╝\n" \
  "███████╗███████║█████╗  ██║     ██║     ██║   ███████║██║     █████╔╝ \n" \
  "╚════██║██╔══██║██╔══╝  ██║     ██║     ██║   ██╔══██║██║     ██╔═██╗ \n" \
  "███████║██║  ██║███████╗███████╗███████╗██║   ██║  ██║███████╗██║  ██╗\n" \
  "╚══════╝╚═╝  ╚═╝╚══════╝╚══════╝╚══════╝╚═╝   ╚═╝  ╚═╝╚══════╝╚═╝  ╚═╝\n"

#define SHTL_IMPLEMENTATION
#include "shtl/shelltalk.h"

#include <stdio.h>
#include <string.h>

#define _ToString(x) #x
#define ToString(x) _ToString(x)

static void usage();
static int parseDirectives(unsigned int argc, char* argv[]);

int main(int argc, char* argv[]) {
    int ret;
    if (shtl_handleArgs(argc, argv, &ret)) return ret;

    #define ArgIs(i, s) (strcmp(argv[(i)], (s)) == 0)
    
    printf(SHTL_GUARD);

    if (argc < 2) {
        printf(
            "\033[2J\033[H"
            "\033[1;34m"
            SHTL_ASCII_LOGO
            "\n\033[1;36m"
            SHTL_ASCII_NAME
            "\033[0m\n"
            "\033[33m"
            "  " SHTL_NAME "  --  ShellTalk " SHTL_VERSION "\n"
            "\033[0m\n"
        );
        return 0;
    }

    if (ArgIs(1, "--help") || ArgIs(1, "-h")) {
        usage();
        return 0;
    }

    #undef ArgIs

    const int code = parseDirectives(argc, argv);
    return shtl_exit(code);
}

void usage() {
    puts(
        "Usage: " SHTL_NAME " [command] [args...]\n"
        "\n"
        "Commands:\n"
        "  " SHTL_INIT_CMD " <shell>      Print shell init template\n"
        "  " SHTL_PLUG_IN_CMD " <shell>      Install shell integration\n"
        "  " SHTL_PLUG_OUT_CMD " <shell>    Remove shell integration\n"
        "  " SHTL_CLEAR_CMD "               Clear integration for current shell session\n"
        "  --help              Show this help\n"
        "\n"
        "Shells: bash, zsh, sh (posix), fish, powershell (pwsh), cmd\n"
        "\n"
        "Test directives (stderr protocol):\n"
        "  =KEY:VALUE          exit " ToString(SHTL_ENV_CODE) ",  stderr: KEY=VALUE\n"
        "  ^COMMAND            exit " ToString(SHTL_EXE_CODE) ",  stderr: COMMAND\n"
        "  ^ COMMAND           (standalone prefix, next arg is value)\n"
    );
}

int parseDirectives(unsigned int argc, char* argv[]) {
    char tmp[4096];
    for (unsigned int i = 1; i < argc; i++) {
        const char pfx = argv[i][0];

        if (pfx != '=' && pfx != '^') {
            fprintf(stderr, SHTL_NAME ": unknown argument: %s\n", argv[i]);
            return 1;
        }

        char* key = NULL;
        char* val = NULL;
        int keyLen = 0;
        int valLen = 0;

        // Collect the raw value
        key = argv[i] + 1; // Skip prefix

        /* Is it standalone prefix? Consume the next argument. */
        if (*key == '\0') {
            if (++i >= argc) {
                fprintf(stderr, SHTL_NAME ": missing value after '%c'\n", pfx);
                return 1;
            }
            key = argv[i];
        }

        // Trim leading whitespace
        while (*key == ' ' || *key == '\t') key++;

        keyLen = (int)strlen(key);

        if (keyLen == 0) {
            fprintf(stderr, SHTL_NAME ": empty value after '%c'\n", pfx);
            return 1;
        }

        // Copy value to editable buffer
        for (int j = 0; j < keyLen; j++)
            tmp[j] = key[j];
        key = tmp;

        // Trim trailing whitespace
        keyLen--;
        while (keyLen > 0 && (key[keyLen] == ' ' || key[keyLen] == '\t'))
            keyLen--;
        key[++keyLen] = '\0';

        // Route to env or cmd
        if (pfx == '=') {
            const char* colon = memchr(key, ':', keyLen);
            if (!colon) {
                fprintf(stderr, SHTL_NAME ": no ':' in env directive: %s\n", key);
                return 1;
            }

            val = (char*)(colon + 1);
            valLen = keyLen - (int)(colon + 1 - key);
            keyLen = (int)(colon - key);

            if (!shtl_sendEnvVar(key, keyLen, val, valLen)) {
                fprintf(stderr, "%s: env buffer overflow\n", SHTL_NAME);
                return 1;
            }
        } else {
            if (!shtl_sendCmd(key, keyLen)) {
                fprintf(stderr, "%s: command buffer overflow\n", SHTL_NAME);
                return 1;
            }
        }
    }

    return 0;
}
