# Changelog

## 0.1.0, layout of 21 December 2026

- One folder per system: `windows/`, `linux/`, `macos/`, each with `src/`,
  build, install and package scripts; shared code moved to `common/`.
- Downloads: Windows zip with a self-contained `bussola.exe`; Linux `.deb`
  and `.tar.gz` with a static program; macOS universal `.pkg`.
- GitHub builds keep each system's download for 30 days.
- macOS: the test simulator defines `_DARWIN_C_SOURCE` (`cfmakeraw`).
- Logo and icon in `assets/logo/`.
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
