#!/bin/sh
# Build Bussola for macOS. Needs only Apple's Command Line Tools
# (xcode-select --install); nothing else is installed.
# Usage, from any folder:
#   sh macos/build.sh             core library + console program, for this Mac
#   sh macos/build.sh test        the same, then run the tests
#   sh macos/build.sh gui         also the window program (Metal)
#   sh macos/build.sh universal   Apple Silicon + Intel in each program
# Options combine: sh macos/build.sh gui test
# Output in macos/build/: libbussola.a (the core), bussola, Bussola (window), tests.
# make-app.sh puts the window program, the console program and the icon
# into Bussola.app.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
UNIVERSAL=0; TEST=0; GUI=0
for a in "$@"; do
  case "$a" in
    universal) UNIVERSAL=1 ;;
    test) TEST=1 ;;
    gui) GUI=1 ;;
    *) echo "unknown option: $a"; exit 2 ;;
  esac
done
CC="${CC:-cc}"
cd "$HERE/.."                         # repository root; paths below are relative to it
OUT=macos/build
OBJ=$OUT/obj
rm -rf "$OBJ"; mkdir -p "$OBJ"
# Apple Silicon starts at macOS 11; an Intel or universal build reaches back to 10.13.
if [ "$(uname -m)" = "arm64" ] && [ $UNIVERSAL -eq 0 ]; then MIN=11.0; else MIN=10.13; fi
ARCH=""
if [ $UNIVERSAL -eq 1 ]; then ARCH="-arch arm64 -arch x86_64"; fi
FLAGS="-std=c99 -O2 -Wall -Wextra -Wconversion -Wno-sign-conversion -pedantic -mmacosx-version-min=$MIN $ARCH"
PLAT="macos/src/serial_macos.c macos/src/net_macos.c macos/src/enum_macos.c macos/src/sys_macos.c macos/src/files_macos.c"

# 1. The core: protocols, sessions, devices, discovery and this system's layer.
OBJS=""
for f in $(cat common/sources.txt) $PLAT; do
  o="$OBJ/$(echo "$f" | tr '/' '_' | sed 's/\.c$/.o/')"
  $CC $FLAGS -c "$f" -o "$o"
  OBJS="$OBJS $o"
done
rm -f "$OUT/libbussola.a"
ar rcs "$OUT/libbussola.a" $OBJS
LIB="$OUT/libbussola.a"

# 2. The programs, each linked with the core.
$CC $FLAGS -o "$OUT/bussola" $(cat app/console/sources.txt) $LIB
$CC $FLAGS -o "$OUT/test_core" common/tests/test_core.c app/update/update.c app/update/sha256.c macos/src/update_macos.c $LIB
$CC $FLAGS -o "$OUT/sim_slave" common/tests/sim_slave.c common/tests/sim_lib.c $LIB
$CC $FLAGS -o "$OUT/test_e2e" common/tests/test_e2e.c common/tests/sim_lib.c $LIB
echo "Built: macos/build/bussola (core: macos/build/libbussola.a)"

# 3. The window: sokol + Nuklear on Metal (sokol_impl.m is Objective-C with ARC).
if [ $GUI -eq 1 ]; then
  GFLAGS="-std=c11 -O2 -Wall -Wextra -mmacosx-version-min=$MIN $ARCH -DSOKOL_METAL"
  $CC -x objective-c -fobjc-arc -O2 -w -mmacosx-version-min=$MIN $ARCH -DSOKOL_METAL \
      -c app/gui/sokol_impl.m -o "$OBJ/sokol_impl.o"
  $CC $GFLAGS -o "$OUT/Bussola" app/gui/app.c app/gui/worker.c app/update/update.c app/update/sha256.c \
      macos/src/update_macos.c "$OBJ/sokol_impl.o" $LIB \
      -framework Cocoa -framework QuartzCore -framework Metal -framework MetalKit
  echo "Built: macos/build/Bussola (window)"
fi

if [ $TEST -eq 1 ]; then
  "$OUT/test_core"
  "$OUT/test_e2e"
fi
