#!/bin/sh
# Build Bussola for Linux. Needs only a C99 compiler (gcc or clang).
# Usage, from any folder:
#   sh linux/build.sh          core library + console program
#   sh linux/build.sh test     the same, then run the tests
#   sh linux/build.sh gui      also the window (needs X11 and OpenGL headers:
#                              libx11-dev libxi-dev libxcursor-dev libgl1-mesa-dev);
#                              on Linux the window is for testing, the console is the product
# Output in linux/build/: libbussola.a (the core), bussola, test programs, Bussola (window).
# CC and EXTRA_CFLAGS may be set, e.g. for a static build with musl (make-dist.sh does it).
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
TEST=0; GUI=0
for a in "$@"; do
  case "$a" in
    test) TEST=1 ;;
    gui) GUI=1 ;;
    *) echo "unknown option: $a"; exit 2 ;;
  esac
done
CC="${CC:-cc}"
cd "$HERE/.."                         # repository root; paths below are relative to it
OUT=linux/build
OBJ=$OUT/obj
mkdir -p "$OBJ"
FLAGS="-std=c99 -O2 -Wall -Wextra -Wconversion -Wno-sign-conversion -pedantic -D_DEFAULT_SOURCE ${EXTRA_CFLAGS:-}"
PLAT="linux/src/serial_linux.c linux/src/net_linux.c linux/src/enum_linux.c linux/src/sys_linux.c linux/src/files_linux.c"

# 1. The core: protocols, sessions, devices, discovery and this system's layer.
OBJS=""
for f in $(cat common/sources.txt) $PLAT; do
  o="$OBJ/$(echo "$f" | tr '/' '_' | sed 's/\.c$/.o/')"
  $CC $FLAGS -c "$f" -o "$o"
  OBJS="$OBJS $o"
done
rm -f "$OUT/libbussola.a"
ar rcs "$OUT/libbussola.a" $OBJS
LIB="$OUT/libbussola.a -lpthread -lm"

# 2. The programs, each linked with the core.
$CC $FLAGS -o "$OUT/bussola" $(cat app/console/sources.txt) $LIB
$CC $FLAGS -o "$OUT/test_core" common/tests/test_core.c app/update/update.c app/update/sha256.c linux/src/update_linux.c $LIB
$CC $FLAGS -o "$OUT/sim_slave" common/tests/sim_slave.c common/tests/sim_lib.c $LIB
$CC $FLAGS -o "$OUT/test_e2e" common/tests/test_e2e.c common/tests/sim_lib.c $LIB
echo "Built: linux/build/bussola (core: linux/build/libbussola.a)"

if [ $GUI -eq 1 ]; then
  GFLAGS="-std=c11 -O2 -Wall -Wextra -D_DEFAULT_SOURCE -DSOKOL_GLCORE ${EXTRA_CFLAGS:-}"
  $CC -std=c11 -O2 -w -D_DEFAULT_SOURCE -DSOKOL_GLCORE -c app/gui/sokol_impl.c -o "$OBJ/sokol_impl.o"
  $CC $GFLAGS -o "$OUT/Bussola" app/gui/app.c app/gui/worker.c app/update/update.c app/update/sha256.c \
      linux/src/update_linux.c "$OBJ/sokol_impl.o" $LIB -lX11 -lXi -lXcursor -lGL -ldl
  echo "Built: linux/build/Bussola (window)"
fi

if [ $TEST -eq 1 ]; then
  "$OUT/test_core"
  "$OUT/test_e2e"
fi
