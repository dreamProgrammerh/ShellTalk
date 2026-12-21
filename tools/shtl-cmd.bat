@echo off
rem ShellTalk v2 CMD protocol interpreter.
rem Reads "NN|payload" from the SHTL env var and dispatches opcodes.
rem Opcodes: 00 ping, 01 uninstall, 02 reload, 10-15 env, 20-27 fs/commands, 30-34 output.
rem Usage: set SHTL=NN|payload & call tools/shtl-cmd.bat

set "_st_line=%SHTL%"

rem Skip empty wire and lines without NN| separator
if "%_st_line%"=="" exit /b 0
if "%_st_line:~2,1%" neq "|" exit /b 0

set "_st_op=%_st_line:~0,2%"
set "_st_payload=%_st_line:~3%"

rem 0x opcodes: no payload needed
rem ping: no-op
if "%_st_op%"=="00" exit /b 0
rem self-uninstall
if "%_st_op%"=="01" (
  set "SHTL_GUARD="
  exit /b 0
)
rem self-update: reload init script
if "%_st_op%"=="02" exit /b 0

rem Empty payload: 1x/2x/3x opcodes need one
if "%_st_payload%"=="" exit /b 0

rem 1x/2x/3x opcodes: payload required
rem set env var: KEY=VALUE
if "%_st_op%"=="10" for /f "tokens=1,* delims==" %%a in ("%_st_payload%") do set "%%a=%%b"
rem unset env var: KEY
if "%_st_op%"=="11" set "%_st_payload%="
rem append to PATH
if "%_st_op%"=="12" set "PATH=%PATH%;%_st_payload%"
rem prepend to PATH
if "%_st_op%"=="13" set "PATH=%_st_payload%;%PATH%"
rem write var to file: KEY:/path/to/file
if "%_st_op%"=="14" for /f "tokens=1,* delims=:" %%a in ("%_st_payload%") do if not "%%a"=="" if not "%%b"=="" echo %%a>"%%b"
rem reload env from file
if "%_st_op%"=="15" if exist "%_st_payload%" for /f "usebackq tokens=1,* delims==" %%a in ("%_st_payload%") do if not "%%a"=="" set "%%a=%%b"
rem raw command
if "%_st_op%"=="20" %_st_payload%
rem cross-shell cd
if "%_st_op%"=="21" cd /d "%_st_payload%"
rem mkdir: path
if "%_st_op%"=="22" mkdir "%_st_payload%"
rem rmdir: path
if "%_st_op%"=="23" rd /q "%_st_payload%"
rem create file: path
if "%_st_op%"=="24" type nul > "%_st_payload%"
rem remove file: path
if "%_st_op%"=="25" del /q "%_st_payload%" 2>nul
rem copy: src dest
if "%_st_op%"=="26" for /f "tokens=1,* delims= " %%a in ("%_st_payload%") do copy "%%a" "%%b"
rem move/rename: old new
if "%_st_op%"=="27" for /f "tokens=1,* delims= " %%a in ("%_st_payload%") do move "%%a" "%%b"
rem raw error to stderr
if "%_st_op%"=="30" echo %_st_payload%>&2
rem formatted error: title:message:code
if "%_st_op%"=="31" for /f "tokens=1,2,3 delims=:" %%a in ("%_st_payload%") do echo %%a: %%b (code %%c^)>&2
rem warning: message
if "%_st_op%"=="32" echo warning: %_st_payload%>&2
rem info: message
if "%_st_op%"=="33" echo info: %_st_payload%>&2
rem success: message
if "%_st_op%"=="34" echo success: %_st_payload%>&2
