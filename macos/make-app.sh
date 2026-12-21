#!/bin/sh
# Make Bussola.app: the window program with its icon, and the console program
# inside it (Contents/Resources/bussola), so both update together.
# Usage:
#   sh macos/make-app.sh                 build and install in ~/Applications (no password)
#   sh macos/make-app.sh /Applications   build and install for all users (asks for your password)
#   sh macos/make-app.sh --build-only    build macos/build/Bussola.app only
#   sh macos/make-app.sh --zip           build, then macos/dist/Bussola-<version>-macOS-<arch>.zip
#                                        (the download and the file the updater fetches)
# Add "universal" as a second word for Apple Silicon + Intel.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$HERE/.."
DEST="${1:-$HOME/Applications}"
EXTRA="${2:-}"
VER="$(sed -n 's/.*BUSSOLA_VERSION "\(.*\)".*/\1/p' "$ROOT/common/include/bs_version.h")"
sh "$HERE/build.sh" gui test $EXTRA

APP="$HERE/build/Bussola.app"
rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
install -m 0755 "$HERE/build/Bussola" "$APP/Contents/MacOS/Bussola"
install -m 0755 "$HERE/build/bussola" "$APP/Contents/Resources/bussola"

cat > "$APP/Contents/Info.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleName</key><string>Bussola</string>
  <key>CFBundleDisplayName</key><string>Bussola</string>
  <key>CFBundleIdentifier</key><string>io.github.kyounesboviar.bussola</string>
  <key>CFBundleExecutable</key><string>Bussola</string>
  <key>CFBundleIconFile</key><string>Bussola</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleShortVersionString</key><string>$VER</string>
  <key>CFBundleVersion</key><string>$VER</string>
  <key>LSMinimumSystemVersion</key><string>11.0</string>
  <key>NSHighResolutionCapable</key><true/>
  <key>LSApplicationCategoryType</key><string>public.app-category.developer-tools</string>
  <key>NSHumanReadableCopyright</key><string>MIT licence, the Bussola authors</string>
</dict>
</plist>
EOF

# Icon: the logo's PNG sizes, gathered into an .icns with Apple's iconutil.
L="$ROOT/assets/logo"
S="$HERE/build/Bussola.iconset"
rm -rf "$S"; mkdir -p "$S"
cp "$L/bussola-icon-16.png"   "$S/icon_16x16.png"
cp "$L/bussola-icon-32.png"   "$S/icon_16x16@2x.png"
cp "$L/bussola-icon-32.png"   "$S/icon_32x32.png"
cp "$L/bussola-icon-64.png"   "$S/icon_32x32@2x.png"
cp "$L/bussola-icon-128.png"  "$S/icon_128x128.png"
cp "$L/bussola-icon-256.png"  "$S/icon_128x128@2x.png"
cp "$L/bussola-icon-256.png"  "$S/icon_256x256.png"
cp "$L/bussola-icon-512.png"  "$S/icon_256x256@2x.png"
cp "$L/bussola-icon-512.png"  "$S/icon_512x512.png"
cp "$L/bussola-icon-1024.png" "$S/icon_512x512@2x.png"
iconutil -c icns "$S" -o "$APP/Contents/Resources/Bussola.icns"
rm -rf "$S"

# Ad-hoc signature for the whole bundle: Apple Silicon runs only signed code.
codesign --force --deep --sign - "$APP" >/dev/null
echo "Built: macos/build/Bussola.app"

case "$DEST" in
  --build-only) exit 0 ;;
  --zip)
    A="$(uname -m)"; [ -n "$EXTRA" ] && A="universal"
    mkdir -p "$HERE/dist"
    Z="$HERE/dist/Bussola-$VER-macOS-$A.zip"
    rm -f "$Z"
    ditto -c -k --sequesterRsrc --keepParent "$APP" "$Z"
    rm -rf "$APP"
    echo "Download: macos/dist/Bussola-$VER-macOS-$A.zip"
    exit 0 ;;
esac

# A running copy must quit first: replacing the files of a signed program
# while it runs makes macOS stop it ("quit unexpectedly").
if pgrep -x Bussola >/dev/null 2>&1; then
  echo "Closing the running Bussola before replacing it..."
  osascript -e 'quit app "Bussola"' >/dev/null 2>&1 || true
  n=0
  while pgrep -x Bussola >/dev/null 2>&1 && [ $n -lt 50 ]; do sleep 0.1; n=$((n+1)); done
  pkill -x Bussola 2>/dev/null || true
fi
SUDO=""
if [ -d "$DEST" ] && [ ! -w "$DEST" ]; then SUDO="sudo"; fi
$SUDO mkdir -p "$DEST"
$SUDO rm -rf "$DEST/Bussola.app"
$SUDO ditto "$APP" "$DEST/Bussola.app"
rm -rf "$APP"                        # one copy only, or Spotlight lists it twice
echo "Installed: $DEST/Bussola.app (Spotlight and Launchpad show it within a minute)"
