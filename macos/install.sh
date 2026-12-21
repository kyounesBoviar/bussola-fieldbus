#!/bin/sh
# Build and install Bussola on this Mac.
#   sh macos/install.sh              for you only: ~/Applications/Bussola.app, no password
#   sh macos/install.sh --system     for all users: /Applications/Bussola.app (asks for your password)
#   sh macos/install.sh --uninstall  remove it from both places
# The console program is linked as "bussola" (~/.local/bin, or /usr/local/bin
# with --system) to the copy inside the app, so updates from the app's
# "Check for updates" also update the console program.
# Your saved devices stay in ~/Library/Application Support/Bussola/devices.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
MODE=user
case "${1:-}" in
  "") ;;
  --system) MODE=system ;;
  --uninstall) MODE=uninstall ;;
  *) echo "usage: sh macos/install.sh [--system | --uninstall]"; exit 2 ;;
esac

if [ $MODE = uninstall ]; then
  rm -rf "$HOME/Applications/Bussola.app"
  rm -f "$HOME/.local/bin/bussola"
  if [ -e /Applications/Bussola.app ]; then sudo rm -rf /Applications/Bussola.app; fi
  if [ -e /usr/local/bin/bussola ] || [ -L /usr/local/bin/bussola ]; then sudo rm -f /usr/local/bin/bussola; fi
  echo "Removed. Saved devices were kept."
  exit 0
fi

if ! command -v cc >/dev/null 2>&1; then
  echo "A C compiler is needed: run  xcode-select --install  and try again."; exit 1
fi

if [ $MODE = system ]; then
  sh "$HERE/make-app.sh" /Applications
  sudo mkdir -p /usr/local/bin
  sudo ln -sf /Applications/Bussola.app/Contents/Resources/bussola /usr/local/bin/bussola
  echo "Console program: /usr/local/bin/bussola"
else
  sh "$HERE/make-app.sh" "$HOME/Applications"
  mkdir -p "$HOME/.local/bin"
  rm -f "$HOME/.local/bin/bussola"
  ln -s "$HOME/Applications/Bussola.app/Contents/Resources/bussola" "$HOME/.local/bin/bussola"
  echo "Console program: $HOME/.local/bin/bussola"
  case ":$PATH:" in
    *":$HOME/.local/bin:"*) ;;
    *) echo "Add it to your PATH once, then open a new Terminal window:"
       echo "  echo 'export PATH=\"\$HOME/.local/bin:\$PATH\"' >> ~/.zprofile" ;;
  esac
fi
echo "Open Bussola from Spotlight, Launchpad or the Applications folder; or type: bussola"
