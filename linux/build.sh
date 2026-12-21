#!/bin/sh
# Build Bussola for Linux. Needs only a C99 compiler (gcc or clang).
# Usage, from any folder:
#   sh linux/build.sh          build
#   sh linux/build.sh test     build, then run the tests
# CC and EXTRA_CFLAGS may be set, e.g. for a static build with musl (make-dist.sh does it).
# Output: linux/build/bussola (and the test programs beside it).
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
TEST=0
for a in "$@"; do
  case "$a" in
    test) TEST=1 ;;
    *) echo "unknown option: $a"; exit 2 ;;
  esac
done
CC="${CC:-cc}"
mkdir -p "$HERE/build"
cd "$HERE/../common"            # shared code; paths below are relative to it
OUT=../linux/build
FLAGS="-std=c99 -O2 -Wall -Wextra -Wconversion -Wno-sign-conversion -pedantic -D_DEFAULT_SOURCE ${EXTRA_CFLAGS:-}"
CORE="$(grep -v '^cli/' sources.txt | tr '\n' ' ')"
CLI="$(grep '^cli/' sources.txt | tr '\n' ' ')"
PLAT="../linux/src/serial_linux.c ../linux/src/net_linux.c ../linux/src/enum_linux.c ../linux/src/sys_linux.c ../linux/src/files_linux.c"
$CC $FLAGS -o "$OUT/bussola" $CORE $PLAT $CLI -lm
$CC $FLAGS -o "$OUT/test_core" tests/test_core.c $CORE $PLAT -lm
$CC $FLAGS -o "$OUT/sim_slave" tests/sim_slave.c tests/sim_lib.c $CORE $PLAT -lm
$CC $FLAGS -o "$OUT/test_e2e" tests/test_e2e.c tests/sim_lib.c $CORE $PLAT -lm
echo "Built: linux/build/bussola"
if [ $TEST -eq 1 ]; then
  "$OUT/test_core"
  "$OUT/test_e2e"
fi
