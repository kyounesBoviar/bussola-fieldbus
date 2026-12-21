@echo off
rem Windows: double-click to open the IT report in TeXstudio (F5 builds it).
cd /d "%~dp0\it"
where texstudio >nul 2>nul && (start "" texstudio main.tex) || (start "" "%ProgramFiles%\texstudio\texstudio.exe" main.tex)
