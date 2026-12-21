# Bussola for macOS

Works on Apple Silicon and Intel Macs, macOS 10.13 or newer.

## Install

Needs Apple's Command Line Tools once (`xcode-select --install`); nothing else.

```sh
sh macos/install.sh            # for you only, in ~/.local/bin, no password
sh macos/install.sh --system   # for all users, in /usr/local/bin
bussola                        # start it
```

`sh macos/install.sh --uninstall` removes the program and keeps your saved
devices.

Or build an installer package to give to colleagues:

```sh
sh macos/make-pkg.sh           # -> macos/dist/Bussola-<version>-macOS-universal.pkg
```

The package is not signed with an Apple Developer ID, so on another Mac it
opens with right-click › Open the first time.

## Build only

```sh
sh macos/build.sh              # -> macos/build/bussola
sh macos/build.sh test         # build and run the tests
sh macos/build.sh universal    # Apple Silicon + Intel in one program
```

## Security

- Opens only `/dev/cu.*` ports (never `/dev/tty.*`), one program at a time
  (`TIOCEXCL` and `flock`), and never asks for administrator rights to run.
- A USB adapter whose driver is a system extension must be allowed once in
  System Settings › Privacy & Security.
- Saved devices: `~/Library/Application Support/Bussola/devices`, folder 0700,
  files 0600.

## Folder

| Path | Content |
|---|---|
| `src/` | macOS code: serial ports, network, port listing, clock, files |
| `build.sh`, `install.sh`, `make-pkg.sh` | build, install, package |
| `build/`, `dist/` | made by the scripts; not kept in Git |

The code shared by all systems is in `../common`.
