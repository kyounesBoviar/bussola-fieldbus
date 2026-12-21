@echo off
rem Build Bussola for Windows.
rem Uses the Microsoft C compiler (Visual Studio 2015 or newer, from the
rem "x64 Native Tools Command Prompt") if cl is found, otherwise MinGW-w64 gcc.
rem Usage, from any folder:  windows\build.bat [test]
rem Output: windows\build\bussola.exe
setlocal enabledelayedexpansion
set HERE=%~dp0
if not exist "%HERE%build" mkdir "%HERE%build"
cd /d "%HERE%..\common"
set OUT=..\windows\build
set CORE=
for /f "usebackq delims=" %%f in (`findstr /v /b "cli/" sources.txt`) do set CORE=!CORE! %%f
set CLI=
for /f "usebackq delims=" %%f in (`findstr /b "cli/" sources.txt`) do set CLI=!CLI! %%f
set PLAT=..\windows\src\serial_win.c ..\windows\src\net_win.c ..\windows\src\enum_win.c ..\windows\src\sys_win.c ..\windows\src\files_win.c
set LIBS_MSVC=ws2_32.lib iphlpapi.lib shell32.lib
set LIBS_GCC=-lws2_32 -liphlpapi -lshell32

where cl >nul 2>nul
if %errorlevel%==0 (
  cl /nologo /O2 /W4 /MT /D_CRT_SECURE_NO_WARNINGS /Fo%OUT%\ /Fe:%OUT%\bussola.exe %CORE% %PLAT% %CLI% %LIBS_MSVC% || exit /b 1
  cl /nologo /O2 /W4 /MT /D_CRT_SECURE_NO_WARNINGS /Fo%OUT%\ /Fe:%OUT%\test_core.exe tests\test_core.c %CORE% %PLAT% %LIBS_MSVC% || exit /b 1
  del /q %OUT%\*.obj 2>nul
) else (
  gcc -std=c99 -O2 -Wall -Wextra -static -o %OUT%\bussola.exe %CORE% %PLAT% %CLI% %LIBS_GCC% || exit /b 1
  gcc -std=c99 -O2 -Wall -Wextra -static -o %OUT%\test_core.exe tests\test_core.c %CORE% %PLAT% %LIBS_GCC% || exit /b 1
)
echo Built: windows\build\bussola.exe
if "%1"=="test" %OUT%\test_core.exe
endlocal
