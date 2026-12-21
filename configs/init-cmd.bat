@echo off
set "_st_tmp=%TEMP%\_st_%RANDOM%_%TIME:~-5,2%%TIME:~-2%.txt"
set "_st_setfile=%TEMP%\_shtl_set_%RANDOM%.bat"
set "_st_cdfile=%TEMP%\_shtl_cd_%RANDOM%.bat"
echo @echo off > "%_st_setfile%"
echo @echo off > "%_st_cdfile%"
setlocal enabledelayedexpansion
if /i "%~1"=="<%end-flag%>" (
  doskey <%name%>=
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
for /f "usebackq delims=" %%i in ("%_st_tmp%") do (
  set "_st_line=%%i"
  if not "!_st_line!"=="" (
    if "!_st_line:~2,1!"=="|" (
      set "_st_op=!_st_line:~0,2!"
      set "_st_payload=!_st_line:~3!"

      :: 0x opcodes: no payload needed
      if "!_st_op!"=="00" (
        rem ping: no-op
      ) else if "!_st_op!"=="01" (
        doskey <%name%>=
        echo <%end-msg%>
        exit /b 0
      ) else if "!_st_op!"=="02" (
        <%name%> <%start-flag%>cmd
        exit /b 0
      ) else if "!_st_payload!"=="" (
        rem skip: 1x/2x/3x require payload
      ) else if "!_st_op!"=="10" (
        for /f "tokens=1,* delims==" %%a in ("!_st_payload!") do (
          echo set "%%a=%%b" >> "%_st_setfile%"
        )
      ) else if "!_st_op!"=="11" (
        echo set "!_st_payload!=" >> "%_st_setfile%"
      ) else if "!_st_op!"=="12" (
        echo set "PATH=!PATH!!_st_payload!" >> "%_st_setfile%"
      ) else if "!_st_op!"=="13" (
        echo set "PATH=!_st_payload!!PATH!" >> "%_st_setfile%"
      ) else if "!_st_op!"=="14" (
        for /f "tokens=1,* delims=:" %%a in ("!_st_payload!") do (
          if not "%%a"=="" if not "%%b"=="" (
            echo !%%a!>"%%b"
          )
        )
      ) else if "!_st_op!"=="15" (
        if exist "!_st_payload!" (
          for /f "usebackq tokens=1,* delims==" %%a in ("!_st_payload!") do (
            if not "%%a"=="" (
              set "%%a=%%b"
            )
          )
        )
      ) else if "!_st_op!"=="20" (
        echo !_st_payload! >> "%_st_cdfile%"
      ) else if "!_st_op!"=="21" (
        echo cd /d "!_st_payload!" >> "%_st_cdfile%"
      ) else if "!_st_op!"=="22" (
        mkdir "!_st_payload!"
      ) else if "!_st_op!"=="23" (
        rd /q "!_st_payload!"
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
          move "%%a" "%%b"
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
del /q "%_st_tmp%" 2>nul
	endlocal
	call "%_st_setfile%"
	call "%_st_cdfile%"
	del "%_st_setfile%" 2>nul
	del "%_st_cdfile%" 2>nul
	exit /b 0
