@echo off
set "_st_tmp=%TEMP%\_st_%RANDOM%_%TIME:~-5,2%%TIME:~-2%.txt"
setlocal enabledelayedexpansion
if /i "%~1"=="<%end-flag%>" (
  doskey _<%name%>=
  echo <%end-msg%>
  exit /b 0
)
"<%program%>" %* 2>"%_st_tmp%"
set "_st_code=%errorlevel%"
if not "%_st_code%"=="<%code%>" (
  type "%_st_tmp%" 2>nul
  del /q "%_st_tmp%" 2>nul
  exit /b %_st_code%
)
set "_st_stderr="
for /f "usebackq delims=" %%i in ("%_st_tmp%") do (
  set "_st_stderr=!_st_stderr!%%i
"
)
del /q "%_st_tmp%" 2>nul
if "!_st_stderr!"=="" (
  exit /b 0
)
for %%L in (!_st_stderr!) do (
  set "_st_line=%%L"
  if not "!_st_line!"=="" (
    if "!_st_line:~2,1!"=="|" (
      set "_st_op=!_st_line:~0,2!"
      set "_st_payload=!_st_line:~3!"

      :: 0x opcodes: no payload needed
      if "!_st_op!"=="00" (
        rem ping: no-op
      ) else if "!_st_op!"=="01" (
        doskey _<%name%>=
        echo <%end-msg%>
        exit /b 0
      ) else if "!_st_op!"=="02" (
        <%name%> <%start-flag%>cmd
        exit /b 0
      ) else if "!_st_payload!"=="" (
        rem skip: 1x/2x/3x require payload
      ) else if "!_st_op!"=="10" (
        for /f "tokens=1,* delims==" %%a in ("!_st_payload!") do (
          endlocal & set "%%a=%%b" & setlocal enabledelayedexpansion
        )
      ) else if "!_st_op!"=="11" (
        endlocal & set "_st_payload=!_st_payload!" & setlocal enabledelayedexpansion
        for %%v in (!_st_payload!) do set "%%v="
      ) else if "!_st_op!"=="12" (
        endlocal & set "PATH=!PATH!!_st_payload!" & setlocal enabledelayedexpansion
      ) else if "!_st_op!"=="13" (
        endlocal & set "PATH=!_st_payload!!PATH!" & setlocal enabledelayedexpansion
      ) else if "!_st_op!"=="14" (
        for /f "tokens=1,* delims=:" %%a in ("!_st_payload!") do (
          if not "%%a"=="" if not "%%b"=="" (
            echo !%%a!>"%%b"
          )
        )
      ) else if "!_st_op!"=="15" (
        if exist "!_st_payload!" (
          call "!_st_payload!"
        )
      ) else if "!_st_op!"=="20" (
        !_st_payload!
      ) else if "!_st_op!"=="21" (
        cd /d "!_st_payload!"
      ) else if "!_st_op!"=="22" (
        mkdir "!_st_payload!"
      ) else if "!_st_op!"=="23" (
        rd "!_st_payload!"
      ) else if "!_st_op!"=="24" (
        type nul > "!_st_payload!"
      ) else if "!_st_op!"=="25" (
        del /q "!_st_payload!"
      ) else if "!_st_op!"=="26" (
        for /f "tokens=1,* delims= " %%a in ("!_st_payload!") do (
          copy "%%a" "%%b"
        )
      ) else if "!_st_op!"=="27" (
        for /f "tokens=1,* delims= " %%a in ("!_st_payload!") do (
          ren "%%a" "%%b"
        )
      ) else if "!_st_op!"=="30" (
        echo !_st_payload! >&2
      ) else if "!_st_op!"=="31" (
        for /f "tokens=1,2,3 delims=:" %%a in ("!_st_payload!") do (
          echo %%a: %%b (code %%c) >&2
        )
      ) else if "!_st_op!"=="32" (
        echo warning: !_st_payload! >&2
      ) else if "!_st_op!"=="33" (
        echo info: !_st_payload! >&2
      ) else if "!_st_op!"=="34" (
        echo success: !_st_payload! >&2
      )
    )
  )
)
exit /b 0
