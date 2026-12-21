#!/bin/sh
# Make a macOS installer package (.pkg) for other Macs: Bussola.app in
# /Applications and the console program in /usr/local/bin.
# Run on a Mac with the Command Line Tools:  sh macos/make-pkg.sh [universal]
# Output: macos/dist/Bussola-<version>-macOS-<arch>.pkg
# The package is not signed with an Apple Developer ID: on another Mac,
# open it with right-click > Open the first time. Built on your own Mac,
# it opens normally. An app installed this way, in /Applications, is
# updated by installing the new .pkg (the app tells you when one exists).
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
VER="$(sed -n 's/.*BUSSOLA_VERSION "\(.*\)".*/\1/p' "$HERE/../common/include/bs_version.h")"
A="$(uname -m)"; [ "${1:-}" = "universal" ] && A="universal"
sh "$HERE/make-app.sh" --build-only "${1:-}"
STAGE="$HERE/build/pkgroot"
rm -rf "$STAGE"
mkdir -p "$STAGE/usr/local/bin" "$STAGE/Applications" "$HERE/dist"
ditto "$HERE/build/Bussola.app" "$STAGE/Applications/Bussola.app"
install -m 0755 "$HERE/build/bussola" "$STAGE/usr/local/bin/bussola"
rm -rf "$HERE/build/Bussola.app"   # one copy only, or Spotlight lists it twice
pkgbuild --root "$STAGE" --identifier io.github.kyounesboviar.bussola \
  --version "$VER" --install-location / \
  "$HERE/dist/Bussola-$VER-macOS-$A.pkg"
rm -rf "$STAGE"
echo "Package: macos/dist/Bussola-$VER-macOS-$A.pkg"
