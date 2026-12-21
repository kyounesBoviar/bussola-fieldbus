#!/bin/sh
# Linux: open the EN report in TeXstudio (F5 builds it).
cd "$(dirname "$0")/en" && exec texstudio main.tex
