PY      ?= python3
CC      ?= gcc
RM      ?= rm -f
MKDIR   ?= mkdir -p
CSTD	?= c99
INC	    ?= inc
CWARN   ?= -Wall -Wextra -Wpedantic -Wno-overlength-strings
BIN     ?= bin/shtl

ENTRY   = src/main.c
SRCS    = \
    src/plugin.c \
    src/protocol.c \
    src/shells.c \
    src/stringbuilder.c \
    src/shelltalk_glue.c

HDRS    = \
    inc/shelltalk/plugin.h \
    inc/shelltalk/protocol.h \
    inc/shelltalk/shells.h \
    inc/shelltalk/shstr.h \
    inc/shelltalk/stringbuilder.h \
    inc/shelltalk/shelltalk_glue.h

CONFIGS = \
    configs/init-bash.sh \
    configs/init-posix.sh \
    configs/init-zsh.sh \
    configs/init-fish.fish \
    configs/init-powershell.ps1 \
    configs/init-cmd.bat

_USR_CFLAGS := $(CFLAGS)
override CFLAGS := -std=$(CSTD) -I$(INC) $(CWARN) $(CFLAGS)

.PHONY: all generate regenerate build clean clear help

all: $(BIN)

build: $(BIN)

generate: inc/shelltalk.h src/shells.c

~embed: src/shells.c
~merge: inc/shelltalk.h

src/shells.c: scripts/gen-shells.c.py $(CONFIGS) configs/shells.c.template
	$(PY) $<

inc/shelltalk.h: scripts/gen-shelltalk.h.py $(SRCS) $(HDRS) configs/shelltalk.h.template
	$(PY) $<

$(BIN): src/main.c inc/shelltalk.h
	@$(MKDIR) bin
	$(CC) -o $@ src/main.c $(CFLAGS)

clean:
	$(RM) $(BIN)

clear: clean

regenerate:
	@touch scripts/gen-shells.c.py scripts/gen-shelltalk.h.py
	@$(MAKE) generate

help:
	@echo "Targets:"
	@echo "  all         Build $(BIN) (default)"
	@echo "  build       Alias for all"
	@echo "  generate    Regenerate amalgamation and shells.c"
	@echo "  regenerate  Touch scripts and regenerate generated files"
	@echo "  clean       Remove $(BIN)"
	@echo "  clear       Alias for clean"
	@echo "  help        Show this help"
