PY = python3
UPDATE = touch

ENTRY = src/main.c
SRCS = \
	src/plugin.c \
	src/protocol.c \
	src/shells.c \
	src/shelltalk.c \
	src/stringbuilder.c

HDRS = \
	inc/shelltalk/plugin.h \
	inc/shelltalk/protocol.h \
	inc/shelltalk/shells.h \
	inc/shelltalk/shelltalk.h \
	inc/shelltalk/shstr.h \
	inc/shelltalk/stringbuilder.h

CONFIGS = \
	configs/init-bash.sh \
	configs/init-posix.sh \
	configs/init-zsh.sh \
	configs/init-fish.fish \
	configs/init-powershell.ps1 \
	configs/init-cmd.bat

generate: ~embed ~merge

regenerate:
	@$(UPDATE) scripts/embed_scripts.py
	@$(UPDATE) scripts/merge_files.py
	@$(call generate)

src/shells.c: scripts/embed_scripts.py | $(CONFIGS) configs/shells.c.template
	$(PY) $<

inc/shelltalk.h: scripts/merge_files.py | $(SRCS) $(HDRS) configs/shelltalk.h.template
	$(PY) $<

~embed: src/shells.c
~merge: inc/shelltalk.h

.PHONY: generate regenerate ~embed ~merge
