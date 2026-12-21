#!/bin/sh
# Build and install Bussola on Linux.
#   sh linux/install.sh              install for you only: ~/.local/bin (no root)
#   sh linux/install.sh --system     install for all users: /usr/local/bin (uses sudo)
#   sh linux/install.sh --uninstall  remove it from both places
# Your saved devices stay in ~/.config/bussola/devices.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
MODE=user
case "${1:-}" in
  "") ;;
  --system) MODE=system ;;
  --uninstall) MODE=uninstall ;;
  *) echo "usage: sh linux/install.sh [--system | --uninstall]"; exit 2 ;;
esac

if [ $MODE = uninstall ]; then
  rm -f "$HOME/.local/bin/bussola"
  if [ -e /usr/local/bin/bussola ]; then sudo rm -f /usr/local/bin/bussola; fi
  echo "Removed. Saved devices were kept."
  exit 0
fi

if [ -x "$HERE/bussola" ]; then
  BIN="$HERE/bussola"                      # ready-built copy, from a release archive
else
  command -v cc >/dev/null 2>&1 || { echo "A C compiler is needed (e.g. sudo apt install gcc)."; exit 1; }
  sh "$HERE/build.sh" test
  BIN="$HERE/build/bussola"
fi

if [ $MODE = system ]; then
  sudo install -m 0755 "$BIN" /usr/local/bin/bussola
  echo "Installed: /usr/local/bin/bussola"
else
  mkdir -p "$HOME/.local/bin"
  install -m 0755 "$BIN" "$HOME/.local/bin/bussola"
  echo "Installed: $HOME/.local/bin/bussola"
  case ":$PATH:" in
    *":$HOME/.local/bin:"*) ;;
    *) echo "Add ~/.local/bin to your PATH (most distributions do it at the next login)." ;;
  esac
fi
# Serial ports belong to a group (dialout on Debian/Ubuntu, uucp on Arch); never run as root.
G="$(stat -c %G /dev/ttyS0 2>/dev/null || echo dialout)"
if ! id -nG | tr ' ' '\n' | grep -qx "$G"; then
  echo "To open serial ports, join the $G group once, then log out and in:"
  echo "  sudo usermod -aG $G $USER"
fi
echo "Run it with:  bussola"
