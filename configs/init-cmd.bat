@echo off
set "_st_tmp=%TEMP%\_st_%RANDOM%_%TIME:~-5,2%%TIME:~-2%.txt"
setlocal enabledelayedexpansion
if /i "%~1"=="_ST_clear" (
  doskey _ST_name=
  echo _ST_clear_msg
  exit /b 0
)
_ST_name.exe %* 2>"%_st_tmp%"
set "_st_code=%errorlevel%"
if "%_st_code%"=="$_ST_env_code" (
  for /f "usebackq tokens=1,* delims==" %%a in ("%_st_tmp%") do (
    endlocal & set "%%a=%%b"
  )
  del /q "%_st_tmp%" 2>nul
  exit /b 0
)
if "%_st_code%"=="$_ST_exe_code" (
  for /f "usebackq delims=" %%i in ("%_st_tmp%") do (
    endlocal & %%i
  )
  del /q "%_st_tmp%" 2>nul
  exit /b 0
)
type "%_st_tmp%" 2>nul
set "_st_exit=%_st_code%"
del /q "%_st_tmp%" 2>nul
exit /b %_st_exit%
endlocal
