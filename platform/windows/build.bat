@echo off
rem Build Bussola on Windows without CMake.
rem Uses the Microsoft C compiler (Visual Studio 2015 or newer, "x64 Native Tools
rem Command Prompt") if cl is found, otherwise MinGW-w64 gcc.
rem Usage (from the repository root):  platform\windows\build.bat [test]
setlocal enabledelayedexpansion
cd /d "%~dp0\..\.."
if not exist build\windows mkdir build\windows
set CORE=
for /f "usebackq delims=" %%f in (`findstr /v /b "cli/" scripts\sources.txt`) do set CORE=!CORE! %%f
set CLI=
for /f "usebackq delims=" %%f in (`findstr /b "cli/" scripts\sources.txt`) do set CLI=!CLI! %%f
set PLAT=platform\windows\serial_win.c platform\windows\net_win.c platform\windows\enum_win.c platform\windows\sys_win.c platform\windows\files_win.c
set LIBS_MSVC=ws2_32.lib iphlpapi.lib shell32.lib
set LIBS_GCC=-lws2_32 -liphlpapi -lshell32

where cl >nul 2>nul
if %errorlevel%==0 (
  cl /nologo /O2 /W4 /D_CRT_SECURE_NO_WARNINGS /Fe:build\windows\bussola.exe %CORE% %PLAT% %CLI% %LIBS_MSVC% || exit /b 1
  cl /nologo /O2 /W4 /D_CRT_SECURE_NO_WARNINGS /Fe:build\windows\test_core.exe tests\test_core.c %CORE% %PLAT% %LIBS_MSVC% || exit /b 1
  del /q *.obj 2>nul
) else (
  gcc -std=c99 -O2 -Wall -Wextra -o build\windows\bussola.exe %CORE% %PLAT% %CLI% %LIBS_GCC% || exit /b 1
  gcc -std=c99 -O2 -Wall -Wextra -o build\windows\test_core.exe tests\test_core.c %CORE% %PLAT% %LIBS_GCC% || exit /b 1
)
echo Built: build\windows\bussola.exe
if "%1"=="test" build\windows\test_core.exe
endlocal
