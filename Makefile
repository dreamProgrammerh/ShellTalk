CC = gcc
PY = python3
WFLAGS = -Wall -Wextra -Wpedantic -Werror
CFLAGS = $(WFLAGS)
DCFLAGS = -O0 -g $(WFLAGS)
RCFLAGS = -O3
BIN = bin
OUT = shtl

ENTRY = src/main.c
SRCS =

ifeq ($(OS),Windows_NT)
	SHELL = powershell.exe
	.SHELLFLAGS = -Command
	OUT_EXT = .exe
	C_STD = -std=c99
	MKDIR = mkdir -f
	RM = rm -f
	RMDIR = rm -rf
else
	SHELL = sh
	.SHELLFLAGS = -c
	OUT_EXT =
	C_STD = -std=c99
	MKDIR = mkdir -p
	RM = rm -f
	RMDIR = rm -rf
endif

TARGET = $(BIN)/$(OUT)$(OUT_EXT)

all: $(TARGET)

$(TARGET): generate | $(BIN)
	$(CC) $(C_STD) $(CFLAGS) -o $@ $(SRCS) $(ENTRY)

$(BIN):
	$(MKDIR) $@

generate: src/shelltalk_gen.py
	$(PY) $<

debug: generate | $(BIN)
	$(CC) $(C_STD) $(DCFLAGS) -o $(TARGET) $(SRCS) $(ENTRY)

release: generate | $(BIN)
	$(CC) $(C_STD) $(RCFLAGS) -o $(TARGET) $(SRCS) $(ENTRY)

clean:
	$(RMDIR) $(BIN)

.PHONY: clean generate debug release all
