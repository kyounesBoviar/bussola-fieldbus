# Bussola for macOS

Bussola.app: a window with the Bussola logo, for Apple Silicon Macs on
macOS 11 or newer. The console program `bussola` is inside the app and is
linked into your PATH by the installer. Intel Macs: build with `universal`.

## Install

Needs Apple's Command Line Tools once (`xcode-select --install`); nothing else.

```sh
sh macos/install.sh            # ~/Applications/Bussola.app + ~/.local/bin/bussola, no password
sh macos/install.sh --system   # /Applications + /usr/local/bin, for all users (password)
sh macos/install.sh --uninstall
```

Open Bussola from Spotlight, Launchpad or the Dock. Keep the per-user
install (no `--system`): only there can the app update itself.

## Updates

In the sidebar: **Check for updates**, and **Check when Bussola starts**.
When a newer release is on GitHub, the update screen shows its notes;
**Update and restart** downloads `Bussola-<version>-macOS-arm64.zip`,
checks its SHA-256, replaces the app and opens the new one. The console
program updates with it. See `../docs/RELEASING.md` to publish a version.

## Build only, and the downloads

```sh
sh macos/build.sh              # core library + console: macos/build/bussola
sh macos/build.sh gui test     # + the window program, then the tests
sh macos/make-app.sh --build-only   # macos/build/Bussola.app
sh macos/make-app.sh --zip     # macos/dist/Bussola-<version>-macOS-arm64.zip (the update file)
sh macos/make-pkg.sh           # macos/dist/Bussola-<version>-macOS-arm64.pkg
```

The app is signed ad hoc (no Apple Developer ID): a copy downloaded with a
browser on another Mac opens the first time with right-click > Open. Built
on your own Mac, or updated from inside the app, it opens normally.

## Security

- Opens only `/dev/cu.*` ports (never `/dev/tty.*`), one program at a time
  (`TIOCEXCL` and `flock`), and never asks for administrator rights to run.
- A USB adapter whose driver is a system extension must be allowed once in
  System Settings > Privacy & Security.
- Saved devices: `~/Library/Application Support/Bussola/devices`, folder 0700,
  files 0600. Settings: `settings.json` next to that folder.
- Updates: `../docs/SECURITY.md`.

## Folder

| Path | Content |
|---|---|
| `src/` | macOS code: serial ports, network, port listing, clock, threads, files, updates |
| `build.sh`, `make-app.sh`, `install.sh`, `make-pkg.sh` | build, app, install, package |
| `build/`, `dist/` | made by the scripts; not kept in Git |

Shared code: `../common` (core library) and `../app` (programs).
