#!/bin/sh
# Make the Linux downloads for this machine's architecture:
#   linux/dist/bussola-<version>-linux-<arch>.tar.gz   program + install.sh, any distribution
#   linux/dist/bussola_<version>_<arch>.deb            Debian, Ubuntu and derivatives (needs dpkg-deb)
# Usage: sh linux/make-dist.sh
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$HERE/.."
VER="$(sed -n 's/.*BUSSOLA_VERSION "\(.*\)".*/\1/p' "$ROOT/common/include/bs_version.h")"
# Prefer a static build with musl: one program that runs on any Linux of the
# same architecture, old distributions included, with no library to match.
# (Debian/Ubuntu: sudo apt install musl-tools.) Otherwise the system compiler.
if command -v musl-gcc >/dev/null 2>&1; then
  K="$HERE/build/kheaders"; rm -rf "$K"; mkdir -p "$K"
  for d in linux asm-generic; do ln -s "/usr/include/$d" "$K/$d"; done
  ln -s "/usr/include/$(uname -m)-linux-gnu/asm" "$K/asm" 2>/dev/null || ln -s /usr/include/asm "$K/asm"
  CC=musl-gcc EXTRA_CFLAGS="-static -s -isystem $K" sh "$HERE/build.sh" test
  LINK="static"
else
  sh "$HERE/build.sh" test
  LINK="glibc $(ldd --version 2>/dev/null | head -1 | sed 's/.* //') or newer"
fi
ARCH="$(uname -m)"
mkdir -p "$HERE/dist"

# Archive: the program, the installer, the licence and a short guide.
T="$HERE/build/bussola-$VER-linux-$ARCH"
rm -rf "$T"; mkdir -p "$T"
install -m 0755 "$HERE/build/bussola" "$T/bussola"
install -m 0755 "$HERE/install.sh" "$T/install.sh"
cp "$ROOT/LICENSE" "$T/LICENSE"
cp "$HERE/README.md" "$T/README.md"
tar -C "$HERE/build" -czf "$HERE/dist/bussola-$VER-linux-$ARCH.tar.gz" "bussola-$VER-linux-$ARCH"
rm -rf "$T"
echo "Archive: linux/dist/bussola-$VER-linux-$ARCH.tar.gz ($LINK)"

# Debian package, when dpkg-deb is available.
if command -v dpkg-deb >/dev/null 2>&1; then
  case "$ARCH" in x86_64) DARCH=amd64 ;; aarch64) DARCH=arm64 ;; armv7l) DARCH=armhf ;; *) DARCH="$ARCH" ;; esac
  P="$HERE/build/deb"
  rm -rf "$P"; mkdir -p "$P/DEBIAN" "$P/usr/bin" "$P/usr/share/doc/bussola"
  install -m 0755 "$HERE/build/bussola" "$P/usr/bin/bussola"
  install -m 0644 "$ROOT/LICENSE" "$P/usr/share/doc/bussola/copyright"
  cat > "$P/DEBIAN/control" <<EOF
Package: bussola
Version: $VER
Architecture: $DARCH
Maintainer: The Bussola authors <noreply@users.noreply.github.com>
Section: electronics
Priority: optional
Homepage: https://github.com/kyounesBoviar/bussola-fieldbus
Description: Bench tool for fieldbus devices
 Talks to devices under test over Modbus RTU, ASCII and TCP: lists serial
 ports and network interfaces, identifies a device, reads and writes
 registers, and keeps each device's settings in a private file.
EOF
  dpkg-deb --root-owner-group --build "$P" "$HERE/dist/bussola_${VER}_${DARCH}.deb" >/dev/null
  rm -rf "$P"
  echo "Package: linux/dist/bussola_${VER}_${DARCH}.deb"
fi
