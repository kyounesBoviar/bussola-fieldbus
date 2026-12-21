#!/bin/sh
# Make the Windows download from macOS or Linux with the MinGW-w64 cross
# compiler (x86_64-w64-mingw32-gcc). On Windows use make-dist.bat instead.
# Output: windows/dist/bussola-<version>-windows-x64.zip
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$HERE/.."
CC="${CC:-x86_64-w64-mingw32-gcc}"
command -v "$CC" >/dev/null 2>&1 || { echo "Needs $CC (MinGW-w64)."; exit 1; }
VER="$(sed -n 's/.*BUSSOLA_VERSION "\(.*\)".*/\1/p' "$ROOT/common/include/bs_version.h")"
mkdir -p "$HERE/build" "$HERE/dist"
cd "$ROOT/common"
CORE="$(grep -v '^cli/' sources.txt | tr '\n' ' ')"
CLI="$(grep '^cli/' sources.txt | tr '\n' ' ')"
PLAT="../windows/src/serial_win.c ../windows/src/net_win.c ../windows/src/enum_win.c ../windows/src/sys_win.c ../windows/src/files_win.c"
FLAGS="-std=c99 -O2 -Wall -Wextra -Wconversion -Wno-sign-conversion -pedantic -static -s -D_WIN32_WINNT=0x0601"
$CC $FLAGS -o ../windows/build/bussola.exe $CORE $PLAT $CLI -lws2_32 -liphlpapi -lshell32
$CC $FLAGS -o ../windows/build/test_core.exe tests/test_core.c $CORE $PLAT -lws2_32 -liphlpapi -lshell32
NAME="bussola-$VER-windows-x64"
S="$HERE/build/$NAME"
rm -rf "$S"; mkdir -p "$S"
cp "$HERE/build/bussola.exe" "$S/"
cp "$ROOT/LICENSE" "$S/LICENSE.txt"
cp "$HERE/README.md" "$S/README.txt"
(cd "$HERE/build" && rm -f "../dist/$NAME.zip" && zip -qr "../dist/$NAME.zip" "$NAME")
rm -rf "$S"
echo "Archive: windows/dist/$NAME.zip"
