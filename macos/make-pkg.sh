#!/bin/sh
# Make a macOS installer package (.pkg) that puts bussola in /usr/local/bin.
# Run on a Mac with the Command Line Tools:  sh macos/make-pkg.sh
# Output: macos/dist/Bussola-<version>-macOS-universal.pkg
# The program is universal (Apple Silicon + Intel, macOS 10.13 or newer).
# The package is not signed with an Apple Developer ID: on another Mac,
# open it with right-click > Open the first time. Built on your own Mac,
# it opens normally.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
VER="$(sed -n 's/.*BUSSOLA_VERSION "\(.*\)".*/\1/p' "$HERE/../common/include/bs_version.h")"
sh "$HERE/build.sh" universal test
STAGE="$HERE/build/pkgroot"
rm -rf "$STAGE"
mkdir -p "$STAGE/usr/local/bin" "$HERE/dist"
install -m 0755 "$HERE/build/bussola" "$STAGE/usr/local/bin/bussola"
pkgbuild --root "$STAGE" --identifier io.github.kyounesboviar.bussola \
  --version "$VER" --install-location / \
  "$HERE/dist/Bussola-$VER-macOS-universal.pkg"
rm -rf "$STAGE"
echo "Package: macos/dist/Bussola-$VER-macOS-universal.pkg"
