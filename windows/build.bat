@echo off
rem Build Bussola for Windows.
rem Uses the Microsoft C compiler (Visual Studio 2019 or newer, from the
rem "x64 Native Tools Command Prompt") if cl is found, otherwise MinGW-w64 gcc.
rem Usage, from any folder:  windows\build.bat [test]
rem Output in windows\build\: the core library, bussola-cli.exe (console),
rem Bussola.exe (window, with the icon), test_core.exe
setlocal enabledelayedexpansion
set HERE=%~dp0
cd /d "%HERE%.."
set OUT=windows\build
if not exist %OUT%\obj mkdir %OUT%\obj
set CORE=
for /f "usebackq delims=" %%f in ("common\sources.txt") do set CORE=!CORE! %%f
set CLI=
for /f "usebackq delims=" %%f in ("app\console\sources.txt") do set CLI=!CLI! %%f
set PLAT=windows\src\serial_win.c windows\src\net_win.c windows\src\enum_win.c windows\src\sys_win.c windows\src\files_win.c
set UPD=app\update\update.c app\update\sha256.c windows\src\update_win.c
set GUI=app\gui\app.c app\gui\worker.c

where cl >nul 2>nul
if %errorlevel%==0 (
  rem 1. the core library
  cl /nologo /c /O2 /W4 /MT /D_CRT_SECURE_NO_WARNINGS /Fo%OUT%\obj\ %CORE% %PLAT% || exit /b 1
  lib /nologo /OUT:%OUT%\bussola_core.lib %OUT%\obj\*.obj || exit /b 1
  del /q %OUT%\obj\*.obj 2>nul
  rem 2. console program and tests
  cl /nologo /O2 /W4 /MT /D_CRT_SECURE_NO_WARNINGS /Fo%OUT%\obj\ /Fe:%OUT%\bussola-cli.exe %CLI% %OUT%\bussola_core.lib ws2_32.lib iphlpapi.lib shell32.lib || exit /b 1
  cl /nologo /O2 /W4 /MT /D_CRT_SECURE_NO_WARNINGS /Fo%OUT%\obj\ /Fe:%OUT%\test_core.exe common\tests\test_core.c %UPD% %OUT%\bussola_core.lib ws2_32.lib iphlpapi.lib shell32.lib winhttp.lib || exit /b 1
  rem 3. the window: sokol + Nuklear on Direct3D 11, icon and manifest
  rem the resource names its files relative to windows\res, so run rc from there
  pushd windows\res
  rc /nologo /fo ..\build\obj\bussola.res bussola.rc || (popd & exit /b 1)
  popd
  cl /nologo /c /O2 /W0 /MT /std:c11 /DSOKOL_D3D11 /D_CRT_SECURE_NO_WARNINGS /Fo%OUT%\obj\sokol_impl.obj app\gui\sokol_impl.c || exit /b 1
  cl /nologo /O2 /W3 /MT /std:c11 /DSOKOL_D3D11 /D_CRT_SECURE_NO_WARNINGS /Fo%OUT%\obj\ /Fe:%OUT%\Bussola.exe %GUI% %UPD% %OUT%\obj\sokol_impl.obj %OUT%\obj\bussola.res %OUT%\bussola_core.lib ws2_32.lib iphlpapi.lib shell32.lib winhttp.lib d3d11.lib dxgi.lib user32.lib gdi32.lib ole32.lib /link /SUBSYSTEM:WINDOWS /MANIFEST:NO || exit /b 1
  del /q %OUT%\obj\*.obj 2>nul
) else (
  for %%f in (%CORE% %PLAT%) do gcc -std=c99 -O2 -Wall -Wextra -D_WIN32_WINNT=0x0601 -c %%f -o %OUT%\obj\%%~nf.o || exit /b 1
  ar rcs %OUT%\libbussola.a %OUT%\obj\*.o || exit /b 1
  gcc -std=c99 -O2 -Wall -Wextra -static -o %OUT%\bussola-cli.exe %CLI% %OUT%\libbussola.a -lws2_32 -liphlpapi -lshell32 || exit /b 1
  gcc -std=c99 -O2 -Wall -Wextra -static -o %OUT%\test_core.exe common\tests\test_core.c %UPD% %OUT%\libbussola.a -lws2_32 -liphlpapi -lshell32 -lwinhttp || exit /b 1
  pushd windows\res
  windres bussola.rc -O coff -o ..\build\obj\bussola_res.o || (popd & exit /b 1)
  popd
  gcc -std=c11 -O2 -w -DSOKOL_D3D11 -D_WIN32_WINNT=0x0601 -c app\gui\sokol_impl.c -o %OUT%\obj\sokol_impl.o || exit /b 1
  gcc -std=c11 -O2 -Wall -DSOKOL_D3D11 -D_WIN32_WINNT=0x0601 -mwindows -static -o %OUT%\Bussola.exe %GUI% %UPD% %OUT%\obj\sokol_impl.o %OUT%\obj\bussola_res.o %OUT%\libbussola.a -lws2_32 -liphlpapi -lshell32 -lwinhttp -ld3d11 -ldxgi -lgdi32 -lole32 -luser32 || exit /b 1
)
echo Built: windows\build\Bussola.exe (window) and bussola-cli.exe (console)
if "%1"=="test" %OUT%\test_core.exe
endlocal
