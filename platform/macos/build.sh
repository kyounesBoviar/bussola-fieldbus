#!/bin/sh
# Build Bussola on macOS without CMake. Needs the Command Line Tools
# (xcode-select --install); no Homebrew, no other package.
# Usage: sh platform/macos/build.sh            native architecture
#        sh platform/macos/build.sh universal  arm64 + x86_64 in one binary (Xcode 12 or newer)
#        sh platform/macos/build.sh test       build and run the tests
set -e
cd "$(dirname "$0")/../.."
CC="${CC:-cc}"
OUT=build/macos
mkdir -p "$OUT"
# Apple Silicon starts at macOS 11; Intel builds reach back to 10.13.
if [ "$(uname -m)" = "arm64" ] && [ "$1" != "universal" ]; then MIN=11.0; else MIN=10.13; fi
FLAGS="-std=c99 -O2 -Wall -Wextra -Wconversion -Wno-sign-conversion -pedantic -mmacosx-version-min=$MIN"
if [ "$1" = "universal" ]; then FLAGS="$FLAGS -arch arm64 -arch x86_64"; fi
CORE="$(grep -v '^cli/' scripts/sources.txt | tr '\n' ' ')"
CLI="$(grep '^cli/' scripts/sources.txt | tr '\n' ' ')"
PLAT="platform/macos/serial_macos.c platform/macos/net_macos.c platform/macos/enum_macos.c platform/macos/sys_macos.c platform/macos/files_macos.c"
$CC $FLAGS -o "$OUT/bussola" $CORE $PLAT $CLI
$CC $FLAGS -o "$OUT/test_core" tests/test_core.c $CORE $PLAT
$CC $FLAGS -o "$OUT/sim_slave" tests/sim_slave.c tests/sim_lib.c $CORE $PLAT
$CC $FLAGS -o "$OUT/test_e2e" tests/test_e2e.c tests/sim_lib.c $CORE $PLAT
echo "Built: $OUT/bussola"
if [ "$1" = "test" ]; then
  "$OUT/test_core"
  "$OUT/test_e2e"
fi
