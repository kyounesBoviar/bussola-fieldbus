#!/bin/sh
# macOS: double-click to open the IT report in TeXstudio (F5 builds it).
cd "$(dirname "$0")/it"
if [ -d /Applications/texstudio.app ]; then open -a texstudio main.tex; else open main.tex; fi
