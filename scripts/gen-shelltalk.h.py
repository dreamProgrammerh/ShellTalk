import re
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import NoReturn

# Dirs
DIR_INPUT = "configs"
DIR_OUTPUT = "inc"
DIR_C = "src"
DIR_H = "inc/shelltalk"

# Files
FILE_INPUT = "shelltalk.h.template"
FILE_OUTPUT = "shelltalk.h"

# Paths
PATH_MAIN_H = "inc/shelltalk/shelltalk_glue.h"
PATH_MAIN_C = "src/shelltalk_glue.c"

# Hint Keywords
HT_REMOVE = "RM"
HT_EXPEND = "EP"
HT_PUT = "PT"

# Hint Sym
HS_START = "/*%"
HS_END = "%*/"
HS_COMMENT_A = "//"
HS_COMMENT_A_END = "\n"
HS_COMMENT_A_BLOCK = False
HS_COMMENT_B = "/*"
HS_COMMENT_B_END = "*/"
HS_COMMENT_B_BLOCK = True

# Template
TM_H_FILE = "h-code"
TM_C_FILE = "c-code"

# Maps
MAP_PATH_ROOTS = [
    ('$c', DIR_C),
    ('$h', DIR_H),
]

MAP_COMMENT = [
    (HS_COMMENT_A, HS_COMMENT_A_END, HS_COMMENT_A_BLOCK),
    (HS_COMMENT_B, HS_COMMENT_B_END, HS_COMMENT_B_BLOCK),
]

# Placeholder
PH_START = "<%"
PH_END = "%>"
PH_TM_RGX = re.compile(
    f"{PH_START}({TM_H_FILE}|{TM_C_FILE}){PH_END}"
)

@dataclass
class WalkFrame:
    content: str
    idx: int
    lastIdx: int

    def max(self) -> int:
        return len(self.content)

    def isEnd(self) -> bool:
        return self.idx >= len(self.content)

    def isThis(self, s: str, start: int | None = None) -> bool:
        if start == None:
            start = self.idx

        if start + len(s) > self.max():
            return False

        return self.content.startswith(s, start)

def _error(msg: str) -> NoReturn:
    print(msg)
    sys.exit(1)

def _substitute(template: str, subs: dict[str, str], rgx: re.Pattern[str]) -> str:
    def repl(m: re.Match[str]) -> str:
        return subs.get(m.group(1), m.group(0))

    return rgx.sub(repl, template)

def _innerPathPass(curDir: Path, pathStr: str) -> Path:
    for root in MAP_PATH_ROOTS:
        if pathStr.startswith(root[0]+'/'):
            return Path(root[1] + '/' + pathStr[len(root[0]):])

    if pathStr.startswith('./'):
        return curDir.joinpath(pathStr)

    return Path(pathStr)

def _fileTitle(name: str) -> str:
    MAX_WIDTH = 64
    l = len(name)
    if l+4 > MAX_WIDTH: return name

    h = MAX_WIDTH // 2
    lh = l // 2

    a = h - lh - 2
    b = MAX_WIDTH - l - a - 2

    return f"{'%' * a} {name} {'%' * b}"

def _findHintContent(f: WalkFrame) -> tuple[int, int]:
    start = f.idx
    end = 0
    theStart = ''
    theEnd = '\n'
    canNest = False
    depth = 0

    for cmt in MAP_COMMENT:
        if f.isThis(cmt[0], f.idx):
            f.idx += len(cmt[0])
            theStart = cmt[0]
            theEnd = cmt[1]
            canNest = cmt[2]
            break

    end = start = f.idx

    while True:
        if f.isEnd():
            break

        if f.isThis(theEnd):
            if depth > 0:
                depth -= 1
                f.idx += len(theEnd)
                continue

            if canNest:
                end = f.idx
                f.idx += len(theEnd)
                break

            f.idx += len(theEnd)
            end = f.idx
            break

        if f.isEnd():
            break

        if canNest and f.isThis(theStart):
            depth += 1
            f.idx += len(theStart)
            continue

        f.idx += 1

    return (start, end)

def _goWalk(mainPath: str) -> str:
    sb: list[str] = []
    stack: list[WalkFrame] = []

    mPath = Path(mainPath)
    mDir = mPath.parent
    if not mPath.exists():
        _error(f'file {mPath.stem} not found')
        return ""

    mContent = mPath.read_text(encoding="utf-8")
    stack.append(WalkFrame(mContent, 0, 0))

    while len(stack) != 0:
        f = stack[-1]

        if f.isEnd():
            if f.lastIdx < f.max():
                sb.append(f.content[f.lastIdx:])
            stack.pop()
            continue

        if not f.isThis(HS_START):
            f.idx += 1
            continue

        if f.lastIdx < f.idx:
            sb.append(f.content[f.lastIdx:f.idx])
        f.lastIdx = f.idx

        f.idx += len(HS_START)

        idx2 = f.idx
        while not f.isThis(HS_END, idx2):
            idx2 += 1

        if idx2 >= f.max():
            _error('unterminated hint placeholder')
            stack.pop()
            continue

        hint = f.content[f.idx:idx2]
        f.idx = idx2 + len(HS_END)

        start, end = _findHintContent(f)
        if start == end and f.isEnd():
            _error('unterminated hint content')
            stack.pop()
            continue

        hintContent = f.content[start:end]
        f.lastIdx = f.idx

        if hint == HT_REMOVE:
            continue

        if hint == HT_PUT:
            sb.append(hintContent)
            continue

        if hint == HT_EXPEND:
            iPath = _innerPathPass(mDir, hintContent.strip())

            if not iPath.exists():
                _error(f'file {iPath.stem} not found')
                continue

            iContent = iPath.read_text(encoding="utf-8")
            stack.append(WalkFrame(iContent, 0, 0))

            sb.append(f'\n/* {_fileTitle(iPath.name)} */\n')
            continue

        _error('unknown hint')
        stack.pop()

    return "".join(sb)

def _generateMergedFiles(hFilePath: str, cFilePath: str, template: str) -> str:
    subs = {
        TM_H_FILE: _goWalk(hFilePath),
        TM_C_FILE: _goWalk(cFilePath),
    }

    return _substitute(template, subs, PH_TM_RGX)

def generateFrom(hFilePath: str, cFilePath: str, inPath: str, outPath: str) -> None:
    ip = Path(inPath)
    if not ip.exists():
        _error("input file dose not exist!")
        return

    content = ip.read_text(encoding="utf-8")
    generated = _generateMergedFiles(hFilePath, cFilePath, content)
    Path(outPath).write_text(generated, encoding="utf-8")

if __name__ == "__main__":
    generateFrom(
        PATH_MAIN_H, PATH_MAIN_C,
        f'{DIR_INPUT}/{FILE_INPUT}',
        f'{DIR_OUTPUT}/{FILE_OUTPUT}'
    )
