# Changelog

## 0.2.1

- Fixed: Bussola no longer quits with an error report when its window is
  closed.
- Fixed: "Check for updates" says plainly when no release exists yet,
  instead of "the download failed".
- The installer closes a running Bussola before replacing it.
- README: the logo is readable on GitHub's dark theme.

## 0.2.0

- Window program with the Bussola logo, for macOS (Apple Silicon) and
  Windows (64-bit); Linux builds it too. Saved devices are listed by family;
  connect, read and write registers, poll them, plot a trend, send raw
  frames, see the trace and statistics, create and identify new devices.
- Updates from GitHub: the program checks the latest release, shows its
  notes, downloads the files of its own system, checks each one's SHA-256
  and replaces itself, then restarts. Check by hand, or at every start.
- Bus work runs on its own thread, so the window never freezes; a lost port
  disconnects with a message instead of stopping the program.
- Code split: `common/` is the core library only; programs are in `app/`
  (`console/`, `gui/`, `update/`); third-party code in `third_party/`.
- Releases are built and published by GitHub when a version tag is pushed
  (docs/RELEASING.md).
- Simulator: register 90 oscillates, register 91 counts.

## 0.1.1 - layout of 21 December 2026

- One folder per system: `windows/`, `linux/`, `macos/`, each with `src/`,
  build, install and package scripts; shared code moved to `common/`.
- Downloads: Windows zip with a self-contained `bussola.exe`; Linux `.deb`
  and `.tar.gz` with a static program; macOS universal `.pkg`.
- GitHub builds keep each system's download for 30 days.
- macOS: the test simulator defines `_DARWIN_C_SOURCE` (`cfmakeraw`).
- Logo and icon in `assets/logo/`.
- macOS: Bussola.app with the icon, in Spotlight, Launchpad and the Dock
  (`macos/make-app.sh`; installed by `install.sh` and the `.pkg`).
- Console screens fit 78 columns (home folder shown as ~); the macOS app
  opens a 100 x 34 Terminal window titled Bussola.
- Port list: system serial ports (Bluetooth, debug, Wi-Fi debug) marked not
  usable; network list shows IPv4 on real interfaces only, without VPN
  tunnels, bridges or IPv6 link-local addresses.

## 0.1.0 - 2026-12-21

First version.

- Modbus family: RTU, ASCII and TCP framings in separate folders over one
  common PDU layer; functions 03, 04, 06, 16; raw frames with or without the
  check added.
- Session state machine with retries, silence and timeout handling, echo
  removal for 2-wire adapters, statistics and frame trace.
- Catalog of families, protocols and media with limits and their sources:
  RS-232, RS-422, RS-485 2- and 4-wire, Ethernet, 10BASE-T1L, T1S, T1M.
- Discovery: serial ports and network interfaces on each system; Modbus
  identification of speed, parity and unit.
- Devices under test saved as JSON with the port per system and the system
  they were saved on.
- Console interface identical on macOS, Linux and Windows.
- Platform folders for macOS, Linux and Windows.
- Tests with published vectors; end-to-end tests against a simulator.
- Technical report in LaTeX, English and Italian.
