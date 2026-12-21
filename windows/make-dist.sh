#!/bin/sh
# Build the Windows programs and download from macOS or Linux with the
# MinGW-w64 cross compiler (x86_64-w64-mingw32-gcc). On Windows itself use
# build.bat and make-dist.bat.
# Output in windows/build/: libbussola.a (the core), bussola-cli.exe, Bussola.exe (window), test_core.exe
#          in windows/dist/: Bussola-<version>-windows-x64.zip and, for the updater,
#                            Bussola-<version>-windows-x64.exe and bussola-cli-<version>-windows-x64.exe
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
CC="${CC:-x86_64-w64-mingw32-gcc}"
AR="${AR:-x86_64-w64-mingw32-ar}"
WINDRES="${WINDRES:-x86_64-w64-mingw32-windres}"
command -v "$CC" >/dev/null 2>&1 || { echo "Needs $CC (MinGW-w64)."; exit 1; }
cd "$HERE/.."
VER="$(sed -n 's/.*BUSSOLA_VERSION "\(.*\)".*/\1/p' common/include/bs_version.h)"
OUT=windows/build
OBJ=$OUT/obj
mkdir -p "$OBJ" windows/dist
FLAGS="-std=c99 -O2 -Wall -Wextra -Wconversion -Wno-sign-conversion -pedantic -D_WIN32_WINNT=0x0601"
PLAT="windows/src/serial_win.c windows/src/net_win.c windows/src/enum_win.c windows/src/sys_win.c windows/src/files_win.c"
SYSLIBS="-lws2_32 -liphlpapi -lshell32"

# 1. The core library.
OBJS=""
for f in $(cat common/sources.txt) $PLAT; do
  o="$OBJ/$(echo "$f" | tr '/' '_' | sed 's/\.c$/.o/')"
  $CC $FLAGS -c "$f" -o "$o"
  OBJS="$OBJS $o"
done
rm -f "$OUT/libbussola.a"
$AR rcs "$OUT/libbussola.a" $OBJS

# 2. Console program and tests.
$CC $FLAGS -static -s -o "$OUT/bussola-cli.exe" $(cat app/console/sources.txt) "$OUT/libbussola.a" $SYSLIBS
$CC $FLAGS -static -s -o "$OUT/test_core.exe" common/tests/test_core.c app/update/update.c app/update/sha256.c \
    windows/src/update_win.c "$OUT/libbussola.a" $SYSLIBS -lwinhttp

# 3. The window: sokol + Nuklear on Direct3D 11, the icon, the manifest.
$WINDRES windows/res/bussola.rc -O coff -o "$OBJ/bussola_res.o"
$CC -std=c11 -O2 -w -DSOKOL_D3D11 -D_WIN32_WINNT=0x0601 -c app/gui/sokol_impl.c -o "$OBJ/sokol_impl.o"
$CC -std=c11 -O2 -Wall -Wextra -DSOKOL_D3D11 -D_WIN32_WINNT=0x0601 -mwindows -static -s -o "$OUT/Bussola.exe" \
    app/gui/app.c app/gui/worker.c app/update/update.c app/update/sha256.c windows/src/update_win.c \
    "$OBJ/sokol_impl.o" "$OBJ/bussola_res.o" "$OUT/libbussola.a" $SYSLIBS -lwinhttp -ld3d11 -ldxgi -lgdi32 -lole32 -luser32 -lkernel32
echo "Built: windows/build/Bussola.exe (window) and bussola-cli.exe (console)"

# 4. Downloads: the zip for people, the two programs for the updater.
NAME="Bussola-$VER-windows-x64"
S="$OUT/$NAME"
rm -rf "$S"; mkdir -p "$S"
cp "$OUT/Bussola.exe" "$OUT/bussola-cli.exe" "$S/"
cp LICENSE "$S/LICENSE.txt"
cp windows/README.md "$S/README.txt"
(cd "$OUT" && rm -f "../dist/$NAME.zip" && zip -qr "../dist/$NAME.zip" "$NAME")
cp "$OUT/Bussola.exe" "windows/dist/$NAME.exe"
cp "$OUT/bussola-cli.exe" "windows/dist/bussola-cli-$VER-windows-x64.exe"
rm -rf "$S"
echo "Downloads: windows/dist/$NAME.zip (+ the .exe files for updates)"
