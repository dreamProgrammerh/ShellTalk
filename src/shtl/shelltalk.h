#ifndef SHELL_TALK_H
#define SHELL_TALK_H

/* ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
    Macros
   ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */

#define SHTL_BASH_COMMENT "#"
#define SHTL_SH_COMMENT "#"
#define SHTL_ZSH_COMMENT "#"
#define SHTL_FISH_COMMENT "#"
#define SHTL_PWSH_COMMENT "#"
#define SHTL_CMD_COMMENT "::"
#define SHTL_CMD_COMMENT_INLINE "&::"
#define SHTL_VALID 1

#include "./shtl_config.h"

#ifndef SHTL_ADD_MARKERS
#  define SHTL_ADD_MARKERS 0
#endif

#if SHTL_USE_DEFAULT

#  ifndef SHTL_NAME
#    define SHTL_NAME "shtl"
#  endif

#  ifndef SHTL_VERSION
#    define SHTL_VERSION "0.1.0"
#  endif

#  ifndef SHTL_GUARD
#    define SHTL_GUARD "_SHELL_TALK_INIT"
#  endif

#  ifndef SHTL_START_MARKER
#    define SHTL_START_MARKER ">>> " SHTL_NAME " " SHTL_VERSION " >>>"
#  endif

#  ifndef SHTL_END_MARKER
#    define SHTL_END_MARKER "<<< " SHTL_NAME " " SHTL_VERSION " <<<"
#  endif

#  ifndef SHTL_LINE_END_MARKER
#    define SHTL_LINE_END_MARKER "<ST>"
#  endif

#  ifndef SHTL_ENV_CODE
#    define SHTL_ENV_CODE 89
#  endif

#  ifndef SHTL_EXE_CODE
#    define SHTL_EXE_CODE 90
#  endif

#  ifndef SHTL_CLEAR_CMD
#    define SHTL_CLEAR_CMD "--clear"
#  endif

#  ifndef SHTL_CLEAR_MSG
#    define SHTL_CLEAR_MSG SHTL_NAME ": shell integration removed"
#  endif

#  ifndef SHTL_INIT_CMD
#    define SHTL_INIT_CMD "--init"
#  endif

#  ifndef SHTL_PLUG_IN_CMD
#    define SHTL_PLUG_IN_CMD "--plug"
#  endif

#  ifndef SHTL_PLUG_OUT_CMD
#    define SHTL_PLUG_OUT_CMD "--unplug"
#  endif

#else

#  ifndef SHTL_NAME
#    error "SHTL_NAME not defined!"
#    undef SHTL_VALID
#  endif

#  ifndef SHTL_VERSION
#    error "SHTL_VERSION not defined!"
#    undef SHTL_VALID
#  endif

#  ifndef SHTL_GUARD
#    error "SHTL_GUARD not defined!"
#    undef SHTL_VALID
#  endif

#  ifndef SHTL_START_MARKER
#    error "SHTL_START_MARKER not defined!"
#    undef SHTL_VALID
#  endif

#  ifndef SHTL_END_MARKER
#    error "SHTL_END_MARKER not defined!"
#    undef SHTL_VALID
#  endif

#  ifndef SHTL_LINE_END_MARKER
#    error "SHTL_LINE_END_MARKER not defined!"
#    undef SHTL_VALID
#  endif

#  ifndef SHTL_ENV_CODE
#    error "SHTL_ENV_CODE not defined!"
#    undef SHTL_VALID
#  endif

#  ifndef SHTL_EXE_CODE
#    error "SHTL_EXE_CODE not defined!"
#    undef SHTL_VALID
#  endif

#  ifndef SHTL_CLEAR_CMD
#    error "SHTL_CLEAR_CMD not defined!"
#    undef SHTL_VALID
#  endif

#  ifndef SHTL_CLEAR_MSG
#    error "SHTL_CLEAR_MSG not defined!"
#    undef SHTL_VALID
#  endif

#  ifndef SHTL_INIT_CMD
#    error "SHTL_INIT_CMD not defined!"
#    undef SHTL_VALID
#  endif

#  ifndef SHTL_PLUG_IN_CMD
#    error "SHTL_PLUG_IN_CMD not defined!"
#    undef SHTL_VALID
#  endif

#  ifndef SHTL_PLUG_OUT_CMD
#    error "SHTL_PLUG_OUT_CMD not defined!"
#    undef SHTL_VALID
#  endif

#  ifndef SHTL_VALID
#    define SHTL_VALID 0
#  endif

#endif

#if SHTL_VALID

/* ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
    Shells InitConfigurations
   ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */

// Shorthands
#if SHTL_ADD_MARKERS
#   define StartMark SHTL_START_MARKER
#   define LineMark SHTL_LINE_END_MARKER
#   define EndMark SHTL_END_MARKER
#   define LineEnd " " Comment LineMark "\n"
#   define CmdInLineEnd " " SHTL_CMD_COMMENT_INLINE LineMark "\n"
#   define InitConfig(S) \
     Comment StartMark LineMark "\n" \
     \
     S \
     \
     Comment EndMark LineMark "\n"

#else
#   define StartMark
#   define LineMark
#   define EndMark
#   define LineEnd "\n"
#   define CmdInLineEnd "\n"
#   define InitConfig(S) S
#endif

#define _Str(x) #x
#define Str(x) _Str(x)

// ============================== Bash ==============================

#define Comment SHTL_BASH_COMMENT
static const char*
  SHELL_TALK_INIT_BASH = InitConfig(
"if [ -z \"${" SHTL_GUARD ":-}\" ]; then" LineEnd
"  " SHTL_GUARD "=1" LineEnd
"  " SHTL_NAME "() {" LineEnd
"    if [ \"$1\" = \"" SHTL_CLEAR_CMD "\" ]; then" LineEnd
"      unset -f " SHTL_NAME "" LineEnd
"      unset " SHTL_GUARD "" LineEnd
"      printf \"" SHTL_CLEAR_MSG "\\n\"" LineEnd
"      return 0" LineEnd
"    fi" LineEnd
"    local _st_stderr" LineEnd
"    _st_stderr=$(command " SHTL_NAME " \"$@\" 2>&1 1>/dev/tty)" LineEnd
"    local _st_code=$?" LineEnd
"    if [ \"$_st_code\" -eq " Str(SHTL_ENV_CODE) " ]; then" LineEnd
"      if [ -n \"$_st_stderr\" ]; then" LineEnd
"        while IFS= read -r _st_line || [ -n \"$_st_line\" ]; do" LineEnd
"          export \"$_st_line\"" LineEnd
"        done <<< \"$_st_stderr\"" LineEnd
"      fi" LineEnd
"      return 0" LineEnd
"    elif [ \"$_st_code\" -eq " Str(SHTL_EXE_CODE) " ]; then" LineEnd
"      if [ -n \"$_st_stderr\" ]; then" LineEnd
"        local _st_cmd=\"\"" LineEnd
"        while IFS= read -r _st_line || [ -n \"$_st_line\" ]; do" LineEnd
"          case \"$_st_line\" in" LineEnd
"            *\\\\)" LineEnd
"              _st_cmd=\"${_st_cmd}${_st_line%\\\\}\"" LineEnd
"              ;;" LineEnd
"            *)" LineEnd
"              _st_cmd=\"${_st_cmd}${_st_line}\"" LineEnd
"              eval \"$_st_cmd\"" LineEnd
"              _st_cmd=\"\"" LineEnd
"              ;;" LineEnd
"          esac" LineEnd
"        done <<< \"$_st_stderr\"" LineEnd
"        if [ -n \"$_st_cmd\" ]; then" LineEnd
"          eval \"$_st_cmd\"" LineEnd
"        fi" LineEnd
"      fi" LineEnd
"      return 0" LineEnd
"    else" LineEnd
"      if [ -n \"$_st_stderr\" ]; then" LineEnd
"        printf '%s\\n' \"$_st_stderr\" >&2" LineEnd
"      fi" LineEnd
"      return \"$_st_code\"" LineEnd
"    fi" LineEnd
"  }" LineEnd
"fi" LineEnd
);

// ============================== Sh ==============================

#undef Comment
#define Comment SHTL_SH_COMMENT
static const char*
  SHELL_TALK_INIT_SH = InitConfig(
"if [ -z \"${" SHTL_GUARD ":-}\" ]; then" LineEnd
"  " SHTL_GUARD "=1" LineEnd
"  " SHTL_NAME "() {" LineEnd
"    if [ \"$1\" = \"" SHTL_CLEAR_CMD "\" ]; then" LineEnd
"      unset -f " SHTL_NAME "" LineEnd
"      unset " SHTL_GUARD "" LineEnd
"      printf \"" SHTL_CLEAR_MSG "\\n\"" LineEnd
"      return 0" LineEnd
"    fi" LineEnd
"    _st_stderr=$(command " SHTL_NAME " \"$@\" 2>&1 1>/dev/tty)" LineEnd
"    _st_code=$?" LineEnd
"    if [ \"$_st_code\" -eq " Str(SHTL_ENV_CODE) " ]; then" LineEnd
"      if [ -n \"$_st_stderr\" ]; then" LineEnd
"        _st_tmp=\"${TMPDIR:-/tmp}/_st_$$\"" LineEnd
"        printf '%s\\n' \"$_st_stderr\" > \"$_st_tmp\"" LineEnd
"        while IFS= read -r _st_line || [ -n \"$_st_line\" ]; do" LineEnd
"          export \"$_st_line\"" LineEnd
"        done < \"$_st_tmp\"" LineEnd
"        rm -f \"$_st_tmp\"" LineEnd
"      fi" LineEnd
"      return 0" LineEnd
"    elif [ \"$_st_code\" -eq " Str(SHTL_EXE_CODE) " ]; then" LineEnd
"      if [ -n \"$_st_stderr\" ]; then" LineEnd
"        _st_tmp=\"${TMPDIR:-/tmp}/_st_$$\"" LineEnd
"        printf '%s\\n' \"$_st_stderr\" > \"$_st_tmp\"" LineEnd
"        _st_cmd=\"\"" LineEnd
"        while IFS= read -r _st_line || [ -n \"$_st_line\" ]; do" LineEnd
"          case \"$_st_line\" in" LineEnd
"            *\\\\)" LineEnd
"              _st_cmd=\"${_st_cmd}${_st_line%\\\\}\"" LineEnd
"              ;;" LineEnd
"            *)" LineEnd
"              _st_cmd=\"${_st_cmd}${_st_line}\"" LineEnd
"              eval \"$_st_cmd\"" LineEnd
"              _st_cmd=\"\"" LineEnd
"              ;;" LineEnd
"          esac" LineEnd
"        done < \"$_st_tmp\"" LineEnd
"        if [ -n \"$_st_cmd\" ]; then" LineEnd
"          eval \"$_st_cmd\"" LineEnd
"        fi" LineEnd
"        rm -f \"$_st_tmp\"" LineEnd
"      fi" LineEnd
"      return 0" LineEnd
"    else" LineEnd
"      if [ -n \"$_st_stderr\" ]; then" LineEnd
"        printf '%s\\n' \"$_st_stderr\" >&2" LineEnd
"      fi" LineEnd
"      return \"$_st_code\"" LineEnd
"    fi" LineEnd
"  }" LineEnd
"fi" LineEnd
);

// ============================== Zsh ==============================

#undef Comment
#define Comment SHTL_ZSH_COMMENT
static const char*
  SHELL_TALK_INIT_ZSH = InitConfig(
"if [ -z \"${" SHTL_GUARD ":-}\" ]; then" LineEnd
"  " SHTL_GUARD "=1" LineEnd
"  " SHTL_NAME "() {" LineEnd
"    if [ \"$1\" = \"" SHTL_CLEAR_CMD "\" ]; then" LineEnd
"      unset -f " SHTL_NAME "" LineEnd
"      unset " SHTL_GUARD "" LineEnd
"      printf \"" SHTL_CLEAR_MSG "\\n\"" LineEnd
"      return 0" LineEnd
"    fi" LineEnd
"    local _st_stderr" LineEnd
"    _st_stderr=$(command " SHTL_NAME " \"$@\" 2>&1 1>/dev/tty)" LineEnd
"    local _st_code=$?" LineEnd
"    if [ \"$_st_code\" -eq " Str(SHTL_ENV_CODE) " ]; then" LineEnd
"      if [ -n \"$_st_stderr\" ]; then" LineEnd
"        while IFS= read -r _st_line || [ -n \"$_st_line\" ]; do" LineEnd
"          export \"$_st_line\"" LineEnd
"        done <<< \"$_st_stderr\"" LineEnd
"      fi" LineEnd
"      return 0" LineEnd
"    elif [ \"$_st_code\" -eq " Str(SHTL_EXE_CODE) " ]; then" LineEnd
"      if [ -n \"$_st_stderr\" ]; then" LineEnd
"        local _st_cmd=\"\"" LineEnd
"        while IFS= read -r _st_line || [ -n \"$_st_line\" ]; do" LineEnd
"          case \"$_st_line\" in" LineEnd
"            *\\\\)" LineEnd
"              _st_cmd=\"${_st_cmd}${_st_line%\\\\}\"" LineEnd
"              ;;" LineEnd
"            *)" LineEnd
"              _st_cmd=\"${_st_cmd}${_st_line}\"" LineEnd
"              eval \"$_st_cmd\"" LineEnd
"              _st_cmd=\"\"" LineEnd
"              ;;" LineEnd
"          esac" LineEnd
"        done <<< \"$_st_stderr\"" LineEnd
"        if [ -n \"$_st_cmd\" ]; then" LineEnd
"          eval \"$_st_cmd\"" LineEnd
"        fi" LineEnd
"      fi" LineEnd
"      return 0" LineEnd
"    else" LineEnd
"      if [ -n \"$_st_stderr\" ]; then" LineEnd
"        printf '%s\\n' \"$_st_stderr\" >&2" LineEnd
"      fi" LineEnd
"      return \"$_st_code\"" LineEnd
"    fi" LineEnd
"  }" LineEnd
"fi" LineEnd
);

// ============================== Fish ==============================

#undef Comment
#define Comment SHTL_FISH_COMMENT
static const char*
  SHELL_TALK_INIT_FISH = InitConfig(
"if not set -q " SHTL_GUARD "" LineEnd
"  set -g " SHTL_GUARD " 1" LineEnd
"  function " SHTL_NAME "" LineEnd
"    if test \"$argv[1]\" = \"" SHTL_CLEAR_CMD "\"" LineEnd
"      functions -e " SHTL_NAME "" LineEnd
"      set -e " SHTL_GUARD "" LineEnd
"      echo \"" SHTL_CLEAR_MSG "\"" LineEnd
"      return 0" LineEnd
"    end" LineEnd
"    set -l _st_stderr (command " SHTL_NAME " $argv 2>&1 >/dev/tty)" LineEnd
"    set -l _st_code $status" LineEnd
"    if test \"$_st_code\" -eq " Str(SHTL_ENV_CODE) "" LineEnd
"      if test -n \"$_st_stderr\"" LineEnd
"        for _st_line in $_st_stderr" LineEnd
"          if test -n \"$_st_line\"" LineEnd
"            set -l _kv (string split -m 1 = \"$_st_line\")" LineEnd
"            if test (count $_kv) -ge 2" LineEnd
"              set -gx \"$_kv[1]\" \"$_kv[2]\"" LineEnd
"            end" LineEnd
"          end" LineEnd
"        end" LineEnd
"      end" LineEnd
"      return 0" LineEnd
"    else if test \"$_st_code\" -eq " Str(SHTL_EXE_CODE) "" LineEnd
"      if test -n \"$_st_stderr\"" LineEnd
"        set -l _st_cmd \"\"" LineEnd
"        for _st_line in $_st_stderr" LineEnd
"          if string match -q '*\\\\' \"$_st_line\"" LineEnd
"            set _st_cmd \"$_st_cmd\"(string replace -r '\\\\$' '' \"$_st_line\")" LineEnd
"          else" LineEnd
"            set _st_cmd \"$_st_cmd\"\"$_st_line\"" LineEnd
"            eval \"$_st_cmd\"" LineEnd
"            set _st_cmd \"\"" LineEnd
"          end" LineEnd
"        end" LineEnd
"        if test -n \"$_st_cmd\"" LineEnd
"          eval \"$_st_cmd\"" LineEnd
"        end" LineEnd
"      end" LineEnd
"      return 0" LineEnd
"    else" LineEnd
"      if test -n \"$_st_stderr\"" LineEnd
"        for _st_line in $_st_stderr" LineEnd
"          printf '%s\\n' \"$_st_line\" >&2" LineEnd
"        end" LineEnd
"      end" LineEnd
"      return $_st_code" LineEnd
"    end" LineEnd
"  end" LineEnd
"end" LineEnd
);

// ============================== PowerShell ==============================

#undef Comment
#define Comment SHTL_PWSH_COMMENT
static const char*
  SHELL_TALK_INIT_PWSH = InitConfig(
"if (-not (Test-Path Variable:" SHTL_GUARD ")) {" LineEnd
"  $" SHTL_GUARD " = $true" LineEnd
"  function " SHTL_NAME " {" LineEnd
"    if ($args.Count -gt 0 -and $args[0] -eq \"" SHTL_CLEAR_CMD "\") {" LineEnd
"      Remove-Item Function:\\" SHTL_NAME " -ErrorAction SilentlyContinue" LineEnd
"      Remove-Item Variable:\\" SHTL_GUARD " -ErrorAction SilentlyContinue" LineEnd
"      Write-Host \"" SHTL_CLEAR_MSG "\"" LineEnd
"      $global:LASTEXITCODE = 0" LineEnd
"      return" LineEnd
"    }" LineEnd
"    $psi = New-Object System.Diagnostics.ProcessStartInfo" LineEnd
"    $psi.FileName = \"" SHTL_NAME "\"" LineEnd
"    $psi.UseShellExecute = $false" LineEnd
"    $psi.RedirectStandardOutput = $true" LineEnd
"    $psi.RedirectStandardError = $true" LineEnd
"    $psi.CreateNoWindow = $true" LineEnd
"    $psi.StandardOutputEncoding = [System.Text.Encoding]::UTF8" LineEnd
"    $psi.StandardErrorEncoding = [System.Text.Encoding]::UTF8" LineEnd
"    if ($psi.PSObject.Properties.Name -contains 'ArgumentList') {" LineEnd
"      foreach ($arg in $args) {" LineEnd
"        $psi.ArgumentList.Add($arg)" LineEnd
"      }" LineEnd
"    } else {" LineEnd
"      $escapedArgs = $args | ForEach-Object {" LineEnd
"        if ($_ -match '[ \"&''<>|]') {" LineEnd
"          '\"' + ($_ -replace '\"', '\\\"') + '\"'" LineEnd
"        } else {" LineEnd
"          $_" LineEnd
"        }" LineEnd
"      }" LineEnd
"      $psi.Arguments = $escapedArgs -join ' '" LineEnd
"    }" LineEnd
"    $process = [System.Diagnostics.Process]::Start($psi)" LineEnd
"    $stdoutLines = [System.Collections.Generic.List[string]]::new()" LineEnd
"    while (-not $process.StandardOutput.EndOfStream) {" LineEnd
"      $line = $process.StandardOutput.ReadLine()" LineEnd
"      [Console]::Out.WriteLine($line)" LineEnd
"      $stdoutLines.Add($line)" LineEnd
"    }" LineEnd
"    $stderr = $process.StandardError.ReadToEnd()" LineEnd
"    $process.WaitForExit()" LineEnd
"    $code = $process.ExitCode" LineEnd
"    if ($code -eq " Str(SHTL_ENV_CODE) ") {" LineEnd
"      if ($stderr) {" LineEnd
"        $lines = $stderr -split \"`r`n\" | ForEach-Object { $_.Trim() }" LineEnd
"        foreach ($line in $lines) {" LineEnd
"          if ($line -eq '') { continue }" LineEnd
"          if ($line -match '^\\s*([^=]+?)\\s*=\\s*(.*)$') {" LineEnd
"            $var = $Matches[1]" LineEnd
"            $val = $Matches[2]" LineEnd
"            Set-Item -Path \"Env:$var\" -Value $val" LineEnd
"            Set-Variable -Name $var -Value $val -Scope Global" LineEnd
"          }" LineEnd
"        }" LineEnd
"      }" LineEnd
"      $global:LASTEXITCODE = 0" LineEnd
"    }" LineEnd
"    elseif ($code -eq " Str(SHTL_EXE_CODE) ") {" LineEnd
"      if ($stderr) {" LineEnd
"        $cmd = $stderr -replace '\\\\\\r?\\n', ' '" LineEnd
"        if ($cmd) {" LineEnd
"          Invoke-Expression $cmd" LineEnd
"        }" LineEnd
"      }" LineEnd
"      $global:LASTEXITCODE = 0" LineEnd
"    }" LineEnd
"    else {" LineEnd
"      if ($stderr) {" LineEnd
"        [Console]::Error.Write($stderr)" LineEnd
"      }" LineEnd
"      $global:LASTEXITCODE = $code" LineEnd
"    }" LineEnd
"  }" LineEnd
"}" LineEnd
);

// ============================== Cmd ==============================

#undef Comment
#define Comment SHTL_CMD_COMMENT
static const char*
  SHELL_TALK_INIT_CMD = InitConfig(
"@echo off" CmdInLineEnd
"set \"_st_tmp=%TEMP%\\_st_%RANDOM%_%TIME:~-5,2%%TIME:~-2%.txt\"" CmdInLineEnd
"setlocal enabledelayedexpansion" CmdInLineEnd
"if /i \"%~1\"==\"" SHTL_CLEAR_CMD "\" (" CmdInLineEnd
"  doskey " SHTL_NAME "=" CmdInLineEnd
"  echo " SHTL_CLEAR_MSG "" CmdInLineEnd
"  exit /b 0" CmdInLineEnd
")" CmdInLineEnd
"" SHTL_NAME ".exe %* 2>\"%_st_tmp%\"" CmdInLineEnd
"set \"_st_code=%errorlevel%\"" CmdInLineEnd
"if \"%_st_code%\"==\"" Str(SHTL_ENV_CODE) "\" (" CmdInLineEnd
"  for /f \"usebackq tokens=1,* delims==\" %%a in (\"%_st_tmp%\") do (" CmdInLineEnd
"    endlocal & set \"%%a=%%b\"" CmdInLineEnd
"  )" CmdInLineEnd
"  del /q \"%_st_tmp%\" 2>nul" CmdInLineEnd
"  exit /b 0" CmdInLineEnd
")" CmdInLineEnd
"if \"%_st_code%\"==\"" Str(SHTL_EXE_CODE) "\" (" CmdInLineEnd
"  for /f \"usebackq delims=\" %%i in (\"%_st_tmp%\") do (" CmdInLineEnd
"    endlocal & %%i" CmdInLineEnd
"  )" CmdInLineEnd
"  del /q \"%_st_tmp%\" 2>nul" CmdInLineEnd
"  exit /b 0" CmdInLineEnd
")" CmdInLineEnd
"type \"%_st_tmp%\" 2>nul" CmdInLineEnd
"set \"_st_exit=%_st_code%\"" CmdInLineEnd
"del /q \"%_st_tmp%\" 2>nul" CmdInLineEnd
"exit /b %_st_exit%" CmdInLineEnd
"endlocal" CmdInLineEnd
);


// some black magic to get rid of unused warnings in header :)
__attribute__((unused))
static inline void __ignore__(void) {
  (void)SHELL_TALK_INIT_SH;
  (void)SHELL_TALK_INIT_BASH;
  (void)SHELL_TALK_INIT_ZSH;
  (void)SHELL_TALK_INIT_FISH;
  (void)SHELL_TALK_INIT_PWSH;
  (void)SHELL_TALK_INIT_CMD;
}

/* ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
    Undef Extra Macros
   ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */

#undef StartMark
#undef LineMark
#undef EndMark
#undef LineEnd
#undef _Str
#undef Str
#undef InitConfig
#undef Comment

/* ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
    Setup lines  (what gets written into each shell's RC file)
   ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */

#define SHTL_SETUP_BASH   "eval \"$(" SHTL_NAME " " SHTL_INIT_CMD " bash)\""
#define SHTL_SETUP_SH     "eval \"$(" SHTL_NAME " " SHTL_INIT_CMD " sh)\""
#define SHTL_SETUP_ZSH    "eval \"$(" SHTL_NAME " " SHTL_INIT_CMD " zsh)\""
#define SHTL_SETUP_FISH   SHTL_NAME " " SHTL_INIT_CMD " fish | source"
#define SHTL_SETUP_PWSH   "Invoke-Expression ((" SHTL_NAME " " SHTL_INIT_CMD " powershell) -join \"`n\")"
/* CMD has no RC file
 *  --setup cmd adds SHTL_NAME-wrapper.cmd next to the executable
 *  with doskey alias registered in AutoRun of current user
 */
#define SHTL_SETUP_CMD    "@echo off\ndoskey " SHTL_NAME "=call \"%.*s\" $*\n"
/* Include this in `SHTL_NAME_macro.cmd` file
 *  next to wrapper and executable files, also you need to add it to registry like this:
 *
 * ```cmd
 * reg add "HKCU\Software\Microsoft\Command Processor" /v AutoRun /t REG_EXPAND_SZ /d "C:\path\to\shtl\bin\shtl-macro.cmd" /f
 * ```
 *
 * Note:
 * > Use HKCU for current user only, or HKLM for all users (requires admin)
 * > The /d value must be the full absolute path to your macro file.
 */

#include "./shtl.h"
#ifdef SHTL_IMPLEMENTATION
#  include "./shtl.c"
#endif

#endif // SHTL_VALID
#endif // SHELL_TALK_H
