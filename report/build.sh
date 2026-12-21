#!/bin/sh
# Build the report PDFs. Usage: sh report/build.sh [en|it|all]   (default: all)
# Uses latexmk when available, otherwise pdflatex + bibtex directly.
set -e
cd "$(dirname "$0")"
LANGS="${1:-all}"
[ "$LANGS" = "all" ] && LANGS="en it"
for L in $LANGS; do
  ( cd "$L"
    if command -v latexmk >/dev/null 2>&1; then
      latexmk -pdf -interaction=nonstopmode -halt-on-error -quiet main.tex
    else
      pdflatex -interaction=nonstopmode -halt-on-error main.tex >/dev/null
      bibtex main >/dev/null
      pdflatex -interaction=nonstopmode -halt-on-error main.tex >/dev/null
      pdflatex -interaction=nonstopmode -halt-on-error main.tex >/dev/null
    fi
    cp main.pdf "../Bussola-report-$L.pdf" )
  echo "Built report/Bussola-report-$L.pdf"
done
