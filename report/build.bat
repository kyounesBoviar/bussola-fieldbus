@echo off
rem Build the report PDFs on Windows (MiKTeX or TeX Live). Usage: report\build.bat [en|it]
setlocal
cd /d "%~dp0"
set LANGS=%1
if "%LANGS%"=="" set LANGS=en it
for %%L in (%LANGS%) do (
  pushd %%L
  pdflatex -interaction=nonstopmode main.tex >nul
  bibtex main >nul
  pdflatex -interaction=nonstopmode main.tex >nul
  pdflatex -interaction=nonstopmode main.tex >nul
  copy /y main.pdf ..\Bussola-report-%%L.pdf >nul
  popd
  echo Built report\Bussola-report-%%L.pdf
)
endlocal
