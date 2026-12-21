@echo off
rem Make the Windows download: windows\dist\bussola-<version>-windows-x64.zip
rem (bussola.exe, LICENSE and a short guide). Needs PowerShell 5 (Windows 10,
rem or Windows 7 with WMF 5.1).  Usage:  windows\make-dist.bat
setlocal
set HERE=%~dp0
call "%HERE%build.bat" test || exit /b 1
for /f "tokens=3 delims= " %%v in ('findstr /c:"BUSSOLA_VERSION" "%HERE%..\common\include\bs_version.h"') do set VER=%%~v
set NAME=bussola-%VER%-windows-x64
set STAGE=%HERE%build\%NAME%
if exist "%STAGE%" rmdir /s /q "%STAGE%"
mkdir "%STAGE%"
if not exist "%HERE%dist" mkdir "%HERE%dist"
copy /y "%HERE%build\bussola.exe" "%STAGE%\" >nul
copy /y "%HERE%..\LICENSE" "%STAGE%\LICENSE.txt" >nul
copy /y "%HERE%README.md" "%STAGE%\README.txt" >nul
powershell -NoProfile -Command "Compress-Archive -Force -Path '%STAGE%' -DestinationPath '%HERE%dist\%NAME%.zip'" || exit /b 1
rmdir /s /q "%STAGE%"
echo Archive: windows\dist\%NAME%.zip
endlocal
