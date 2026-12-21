/*%RM%*/#include "shelltalk/shells.h"
/*%RM%*/#include "shelltalk/protocol.h"
/*%RM%*/
/*%RM%*/#if !SHELLTALK_PROTOCOL_H
/*%RM%*/#  error "shells.c: require protocol.h for SHTC_RETURN"
/*%RM%*/#endif
/*%RM%*/
#define SHTL_CODE SHTC_RETURN

/* ============================================================ *
 * Shells InitConfigurations                                    *
 * ============================================================ */

// Shorthands
#if SHTL_ADD_MARKERS
#  define LineEnd " " Comment SHTL_MARKER "\n"
#  define CmdInlineEnd " " SHTL_COMMENT_CMD_INLINE SHTL_MARKER "\n"
#  define InitConfig(S) S
#else
#  define LineEnd "\n"
#  define CmdInlineEnd "\n"
#  define InitConfig(S) S
#endif

#define _ToString(x) #x
#define ToString(x) _ToString(x)

/* ============================== Bash ============================== */
#define Comment SHTL_COMMENT_BASH
const char* g_startScriptBash = InitConfig(
"if [ -z \"${_" SHTL_UNIQUE "_guard:-}\" ]; then" LineEnd
"  _" SHTL_UNIQUE "_guard=1" LineEnd
"  " SHTL_NAME "() {" LineEnd
"    if [ \"$1\" = \"" SHTL_FLAG_END "\" ]; then" LineEnd
"      unset -f " SHTL_NAME "" LineEnd
"      unset _" SHTL_UNIQUE "_guard" LineEnd
"      printf '%s\\n' " SHTL_END_MSG "" LineEnd
"      return 0" LineEnd
"    fi" LineEnd
"    local _st_stderr" LineEnd
"    _st_stderr=$(command \"" SHTL_PROGRAM "\" \"$@\" 2>&1 1>/dev/tty)" LineEnd
"    local _st_code=$?" LineEnd
"    if [ \"$_st_code\" -ne " ToString(SHTL_CODE) " ]; then" LineEnd
"      if [ -n \"$_st_stderr\" ]; then" LineEnd
"        printf '%s\\n' \"$_st_stderr\" >&2" LineEnd
"      fi" LineEnd
"      return \"$_st_code\"" LineEnd
"    fi" LineEnd
"    [ -z \"$_st_stderr\" ] && return 0" LineEnd
"    local _st_line _st_op _st_payload _st_t _st_r _st_c _st_m" LineEnd
"    while IFS= read -r _st_line || [ -n \"$_st_line\" ]; do" LineEnd
"      [ -n \"$_st_line\" ] || continue" LineEnd
"      [ \"${#_st_line}\" -ge 3 ] || continue" LineEnd
"      [ \"${_st_line:2:1}\" = \"|\" ] || continue" LineEnd
"      _st_op=\"${_st_line:0:2}\"" LineEnd
"      _st_payload=\"${_st_line:3}\"" LineEnd
"      case \"$_st_op\" in" LineEnd
"        00)" LineEnd
"          continue ;;" LineEnd
"        01)" LineEnd
"          unset -f " SHTL_NAME "" LineEnd
"          unset _" SHTL_UNIQUE "_guard" LineEnd
"          printf '%s\\n' " SHTL_END_MSG "" LineEnd
"          return 0 ;;" LineEnd
"        02)" LineEnd
"          unset _" SHTL_UNIQUE "_guard" LineEnd
"          eval \"$(command " SHTL_NAME " " SHTL_FLAG_START "bash)\"" LineEnd
"          return 0 ;;" LineEnd
"        *) ;;" LineEnd
"      esac" LineEnd
"      [ -z \"$_st_payload\" ] && continue" LineEnd
"      case \"$_st_op\" in" LineEnd
"        10)" LineEnd
"          case \"$_st_payload\" in" LineEnd
"            *=*) export \"$_st_payload\" ;;" LineEnd
"          esac ;;" LineEnd
"        11)" LineEnd
"          unset \"$_st_payload\" ;;" LineEnd
"        12)" LineEnd
"          export PATH=\"$PATH:$_st_payload\" ;;" LineEnd
"        13)" LineEnd
"          export PATH=\"$_st_payload:$PATH\" ;;" LineEnd
"        14)" LineEnd
"          _st_var=\"${_st_payload%%:*}\"" LineEnd
"          _st_file=\"${_st_payload#*:}\"" LineEnd
"          [ -n \"$_st_var\" ] && [ -n \"$_st_file\" ] && printf '%s\\n' \"${!_st_var}\" > \"$_st_file\" ;;" LineEnd
"        15)" LineEnd
"          [ -f \"$_st_payload\" ] && {" LineEnd
"            set -a" LineEnd
"            . \"$_st_payload\"" LineEnd
"            set +a" LineEnd
"          } ;;" LineEnd
"        20)" LineEnd
"          eval \"$_st_payload\" ;;" LineEnd
"        21)" LineEnd
"          cd \"$_st_payload\" ;;" LineEnd
"        22)" LineEnd
"          mkdir -p \"$_st_payload\" ;;" LineEnd
"        23)" LineEnd
"          rmdir \"$_st_payload\" ;;" LineEnd
"        24)" LineEnd
"          : > \"$_st_payload\" ;;" LineEnd
"        25)" LineEnd
"          rm -f \"$_st_payload\" ;;" LineEnd
"        26)" LineEnd
"          eval \"cp -- $_st_payload\" ;;" LineEnd
"        27)" LineEnd
"          eval \"mv -- $_st_payload\" ;;" LineEnd
"        30)" LineEnd
"          printf '%s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        31)" LineEnd
"          _st_t=\"${_st_payload%%:*}\"" LineEnd
"          _st_r=\"${_st_payload#*:}\"" LineEnd
"          _st_c=\"${_st_r##*:}\"" LineEnd
"          _st_m=\"${_st_r%:*}\"" LineEnd
"          printf '%s: %s (code %s)\\n' \"$_st_t\" \"$_st_m\" \"$_st_c\" >&2 ;;" LineEnd
"        32)" LineEnd
"          printf 'warning: %s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        33)" LineEnd
"          printf 'info: %s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        34)" LineEnd
"          printf 'success: %s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        *) ;;" LineEnd
"      esac" LineEnd
"    done <<< \"$_st_stderr\"" LineEnd
"  }" LineEnd
"fi" LineEnd
);

/* ============================== Sh ============================== */
#undef Comment
#define Comment SHTL_COMMENT_SH
const char* g_startScriptSh = InitConfig(
"if [ -z \"${_" SHTL_UNIQUE "_guard:-}\" ]; then" LineEnd
"  _" SHTL_UNIQUE "_guard=1" LineEnd
"  " SHTL_NAME "() {" LineEnd
"    if [ \"$1\" = \"" SHTL_FLAG_END "\" ]; then" LineEnd
"      unset -f " SHTL_NAME "" LineEnd
"      unset _" SHTL_UNIQUE "_guard" LineEnd
"      printf '%s\\n' " SHTL_END_MSG "" LineEnd
"      return 0" LineEnd
"    fi" LineEnd
"    local _st_stderr" LineEnd
"    _st_stderr=$(command \"" SHTL_PROGRAM "\" \"$@\" 2>&1 1>/dev/tty)" LineEnd
"    local _st_code=$?" LineEnd
"    if [ \"$_st_code\" -ne " ToString(SHTL_CODE) " ]; then" LineEnd
"      if [ -n \"$_st_stderr\" ]; then" LineEnd
"        printf '%s\\n' \"$_st_stderr\" >&2" LineEnd
"      fi" LineEnd
"      return \"$_st_code\"" LineEnd
"    fi" LineEnd
"    [ -z \"$_st_stderr\" ] && return 0" LineEnd
"    local _st_line _st_op _st_payload _st_t _st_r _st_c _st_m" LineEnd
"    while IFS= read -r _st_line || [ -n \"$_st_line\" ]; do" LineEnd
"      [ -n \"$_st_line\" ] || continue" LineEnd
"      [ \"${#_st_line}\" -ge 3 ] || continue" LineEnd
"      [ \"${_st_line:2:1}\" = \"|\" ] || continue" LineEnd
"      _st_op=\"${_st_line:0:2}\"" LineEnd
"      _st_payload=\"${_st_line:3}\"" LineEnd
"      case \"$_st_op\" in" LineEnd
"        00)" LineEnd
"          continue ;;" LineEnd
"        01)" LineEnd
"          unset -f " SHTL_NAME "" LineEnd
"          unset _" SHTL_UNIQUE "_guard" LineEnd
"          printf '%s\\n' " SHTL_END_MSG "" LineEnd
"          return 0 ;;" LineEnd
"        02)" LineEnd
"          unset _" SHTL_UNIQUE "_guard" LineEnd
"          eval \"$(command " SHTL_NAME " " SHTL_FLAG_START "sh)\"" LineEnd
"          return 0 ;;" LineEnd
"        *) ;;" LineEnd
"      esac" LineEnd
"      [ -z \"$_st_payload\" ] && continue" LineEnd
"      case \"$_st_op\" in" LineEnd
"        10)" LineEnd
"          case \"$_st_payload\" in" LineEnd
"            *=*) export \"$_st_payload\" ;;" LineEnd
"          esac ;;" LineEnd
"        11)" LineEnd
"          unset \"$_st_payload\" ;;" LineEnd
"        12)" LineEnd
"          export PATH=\"$PATH:$_st_payload\" ;;" LineEnd
"        13)" LineEnd
"          export PATH=\"$_st_payload:$PATH\" ;;" LineEnd
"        14)" LineEnd
"          _st_var=\"${_st_payload%%:*}\"" LineEnd
"          _st_file=\"${_st_payload#*:}\"" LineEnd
"          [ -n \"$_st_var\" ] && [ -n \"$_st_file\" ] && printf '%s\\n' \"${!_st_var}\" > \"$_st_file\" ;;" LineEnd
"        15)" LineEnd
"          [ -f \"$_st_payload\" ] && {" LineEnd
"            set -a" LineEnd
"            . \"$_st_payload\"" LineEnd
"            set +a" LineEnd
"          } ;;" LineEnd
"        20)" LineEnd
"          eval \"$_st_payload\" ;;" LineEnd
"        21)" LineEnd
"          cd \"$_st_payload\" ;;" LineEnd
"        22)" LineEnd
"          mkdir -p \"$_st_payload\" ;;" LineEnd
"        23)" LineEnd
"          rmdir \"$_st_payload\" ;;" LineEnd
"        24)" LineEnd
"          : > \"$_st_payload\" ;;" LineEnd
"        25)" LineEnd
"          rm -f \"$_st_payload\" ;;" LineEnd
"        26)" LineEnd
"          eval \"cp -- $_st_payload\" ;;" LineEnd
"        27)" LineEnd
"          eval \"mv -- $_st_payload\" ;;" LineEnd
"        30)" LineEnd
"          printf '%s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        31)" LineEnd
"          _st_t=\"${_st_payload%%:*}\"" LineEnd
"          _st_r=\"${_st_payload#*:}\"" LineEnd
"          _st_c=\"${_st_r##*:}\"" LineEnd
"          _st_m=\"${_st_r%:*}\"" LineEnd
"          printf '%s: %s (code %s)\\n' \"$_st_t\" \"$_st_m\" \"$_st_c\" >&2 ;;" LineEnd
"        32)" LineEnd
"          printf 'warning: %s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        33)" LineEnd
"          printf 'info: %s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        34)" LineEnd
"          printf 'success: %s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        *) ;;" LineEnd
"      esac" LineEnd
"    done <<< \"$_st_stderr\"" LineEnd
"  }" LineEnd
"fi" LineEnd
);

/* ============================== Zsh ============================== */
#undef Comment
#define Comment SHTL_COMMENT_ZSH
const char* g_startScriptZsh = InitConfig(
"if [ -z \"${_" SHTL_UNIQUE "_guard:-}\" ]; then" LineEnd
"  _" SHTL_UNIQUE "_guard=1" LineEnd
"  " SHTL_NAME "() {" LineEnd
"    if [ \"$1\" = \"" SHTL_FLAG_END "\" ]; then" LineEnd
"      unset -f " SHTL_NAME "" LineEnd
"      unset _" SHTL_UNIQUE "_guard" LineEnd
"      printf '%s\\n' " SHTL_END_MSG "" LineEnd
"      return 0" LineEnd
"    fi" LineEnd
"    local _st_stderr" LineEnd
"    _st_stderr=$(command \"" SHTL_PROGRAM "\" \"$@\" 2>&1 1>/dev/tty)" LineEnd
"    local _st_code=$?" LineEnd
"    if [ \"$_st_code\" -ne " ToString(SHTL_CODE) " ]; then" LineEnd
"      if [ -n \"$_st_stderr\" ]; then" LineEnd
"        printf '%s\\n' \"$_st_stderr\" >&2" LineEnd
"      fi" LineEnd
"      return \"$_st_code\"" LineEnd
"    fi" LineEnd
"    [ -z \"$_st_stderr\" ] && return 0" LineEnd
"    local _st_line _st_op _st_payload _st_t _st_r _st_c _st_m" LineEnd
"    while IFS= read -r _st_line || [ -n \"$_st_line\" ]; do" LineEnd
"      [ -n \"$_st_line\" ] || continue" LineEnd
"      [ \"${#_st_line}\" -ge 3 ] || continue" LineEnd
"      [ \"${_st_line:2:1}\" = \"|\" ] || continue" LineEnd
"      _st_op=\"${_st_line:0:2}\"" LineEnd
"      _st_payload=\"${_st_line:3}\"" LineEnd
"      case \"$_st_op\" in" LineEnd
"        00)" LineEnd
"          continue ;;" LineEnd
"        01)" LineEnd
"          unset -f " SHTL_NAME "" LineEnd
"          unset _" SHTL_UNIQUE "_guard" LineEnd
"          printf '%s\\n' " SHTL_END_MSG "" LineEnd
"          return 0 ;;" LineEnd
"        02)" LineEnd
"          unset _" SHTL_UNIQUE "_guard" LineEnd
"          eval \"$(command " SHTL_NAME " " SHTL_FLAG_START "zsh)\"" LineEnd
"          return 0 ;;" LineEnd
"        *) ;;" LineEnd
"      esac" LineEnd
"      [ -z \"$_st_payload\" ] && continue" LineEnd
"      case \"$_st_op\" in" LineEnd
"        10)" LineEnd
"          case \"$_st_payload\" in" LineEnd
"            *=*) export \"$_st_payload\" ;;" LineEnd
"          esac ;;" LineEnd
"        11)" LineEnd
"          unset \"$_st_payload\" ;;" LineEnd
"        12)" LineEnd
"          export PATH=\"$PATH:$_st_payload\" ;;" LineEnd
"        13)" LineEnd
"          export PATH=\"$_st_payload:$PATH\" ;;" LineEnd
"        14)" LineEnd
"          _st_var=\"${_st_payload%%:*}\"" LineEnd
"          _st_file=\"${_st_payload#*:}\"" LineEnd
"          [ -n \"$_st_var\" ] && [ -n \"$_st_file\" ] && printf '%s\\n' \"${!_st_var}\" > \"$_st_file\" ;;" LineEnd
"        15)" LineEnd
"          [ -f \"$_st_payload\" ] && {" LineEnd
"            set -a" LineEnd
"            . \"$_st_payload\"" LineEnd
"            set +a" LineEnd
"          } ;;" LineEnd
"        20)" LineEnd
"          eval \"$_st_payload\" ;;" LineEnd
"        21)" LineEnd
"          cd \"$_st_payload\" ;;" LineEnd
"        22)" LineEnd
"          mkdir -p \"$_st_payload\" ;;" LineEnd
"        23)" LineEnd
"          rmdir \"$_st_payload\" ;;" LineEnd
"        24)" LineEnd
"          : > \"$_st_payload\" ;;" LineEnd
"        25)" LineEnd
"          rm -f \"$_st_payload\" ;;" LineEnd
"        26)" LineEnd
"          eval \"cp -- $_st_payload\" ;;" LineEnd
"        27)" LineEnd
"          eval \"mv -- $_st_payload\" ;;" LineEnd
"        30)" LineEnd
"          printf '%s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        31)" LineEnd
"          _st_t=\"${_st_payload%%:*}\"" LineEnd
"          _st_r=\"${_st_payload#*:}\"" LineEnd
"          _st_c=\"${_st_r##*:}\"" LineEnd
"          _st_m=\"${_st_r%:*}\"" LineEnd
"          printf '%s: %s (code %s)\\n' \"$_st_t\" \"$_st_m\" \"$_st_c\" >&2 ;;" LineEnd
"        32)" LineEnd
"          printf 'warning: %s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        33)" LineEnd
"          printf 'info: %s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        34)" LineEnd
"          printf 'success: %s\\n' \"$_st_payload\" >&2 ;;" LineEnd
"        *) ;;" LineEnd
"      esac" LineEnd
"    done <<< \"$_st_stderr\"" LineEnd
"  }" LineEnd
"fi" LineEnd
);

/* ============================== Fish ============================== */
#undef Comment
#define Comment SHTL_COMMENT_FISH
const char* g_startScriptFish = InitConfig(
"if not set -q _" SHTL_UNIQUE "_guard" LineEnd
"  set -g _" SHTL_UNIQUE "_guard 1" LineEnd
"  function " SHTL_NAME "" LineEnd
"    if test \"$argv[1]\" = \"" SHTL_FLAG_END "\"" LineEnd
"      functions -e " SHTL_NAME "" LineEnd
"      set -e _" SHTL_UNIQUE "_guard" LineEnd
"      echo " SHTL_END_MSG "" LineEnd
"      return 0" LineEnd
"    end" LineEnd
"    set -l _st_stderr (command \"" SHTL_PROGRAM "\" $argv 2>&1 >/dev/tty)" LineEnd
"    set -l _st_code $status" LineEnd
"    if test \"$_st_code\" -ne " ToString(SHTL_CODE) "" LineEnd
"      if test -n \"$_st_stderr\"" LineEnd
"        printf '%s\\n' \"$_st_stderr\" >&2" LineEnd
"      end" LineEnd
"      return $_st_code" LineEnd
"    end" LineEnd
"    if test -z \"$_st_stderr\"" LineEnd
"      return 0" LineEnd
"    end" LineEnd
"    for _st_line in $_st_stderr" LineEnd
"      if test -z \"$_st_line\"" LineEnd
"        continue" LineEnd
"      end" LineEnd
"      if test (string length \"$_st_line\") -lt 3" LineEnd
"        continue" LineEnd
"      end" LineEnd
"      if test (string sub -s 3 -l 1 \"$_st_line\") != \"|\"" LineEnd
"        continue" LineEnd
"      end" LineEnd
"      set -l _st_op (string sub -s 1 -l 2 \"$_st_line\")" LineEnd
"      set -l _st_payload (string sub -s 4 \"$_st_line\")" LineEnd
"      switch \"$_st_op\"" LineEnd
"        case 00" LineEnd
"          continue" LineEnd
"        case 01" LineEnd
"          functions -e " SHTL_NAME "" LineEnd
"          set -e _" SHTL_UNIQUE "_guard" LineEnd
"          echo " SHTL_END_MSG "" LineEnd
"          return 0" LineEnd
"        case 02" LineEnd
"          set -e _" SHTL_UNIQUE "_guard" LineEnd
"          eval (command " SHTL_NAME " " SHTL_FLAG_START "fish)" LineEnd
"          return 0" LineEnd
"      end" LineEnd
"      if test -z \"$_st_payload\"" LineEnd
"        continue" LineEnd
"      end" LineEnd
"      switch \"$_st_op\"" LineEnd
"        case 10" LineEnd
"          set -l _kv (string split -m 1 = \"$_st_payload\")" LineEnd
"          if test (count $_kv) -ge 2" LineEnd
"            set -gx \"$_kv[1]\" \"$_kv[2]\"" LineEnd
"          end" LineEnd
"        case 11" LineEnd
"          set -e \"$_st_payload\"" LineEnd
"        case 12" LineEnd
"          set -gx PATH \"$PATH:$_st_payload\"" LineEnd
"        case 13" LineEnd
"          set -gx PATH \"$_st_payload:$PATH\"" LineEnd
"        case 14" LineEnd
"          set -l _kv (string split -m 1 : \"$_st_payload\")" LineEnd
"          set -l _st_var \"$_kv[1]\"" LineEnd
"          set -l _st_file \"$_kv[2]\"" LineEnd
"          if test -n \"$_st_var\" -a -n \"$_st_file\"" LineEnd
"            eval \"printf '%s\\n' \\$$_st_var > \\\"$_st_file\\\"\"" LineEnd
"          end" LineEnd
"        case 15" LineEnd
"          if test -f \"$_st_payload\"" LineEnd
"            . \"$_st_payload\"" LineEnd
"          end" LineEnd
"        case 20" LineEnd
"          eval \"$_st_payload\"" LineEnd
"        case 21" LineEnd
"          cd \"$_st_payload\"" LineEnd
"        case 22" LineEnd
"          mkdir -p \"$_st_payload\"" LineEnd
"        case 23" LineEnd
"          rmdir \"$_st_payload\"" LineEnd
"        case 24" LineEnd
"          : > \"$_st_payload\"" LineEnd
"        case 25" LineEnd
"          rm -f \"$_st_payload\"" LineEnd
"        case 26" LineEnd
"          eval \"cp -- $_st_payload\"" LineEnd
"        case 27" LineEnd
"          eval \"mv -- $_st_payload\"" LineEnd
"        case 30" LineEnd
"          printf '%s\\n' \"$_st_payload\" >&2" LineEnd
"        case 31" LineEnd
"          set -l _kv (string split -m 2 : \"$_st_payload\")" LineEnd
"          set -l _st_t \"$_kv[1]\"" LineEnd
"          set -l _st_m \"$_kv[2]\"" LineEnd
"          set -l _st_c \"$_kv[3]\"" LineEnd
"          printf '%s: %s (code %s)\\n' \"$_st_t\" \"$_st_m\" \"$_st_c\" >&2" LineEnd
"        case 32" LineEnd
"          printf 'warning: %s\\n' \"$_st_payload\" >&2" LineEnd
"        case 33" LineEnd
"          printf 'info: %s\\n' \"$_st_payload\" >&2" LineEnd
"        case 34" LineEnd
"          printf 'success: %s\\n' \"$_st_payload\" >&2" LineEnd
"      end" LineEnd
"    end" LineEnd
"  end" LineEnd
"end" LineEnd
);

/* ============================== Pwsh ============================== */
#undef Comment
#define Comment SHTL_COMMENT_PWSH
const char* g_startScriptPwsh = InitConfig(
"if (-not (Test-Path Variable:_" SHTL_UNIQUE "_guard)) {" LineEnd
"  $_" SHTL_UNIQUE "_guard = $true" LineEnd
"  function " SHTL_NAME " {" LineEnd
"    if ($args.Count -gt 0 -and $args[0] -eq \"" SHTL_FLAG_END "\") {" LineEnd
"      Remove-Item Function:" SHTL_NAME " -ErrorAction SilentlyContinue" LineEnd
"      Remove-Item Variable:\\_" SHTL_UNIQUE "_guard -ErrorAction SilentlyContinue" LineEnd
"      Write-Host " SHTL_END_MSG "" LineEnd
"      $global:LASTEXITCODE = 0" LineEnd
"      return" LineEnd
"    }" LineEnd
"    $psi = New-Object System.Diagnostics.ProcessStartInfo" LineEnd
"    $psi.FileName = \"" SHTL_PROGRAM "\"" LineEnd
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
"    if ($code -ne " ToString(SHTL_CODE) ") {" LineEnd
"      if ($stderr) {" LineEnd
"        [Console]::Error.WriteLine($stderr)" LineEnd
"      }" LineEnd
"      $global:LASTEXITCODE = $code" LineEnd
"      return" LineEnd
"    }" LineEnd
"    if (-not $stderr) {" LineEnd
"      $global:LASTEXITCODE = 0" LineEnd
"      return" LineEnd
"    }" LineEnd
"    $lines = $stderr -split \"`r`n\" | ForEach-Object { $_.Trim() }" LineEnd
"    foreach ($line in $lines) {" LineEnd
"      if ($line -eq '') { continue }" LineEnd
"      if ($line.Length -lt 3) { continue }" LineEnd
"      if ($line[2] -ne '|') { continue }" LineEnd
"      $op = $line.Substring(0, 2)" LineEnd
"      $payload = $line.Substring(3)" LineEnd
"      switch ($op) {" LineEnd
"        '00' { continue }" LineEnd
"        '01' {" LineEnd
"          Remove-Item Function:" SHTL_NAME " -ErrorAction SilentlyContinue" LineEnd
"          Remove-Item Variable:\\_" SHTL_UNIQUE "_guard -ErrorAction SilentlyContinue" LineEnd
"          Write-Host " SHTL_END_MSG "" LineEnd
"          $global:LASTEXITCODE = 0" LineEnd
"          return" LineEnd
"        }" LineEnd
"        '02' {" LineEnd
"          Remove-Item Variable:\\_" SHTL_UNIQUE "_guard -ErrorAction SilentlyContinue" LineEnd
"          & " SHTL_NAME " " SHTL_FLAG_START "pwsh" LineEnd
"          $global:LASTEXITCODE = 0" LineEnd
"          return" LineEnd
"        }" LineEnd
"      }" LineEnd
"      if (-not $payload) { continue }" LineEnd
"      switch ($op) {" LineEnd
"        '10' {" LineEnd
"          if ($payload -match '=') {" LineEnd
"            $kv = $payload -split '=', 2" LineEnd
"            Set-Item -Path \"Env:$($kv[0])\" -Value $kv[1]" LineEnd
"            Set-Variable -Name $kv[0] -Value $kv[1] -Scope Global" LineEnd
"          }" LineEnd
"        }" LineEnd
"        '11' {" LineEnd
"          Remove-Item Env:$payload -ErrorAction SilentlyContinue" LineEnd
"          Remove-Item Variable:$payload -ErrorAction SilentlyContinue" LineEnd
"        }" LineEnd
"        '12' {" LineEnd
"          $env:PATH += \";\" + $payload" LineEnd
"          Set-Variable -Name PATH -Value $env:PATH -Scope Global" LineEnd
"        }" LineEnd
"        '13' {" LineEnd
"          $env:PATH = $payload + \";\" + $env:PATH" LineEnd
"          Set-Variable -Name PATH -Value $env:PATH -Scope Global" LineEnd
"        }" LineEnd
"        '14' {" LineEnd
"          $kv = $payload -split ':', 2" LineEnd
"          if ($kv[0] -and $kv[1]) {" LineEnd
"            $val = Get-Item Env:$kv[0] -ErrorAction SilentlyContinue" LineEnd
"            if ($val) { Set-Content -Path $kv[1] -Value $val.Value -NoNewline }" LineEnd
"            Add-Content -Path $kv[1] -Value \"`n\" -NoNewline" LineEnd
"          }" LineEnd
"        }" LineEnd
"        '15' {" LineEnd
"          Invoke-Expression (Get-Content -Raw $payload)" LineEnd
"        }" LineEnd
"        '20' {" LineEnd
"          Invoke-Expression $payload" LineEnd
"        }" LineEnd
"        '21' {" LineEnd
"          Set-Location $payload" LineEnd
"        }" LineEnd
"        '22' {" LineEnd
"          New-Item -ItemType Directory -Path $payload -Force" LineEnd
"        }" LineEnd
"        '23' {" LineEnd
"          Remove-Item -Path $payload -Recurse -Force" LineEnd
"        }" LineEnd
"        '24' {" LineEnd
"          New-Item -ItemType File -Path $payload -Force" LineEnd
"        }" LineEnd
"        '25' {" LineEnd
"          Remove-Item -Path $payload -Force" LineEnd
"        }" LineEnd
"        '26' {" LineEnd
"          $parts = $payload -split ' ', 2" LineEnd
"          Copy-Item -Path $parts[0] -Destination $parts[1] -Force" LineEnd
"        }" LineEnd
"        '27' {" LineEnd
"          $parts = $payload -split ' ', 2" LineEnd
"          Move-Item -Path $parts[0] -Destination $parts[1] -Force" LineEnd
"        }" LineEnd
"        '30' {" LineEnd
"          [Console]::Error.WriteLine($payload)" LineEnd
"        }" LineEnd
"        '31' {" LineEnd
"          $kv = $payload -split ':', 3" LineEnd
"          $msg = \"{0}: {1} (code {2})\" -f $kv[0], $kv[1], $kv[2]" LineEnd
"          [Console]::Error.WriteLine($msg)" LineEnd
"        }" LineEnd
"        '32' {" LineEnd
"          [Console]::Error.WriteLine(\"warning: $payload\")" LineEnd
"        }" LineEnd
"        '33' {" LineEnd
"          [Console]::Error.WriteLine(\"info: $payload\")" LineEnd
"        }" LineEnd
"        '34' {" LineEnd
"          [Console]::Error.WriteLine(\"success: $payload\")" LineEnd
"        }" LineEnd
"      }" LineEnd
"    }" LineEnd
"    $global:LASTEXITCODE = 0" LineEnd
"  }" LineEnd
"}" LineEnd
);

/* ============================== Cmd ============================== */
#undef Comment
#define Comment SHTL_COMMENT_CMD
const char* g_startScriptCmd = InitConfig(
"@echo off" CmdInlineEnd
"set \"_st_tmp=%TEMP%\\_st_%RANDOM%_%TIME:~-5,2%%TIME:~-2%.txt\"" CmdInlineEnd
"set \"_st_setfile=%TEMP%\\_shtl_set_%RANDOM%.bat\"" CmdInlineEnd
"set \"_st_cdfile=%TEMP%\\_shtl_cd_%RANDOM%.bat\"" CmdInlineEnd
"echo @echo off > \"%_st_setfile%\"" CmdInlineEnd
"echo @echo off > \"%_st_cdfile%\"" CmdInlineEnd
"setlocal enabledelayedexpansion" CmdInlineEnd
"if /i \"%~1\"==\"" SHTL_FLAG_END "\" (" CmdInlineEnd
"  doskey " SHTL_NAME "=" CmdInlineEnd
"  echo " SHTL_END_MSG "" CmdInlineEnd
"  exit /b 0" CmdInlineEnd
")" CmdInlineEnd
"\"" SHTL_PROGRAM "\" %* 2>\"%_st_tmp%\"" CmdInlineEnd
"set \"_st_code=%errorlevel%\"" CmdInlineEnd
"if not \"%_st_code%\"==\"" ToString(SHTL_CODE) "\" (" CmdInlineEnd
"  type \"%_st_tmp%\" 2>nul" CmdInlineEnd
"  del /q \"%_st_tmp%\" 2>nul" CmdInlineEnd
"  exit /b %_st_code%" CmdInlineEnd
")" CmdInlineEnd
"for /f \"usebackq delims=\" %%i in (\"%_st_tmp%\") do (" CmdInlineEnd
"  set \"_st_line=%%i\"" CmdInlineEnd
"  if not \"!_st_line!\"==\"\" (" CmdInlineEnd
"    if \"!_st_line:~2,1!\"==\"|\" (" CmdInlineEnd
"      set \"_st_op=!_st_line:~0,2!\"" CmdInlineEnd
"      set \"_st_payload=!_st_line:~3!\"" CmdInlineEnd
"      if \"!_st_op!\"==\"00\" (" CmdInlineEnd
"        rem ping: no-op" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"01\" (" CmdInlineEnd
"        doskey " SHTL_NAME "=" CmdInlineEnd
"        echo " SHTL_END_MSG "" CmdInlineEnd
"        exit /b 0" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"02\" (" CmdInlineEnd
"        " SHTL_NAME " " SHTL_FLAG_START "cmd" CmdInlineEnd
"        exit /b 0" CmdInlineEnd
"      ) else if \"!_st_payload!\"==\"\" (" CmdInlineEnd
"        rem skip: 1x/2x/3x require payload" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"10\" (" CmdInlineEnd
"        for /f \"tokens=1,* delims==\" %%a in (\"!_st_payload!\") do (" CmdInlineEnd
"          echo set \"%%a=%%b\" >> \"%_st_setfile%\"" CmdInlineEnd
"        )" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"11\" (" CmdInlineEnd
"        echo set \"!_st_payload!=\" >> \"%_st_setfile%\"" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"12\" (" CmdInlineEnd
"        echo set \"PATH=!PATH!!_st_payload!\" >> \"%_st_setfile%\"" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"13\" (" CmdInlineEnd
"        echo set \"PATH=!_st_payload!!PATH!\" >> \"%_st_setfile%\"" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"14\" (" CmdInlineEnd
"        for /f \"tokens=1,* delims=:\" %%a in (\"!_st_payload!\") do (" CmdInlineEnd
"          if not \"%%a\"==\"\" if not \"%%b\"==\"\" (" CmdInlineEnd
"            echo !%%a!>\"%%b\"" CmdInlineEnd
"          )" CmdInlineEnd
"        )" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"15\" (" CmdInlineEnd
"        if exist \"!_st_payload!\" (" CmdInlineEnd
"          for /f \"usebackq tokens=1,* delims==\" %%a in (\"!_st_payload!\") do (" CmdInlineEnd
"            if not \"%%a\"==\"\" (" CmdInlineEnd
"              set \"%%a=%%b\"" CmdInlineEnd
"            )" CmdInlineEnd
"          )" CmdInlineEnd
"        )" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"20\" (" CmdInlineEnd
"        echo !_st_payload! >> \"%_st_cdfile%\"" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"21\" (" CmdInlineEnd
"        echo cd /d \"!_st_payload!\" >> \"%_st_cdfile%\"" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"22\" (" CmdInlineEnd
"        mkdir \"!_st_payload!\"" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"23\" (" CmdInlineEnd
"        rd /q \"!_st_payload!\"" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"24\" (" CmdInlineEnd
"        type nul > \"!_st_payload!\"" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"25\" (" CmdInlineEnd
"        del /q \"!_st_payload!\"" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"26\" (" CmdInlineEnd
"        for /f \"tokens=1,* delims= \" %%a in (\"!_st_payload!\") do (" CmdInlineEnd
"          copy \"%%a\" \"%%b\"" CmdInlineEnd
"        )" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"27\" (" CmdInlineEnd
"        for /f \"tokens=1,* delims= \" %%a in (\"!_st_payload!\") do (" CmdInlineEnd
"          move \"%%a\" \"%%b\"" CmdInlineEnd
"        )" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"30\" (" CmdInlineEnd
"        echo !_st_payload! >&2" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"31\" (" CmdInlineEnd
"        for /f \"tokens=1,2,3 delims=:\" %%a in (\"!_st_payload!\") do (" CmdInlineEnd
"          echo %%a: %%b (code %%c) >&2" CmdInlineEnd
"        )" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"32\" (" CmdInlineEnd
"        echo warning: !_st_payload! >&2" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"33\" (" CmdInlineEnd
"        echo info: !_st_payload! >&2" CmdInlineEnd
"      ) else if \"!_st_op!\"==\"34\" (" CmdInlineEnd
"        echo success: !_st_payload! >&2" CmdInlineEnd
"      )" CmdInlineEnd
"    )" CmdInlineEnd
"  )" CmdInlineEnd
")" CmdInlineEnd
"del /q \"%_st_tmp%\" 2>nul" CmdInlineEnd
"	endlocal" CmdInlineEnd
"	call \"%_st_setfile%\"" CmdInlineEnd
"	call \"%_st_cdfile%\"" CmdInlineEnd
"	del \"%_st_setfile%\" 2>nul" CmdInlineEnd
"	del \"%_st_cdfile%\" 2>nul" CmdInlineEnd
"	exit /b 0" CmdInlineEnd
);

/* ============================================================ *
 * Undef Extra Macros                                           *
 * ============================================================ */

#undef LineEnd
#undef CmdInLineEnd
#undef InitConfig
#undef _ToString
#undef ToString
#undef Comment

#undef SHTL_CODE
