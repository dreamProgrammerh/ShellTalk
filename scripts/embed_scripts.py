import re

# Dirs
DIR_INPUT = "configs"
DIR_OUTPUT = "src"

# Files
FILE_BASH = "init-bash.sh"
FILE_SH = "init-posix.sh"
FILE_ZSH = "init-zsh.sh"
FILE_FISH = "init-fish.fish"
FILE_PWSH = "init-powershell.ps1"
FILE_CMD = "init-cmd.bat"
FILE_INPUT = "shells.c.template"
FILE_OUTPUT = "shells.c"

# Template placeholders
TM_BASH = "bash-script"
TM_SH = "sh-script"
TM_ZSH = "zsh-script"
TM_FISH = "fish-script"
TM_PWSH = "pwsh-script"
TM_CMD = "cmd-script"

# Config placeholders
CF_NAME = "name"
CF_UNIQUE = "unique"
CF_CODE = "code"
CF_PROGRAM = "program"
CF_START_FLAG = "start-flag"
CF_END_FLAG = "end-flag"
CF_END_MSG = "end-msg"

# Macros
MC_NAME = "SHTL_NAME"
MC_UNIQUE = "SHTL_UNIQUE"
MC_CODE = "SHTL_CODE"
MC_PROGRAM = "SHTL_PROGRAM"
MC_START_FLAG = "SHTL_FLAG_START"
MC_END_FLAG = "SHTL_FLAG_END"
MC_END_MSG = "SHTL_END_MSG"
MC_LINE_END = "LineEnd"
MC_INLINE_LINE_END = "CmdInlineEnd"
MC_FUNC_WRAPPER = "InitConfig"
MC_FUNC_TO_STR = "ToString"

# Patterns
PAT_STR = '" {} "'
PAT_NON_STR = f'" {MC_FUNC_TO_STR}({{}}) "'
PAT_LINE = '"{}" {}\n'
PAT_CONFIG = f'{MC_FUNC_WRAPPER}(\n{{}})'

# Mapping
MAP_TEMPLATES = [
    (TM_BASH, FILE_BASH),
    (TM_SH, FILE_SH),
    (TM_ZSH, FILE_ZSH),
    (TM_FISH, FILE_FISH),
    (TM_PWSH, FILE_PWSH),
    (TM_CMD, FILE_CMD),
]
MAP_CONFIGS = [
    (CF_NAME, MC_NAME, PAT_STR),
    (CF_UNIQUE, MC_UNIQUE, PAT_STR),
    (CF_CODE, MC_CODE, PAT_NON_STR),
    (CF_PROGRAM, MC_PROGRAM, PAT_STR),
    (CF_START_FLAG, MC_START_FLAG, PAT_STR),
    (CF_END_FLAG, MC_END_FLAG, PAT_STR),
    (CF_END_MSG, MC_END_MSG, PAT_STR),
]
MAP_COMMENTS = {
    TM_BASH: "#",
    TM_SH: "#",
    TM_ZSH: "#",
    TM_FISH: "#",
    TM_PWSH: "#",
    TM_CMD: "::",
}

# Placeholder
PH_START = "<%"
PH_END = "%>"
PH_CF_RGX = re.compile(
    f"{PH_START}({'|'.join(x[0] for x in MAP_CONFIGS)}){PH_END}"
)
PH_TM_RGX = re.compile(
    f"{PH_START}({'|'.join(x[0] for x in MAP_TEMPLATES)}){PH_END}"
)

# Inline-comment regex per shell kind.  `#` for most shells, `::` for cmd.
# Lookbehind requires whitespace or `&` before the comment marker so shell
# syntax like ${var#pattern} is not mistaken for a comment.
PH_INLINE_COMMENT_RGX = {
    kind: re.compile(rf"(?<=[ \t&]){re.escape(cmt)}.*$")
    for kind, cmt in MAP_COMMENTS.items()
}

def _substitute(template: str, subs: dict[str, str], rgx: re.Pattern[str]) -> str:
    def repl(m: re.Match[str]) -> str:
        return subs.get(m.group(1), m.group(0))
    return rgx.sub(repl, template)

def _escapeSafe(template: str) -> str:
    return (
        template
            .replace('\\', '\\\\')
            .replace('"', '\\"')
    )

def _generateClangStringFrom(path: str, kind: str) -> str:
    sb: list[str] = []
    subs: dict[str, str] = {}

    for cfg, macro, pat in MAP_CONFIGS:
        subs[cfg] = pat.format(macro)

    cmt = MAP_COMMENTS[kind]
    line_end = MC_INLINE_LINE_END if kind == TM_CMD else MC_LINE_END
    inline_rgx = PH_INLINE_COMMENT_RGX[kind]

    with open(path, "r") as f:
        for line in f:
            line = line.rstrip()
            stripped = line.lstrip()

            if not stripped or stripped.startswith(cmt):
                continue

            # Strip inline comments. Shell syntax like ${var#pattern} keeps its `#` because
            #  it is not preceded by whitespace or &.
            line = inline_rgx.sub("", line).rstrip()
            if not line:
                continue

            line = _escapeSafe(line)
            if PH_START in line:
                line = _substitute(line, subs, PH_CF_RGX)

            sb.append(PAT_LINE.format(line, line_end))

    return "".join(sb)

def _generateTemplate(template: str) -> str:
    map: dict[str, str] = {}

    for tmpl, file in MAP_TEMPLATES:
        map[tmpl] = PAT_CONFIG.format(
            _generateClangStringFrom(
                f"{DIR_INPUT}/{file}",
                tmpl,
            )
        )

    return _substitute(template, map, PH_TM_RGX)

def generateResultFrom(pathIn: str, pathOut: str) -> None:
    output: str
    with open(pathIn, "r") as f:
        output = _generateTemplate(f.read())

    with open(pathOut, "w") as f:
        f.write(output)

if __name__ == "__main__":
    generateResultFrom(
        f"{DIR_INPUT}/{FILE_INPUT}",
        f"{DIR_OUTPUT}/{FILE_OUTPUT}",
    )
