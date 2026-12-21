# Bussola for Linux

Works on any maintained distribution; needs only the C library.

## Install

From a release download:

```sh
sudo apt install ./bussola_<version>_amd64.deb      # Debian, Ubuntu and derivatives
# or, any distribution:
tar xzf bussola-<version>-linux-x86_64.tar.gz
sh bussola-<version>-linux-x86_64/install.sh        # in ~/.local/bin, no root
```

From the source (needs `gcc` or `clang`):

```sh
sh linux/install.sh            # for you only, in ~/.local/bin, no root
sh linux/install.sh --system   # for all users, in /usr/local/bin (sudo)
bussola                        # start it
```

To open serial ports your user must be in the port's group (`dialout` on
Debian/Ubuntu, `uucp` on Arch); the installer tells you the command. Never run
Bussola as root.

`sh linux/install.sh --uninstall` removes the program and keeps your saved
devices.

## Build only, and the downloads

```sh
sh linux/build.sh              # -> linux/build/bussola
sh linux/build.sh test         # build and run the tests
sh linux/build.sh gui          # also the window program (needs libx11-dev libxi-dev libxcursor-dev libgl-dev)
sh linux/make-dist.sh          # -> linux/dist/: .tar.gz and, with dpkg-deb, .deb
```

## Security

- Opens ports with `O_NOCTTY | O_CLOEXEC`, one program at a time (`TIOCEXCL`
  and `flock`); lists them from `/sys/class/tty`, with stable names from
  `/dev/serial/by-id`.
- Saved devices: `~/.config/bussola/devices` (or `$XDG_CONFIG_HOME`), folder
  0700, files 0600.

## Folder

| Path | Content |
|---|---|
| `src/` | Linux code: serial ports, network, port listing, clock, threads, files, update check |
| `build.sh`, `install.sh`, `make-dist.sh` | build, install, package |
| `build/`, `dist/` | made by the scripts; not kept in Git |

Shared code: `../common` (core library) and `../app` (programs). The
window program builds on Linux for testing; downloads stay console only, and
updates come as a new `.deb` or `.tar.gz`.
