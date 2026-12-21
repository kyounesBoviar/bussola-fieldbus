@echo off
rem Windows: double-click to open the EN report in TeXstudio (F5 builds it).
cd /d "%~dp0\en"
where texstudio >nul 2>nul && (start "" texstudio main.tex) || (start "" "%ProgramFiles%\texstudio\texstudio.exe" main.tex)
