#!/bin/sh
# Build Bussola on Linux without CMake. Needs only a C99 compiler (gcc or clang).
# Usage: sh platform/linux/build.sh        (from the repository root)
#        sh platform/linux/build.sh test   (build and run the tests)
set -e
cd "$(dirname "$0")/../.."
CC="${CC:-cc}"
OUT=build/linux
mkdir -p "$OUT"
FLAGS="-std=c99 -O2 -Wall -Wextra -Wconversion -Wno-sign-conversion -pedantic -D_DEFAULT_SOURCE"
CORE="$(grep -v '^cli/' scripts/sources.txt | tr '\n' ' ')"
CLI="$(grep '^cli/' scripts/sources.txt | tr '\n' ' ')"
PLAT="platform/linux/serial_linux.c platform/linux/net_linux.c platform/linux/enum_linux.c platform/linux/sys_linux.c platform/linux/files_linux.c"
$CC $FLAGS -o "$OUT/bussola" $CORE $PLAT $CLI -lm
$CC $FLAGS -o "$OUT/test_core" tests/test_core.c $CORE $PLAT -lm
$CC $FLAGS -o "$OUT/sim_slave" tests/sim_slave.c tests/sim_lib.c $CORE $PLAT -lm
$CC $FLAGS -o "$OUT/test_e2e" tests/test_e2e.c tests/sim_lib.c $CORE $PLAT -lm
echo "Built: $OUT/bussola"
if [ "$1" = "test" ]; then
  "$OUT/test_core"
  "$OUT/test_e2e"
fi
