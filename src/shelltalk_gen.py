CONFIG_FOLDER = "./configs"
SRC_FOLDER = "./src"

BASH_CONFIG_FILE = "init-bash.sh"
SH_CONFIG_FILE = "init-posix.sh"
ZSH_CONFIG_FILE = "init-zsh.sh"
FISH_CONFIG_FILE = "init-fish.fish"
PWSH_CONFIG_FILE = "init-powershell.ps1"
CMD_CONFIG_FILE = "init-cmd.bat"
CONFIG_NAME = "_ST_name"
CONFIG_GUARD = "_ST_guard"
CONFIG_ENV_CODE = "$_ST_env_code"
CONFIG_EXE_CODE = "$_ST_exe_code"
CONFIG_CLEAR = "_ST_clear"
CONFIG_CLEAR_MSG = "_ST_clear_msg"

TEMPLATE_INPUT = "shelltalk.h.template"
TEMPLATE_OUTPUT = "shelltalk.h"
TEMPLATE_REPLACEMENT = "REP"
TEMPLATE_BASH_VAR = "SHELL_TALK_INIT_BASH"
TEMPLATE_SH_VAR = "SHELL_TALK_INIT_SH"
TEMPLATE_ZSH_VAR = "SHELL_TALK_INIT_ZSH"
TEMPLATE_FISH_VAR = "SHELL_TALK_INIT_FISH"
TEMPLATE_PWSH_VAR = "SHELL_TALK_INIT_PWSH"
TEMPLATE_CMD_VAR = "SHELL_TALK_INIT_CMD"

# var = ... ;
TEMPLATE_VAR_VALUE_START = "="
TEMPLATE_VAR_VALUE_END = ";"
TEMPLATE_NAME_MACRO = "SHTL_NAME"
TEMPLATE_GUARD_MACRO = "SHTL_GUARD"
TEMPLATE_ENV_CODE_MACRO = "SHTL_ENV_CODE"
TEMPLATE_EXE_CODE_MACRO = "SHTL_EXE_CODE"
TEMPLATE_CLEAR_CMD_MACRO = "SHTL_CLEAR_CMD"
TEMPLATE_CLEAR_MSG_MACRO = "SHTL_CLEAR_MSG"
TEMPLATE_LINE_END_MACRO = "LineEnd"
TEMPLATE_CMD_INLINE_END_MACRO = "CmdInLineEnd"

TEMPLATE_CONFIG_WRAPPER_FUNCTION = "InitConfig"

TEMPLATE_VARS: dict[str, str] = {
    TEMPLATE_BASH_VAR: BASH_CONFIG_FILE,
    TEMPLATE_SH_VAR: SH_CONFIG_FILE,
    TEMPLATE_ZSH_VAR: ZSH_CONFIG_FILE,
    TEMPLATE_FISH_VAR: FISH_CONFIG_FILE,
    TEMPLATE_PWSH_VAR: PWSH_CONFIG_FILE,
    TEMPLATE_CMD_VAR: CMD_CONFIG_FILE,
}


def replace_template_vars(template: str) -> str:
    MACRO_PLACE_PATTERN = '" %s "'
    MACRO_PLACE_NON_STR_PATTERN = '" Str(%s) "'
    return ( # Replace chars need to escaped first then longest to shortest
        template
            .replace('\\', '\\\\')
            .replace('"', '\\"')
            .replace(CONFIG_ENV_CODE, MACRO_PLACE_NON_STR_PATTERN % TEMPLATE_ENV_CODE_MACRO)
            .replace(CONFIG_EXE_CODE, MACRO_PLACE_NON_STR_PATTERN % TEMPLATE_EXE_CODE_MACRO)
            .replace(CONFIG_CLEAR_MSG, MACRO_PLACE_PATTERN % TEMPLATE_CLEAR_MSG_MACRO)
            .replace(CONFIG_GUARD, MACRO_PLACE_PATTERN % TEMPLATE_GUARD_MACRO)
            .replace(CONFIG_CLEAR, MACRO_PLACE_PATTERN % TEMPLATE_CLEAR_CMD_MACRO)
            .replace(CONFIG_NAME, MACRO_PLACE_PATTERN % TEMPLATE_NAME_MACRO)
    )


def generate_c_string_from_template(path: str, isCmd: bool) -> str:
    sb: list[str] = []
    f = open(path, "r")

    for line in f.readlines():
        line = line.rstrip()
        sb.append('"%s" %s\n' % (
            replace_template_vars(line),
            TEMPLATE_LINE_END_MACRO
                if not isCmd or len(line.strip()) == 0
                else TEMPLATE_CMD_INLINE_END_MACRO,
            )
        )

    f.close()
    return "".join(sb)

def parse_and_put_config(code: str) -> str:
    sb: list[str] = []
    L = len(code)
    i = 0

    while i < L:
        for var, value in TEMPLATE_VARS.items():
            if not code.startswith(var, i):
                continue
            i += len(var)

            sb.append(var)

            # skip whitespaces
            j = i
            while j < L and code[j].isspace():
                j += 1

            if j >= L:
                i = j
                break

            # check if it marked as replacement, if not skip
            if not code.startswith(TEMPLATE_REPLACEMENT, j):
                continue
            i = j + len(TEMPLATE_REPLACEMENT)

            while i < L and code[i] != TEMPLATE_VAR_VALUE_START:
                sb.append(code[i])
                i += 1

            if i >= L:
                break
            i += 1

            while i < L and code[i] != TEMPLATE_VAR_VALUE_END:
                i += 1

            if code[i] != TEMPLATE_VAR_VALUE_END:
                break

            sb.append("= %s(\n%s);" % (
                TEMPLATE_CONFIG_WRAPPER_FUNCTION,
                generate_c_string_from_template(
                    "%s/%s" % (CONFIG_FOLDER, value),
                    var == TEMPLATE_CMD_VAR
                ),
            ))

            i += 1 # skip TEMPLATE_VAR_VALUE_END
            break

        sb.append(code[i])
        i += 1

    return "".join(sb)


def generate_from_template(pathIn: str, pathOut: str) -> None:
    output: str
    with open(pathIn, "r") as f:
        output = parse_and_put_config(f.read())

    with open(pathOut, "w") as f:
        f.write(output)


if __name__ == "__main__":
    generate_from_template(
        "%s/%s" % (CONFIG_FOLDER, TEMPLATE_INPUT),
        "%s/shtl/%s" % (SRC_FOLDER, TEMPLATE_OUTPUT),
    )
