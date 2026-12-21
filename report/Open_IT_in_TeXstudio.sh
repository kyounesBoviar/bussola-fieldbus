#!/bin/sh
# Linux: open the IT report in TeXstudio (F5 builds it).
cd "$(dirname "$0")/it" && exec texstudio main.tex
