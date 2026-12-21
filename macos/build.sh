#!/bin/sh
# Build Bussola for macOS. Needs only Apple's Command Line Tools
# (xcode-select --install); nothing else is installed.
# Usage, from any folder:
#   sh macos/build.sh             this Mac's architecture
#   sh macos/build.sh universal   Apple Silicon + Intel in one program
#   sh macos/build.sh test        build, then run the tests
# Output: macos/build/bussola (and the test programs beside it).
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
UNIVERSAL=0; TEST=0
for a in "$@"; do
  case "$a" in
    universal) UNIVERSAL=1 ;;
    test) TEST=1 ;;
    *) echo "unknown option: $a"; exit 2 ;;
  esac
done
CC="${CC:-cc}"
mkdir -p "$HERE/build"
cd "$HERE/../common"            # shared code; paths below are relative to it
OUT=../macos/build
# Apple Silicon starts at macOS 11; an Intel or universal build reaches back to 10.13.
if [ "$(uname -m)" = "arm64" ] && [ $UNIVERSAL -eq 0 ]; then MIN=11.0; else MIN=10.13; fi
FLAGS="-std=c99 -O2 -Wall -Wextra -Wconversion -Wno-sign-conversion -pedantic -mmacosx-version-min=$MIN"
if [ $UNIVERSAL -eq 1 ]; then FLAGS="$FLAGS -arch arm64 -arch x86_64"; fi
CORE="$(grep -v '^cli/' sources.txt | tr '\n' ' ')"
CLI="$(grep '^cli/' sources.txt | tr '\n' ' ')"
PLAT="../macos/src/serial_macos.c ../macos/src/net_macos.c ../macos/src/enum_macos.c ../macos/src/sys_macos.c ../macos/src/files_macos.c"
$CC $FLAGS -o "$OUT/bussola" $CORE $PLAT $CLI
$CC $FLAGS -o "$OUT/test_core" tests/test_core.c $CORE $PLAT
$CC $FLAGS -o "$OUT/sim_slave" tests/sim_slave.c tests/sim_lib.c $CORE $PLAT
$CC $FLAGS -o "$OUT/test_e2e" tests/test_e2e.c tests/sim_lib.c $CORE $PLAT
echo "Built: macos/build/bussola"
if [ $TEST -eq 1 ]; then
  "$OUT/test_core"
  "$OUT/test_e2e"
fi
