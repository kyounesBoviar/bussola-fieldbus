#!/bin/sh
# Build and install Bussola on this Mac.
#   sh macos/install.sh              install for you only: ~/.local/bin (no password)
#   sh macos/install.sh --system     install for all users: /usr/local/bin (asks for your password)
#   sh macos/install.sh --uninstall  remove it from both places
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
  rm -f "$HOME/.local/bin/bussola"
  if [ -e /usr/local/bin/bussola ]; then sudo rm -f /usr/local/bin/bussola; fi
  echo "Removed. Saved devices were kept."
  exit 0
fi

if ! command -v cc >/dev/null 2>&1; then
  echo "A C compiler is needed: run  xcode-select --install  and try again."; exit 1
fi
sh "$HERE/build.sh" test

if [ $MODE = system ]; then
  sudo mkdir -p /usr/local/bin
  sudo install -m 0755 "$HERE/build/bussola" /usr/local/bin/bussola
  echo "Installed: /usr/local/bin/bussola"
else
  mkdir -p "$HOME/.local/bin"
  install -m 0755 "$HERE/build/bussola" "$HOME/.local/bin/bussola"
  echo "Installed: $HOME/.local/bin/bussola"
  case ":$PATH:" in
    *":$HOME/.local/bin:"*) ;;
    *) echo "Add it to your PATH once, then open a new Terminal window:"
       echo "  echo 'export PATH=\"\$HOME/.local/bin:\$PATH\"' >> ~/.zprofile" ;;
  esac
fi
echo "Run it with:  bussola"
