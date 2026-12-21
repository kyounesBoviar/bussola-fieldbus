@echo off
rem Make the Windows downloads in windows\dist\:
rem   Bussola-<version>-windows-x64.zip        for people: Bussola.exe, bussola-cli.exe, LICENSE, README
rem   Bussola-<version>-windows-x64.exe        for the updater (the window program)
rem   bussola-cli-<version>-windows-x64.exe    for the updater (the console program)
rem Needs PowerShell 5 (Windows 10, or Windows 7 with WMF 5.1).  Usage:  windows\make-dist.bat
setlocal
set HERE=%~dp0
call "%HERE%build.bat" test || exit /b 1
for /f %%v in ('powershell -NoProfile -Command "(Select-String -Path '%HERE%..\common\include\bs_version.h' -Pattern 'define BUSSOLA_VERSION .([0-9.]+).').Matches[0].Groups[1].Value"') do set VER=%%v
if "%VER%"=="" ( echo Cannot read the version from common\include\bs_version.h & exit /b 1 )
set NAME=Bussola-%VER%-windows-x64
set STAGE=%HERE%build\%NAME%
if exist "%STAGE%" rmdir /s /q "%STAGE%"
mkdir "%STAGE%"
if not exist "%HERE%dist" mkdir "%HERE%dist"
copy /y "%HERE%build\Bussola.exe" "%STAGE%\" >nul
copy /y "%HERE%build\bussola-cli.exe" "%STAGE%\" >nul
copy /y "%HERE%..\LICENSE" "%STAGE%\LICENSE.txt" >nul
copy /y "%HERE%README.md" "%STAGE%\README.txt" >nul
powershell -NoProfile -Command "Compress-Archive -Force -Path '%STAGE%' -DestinationPath '%HERE%dist\%NAME%.zip'" || exit /b 1
copy /y "%HERE%build\Bussola.exe" "%HERE%dist\%NAME%.exe" >nul
copy /y "%HERE%build\bussola-cli.exe" "%HERE%dist\bussola-cli-%VER%-windows-x64.exe" >nul
rmdir /s /q "%STAGE%"
echo Downloads: windows\dist\%NAME%.zip and the .exe files for updates
endlocal
