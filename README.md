<p align="center">
  <img src="assets/logo/bussola-logo.svg#gh-light-mode-only" alt="Bussola, bench tool for fieldbus devices" width="560">
  <img src="assets/logo/bussola-logo-dark.svg#gh-dark-mode-only" alt="Bussola, bench tool for fieldbus devices" width="560">
</p>

# Bussola

Bench tool for fieldbus devices under test. Version 0.2 covers the **Modbus**
family (RTU, ASCII, TCP) over RS-232, RS-422, RS-485 (2- and 4-wire),
Ethernet and single-pair Ethernet (10BASE-T1L, T1S, T1M).

- **Window program** with the logo, for **macOS** (Apple Silicon) and
  **Windows** (64-bit): save your devices, connect, read and write registers,
  poll them with a trend chart, send raw frames, watch the trace.
- **Console program** for the same work on macOS, Windows and **Linux**.
- **Updates from GitHub** inside the program: no reinstalling after a fix.

*Bussola* is Italian for compass.

## What it does

- Lists the serial ports and network interfaces of the computer, and says
  which ones you may open and why not.
- Identifies the settings a Modbus device answers on (speed, parity, unit).
- Describes a **device under test**: family, protocol, medium (with the limits
  of that medium, each with its source), port, parameters, name, register
  map. Devices are saved and listed by family.
- Talks to it: read, write, poll, raw frames, address scan, register values
  decoded with type, scale, unit and word order, statistics and a frame
  trace. A lost adapter disconnects cleanly with a message.

## Get it

| System | Download from the [releases](../../releases) | From the source |
|---|---|---|
| **macOS** 11+, Apple Silicon | `Bussola-<version>-macOS-arm64.zip`: unzip, move Bussola.app to Applications in your home folder; or the `.pkg` | `sh macos/install.sh` (Command Line Tools) |
| **Windows** 7+, 64-bit | `Bussola-<version>-windows-x64.zip`: unzip into your Documents, run `Bussola.exe` (no installation, no admin rights) | `windows\build.bat` (Visual Studio 2019+ or MinGW-w64) |
| **Linux**, any distribution (console) | `bussola_<version>_amd64.deb` or `bussola-<version>-linux-x86_64.tar.gz` | `sh linux/install.sh` (gcc or clang) |

Details, security notes and uninstalling: [`macos/`](macos/README.md),
[`windows/`](windows/README.md), [`linux/`](linux/README.md).

## Updates

**Check for updates** in the sidebar (or tick *Check when Bussola starts*)
reads the latest GitHub release. If it is newer, Bussola shows what changed;
**Update and restart** downloads the files for your system, checks their
SHA-256, replaces itself and starts again. Nothing is checked or installed
unless you ask. To publish a version: [`docs/RELEASING.md`](docs/RELEASING.md)
(change the version, push a tag `vX.Y.Z`; GitHub builds and publishes).

## Build and test

```sh
sh macos/build.sh gui test     # macOS: core, console, window, tests
sh linux/build.sh gui test     # Linux
windows\build.bat test         # Windows
```

With CMake 3.10+: `cmake -S . -B cmake-build -DBUSSOLA_GUI=ON && cmake --build cmake-build`.

Try it without hardware (macOS, Linux): run `<system>/build/sim_slave 2` in one
terminal; it prints a port name. In Bussola, make a device on that port with
unit 2; registers 90 (oscillation) and 91 (counter) change by themselves.

## Where things are

```
common/         the core library, no operating-system calls: libbussola.a
  include/      public header (bussola.h) and version (bs_version.h)
  core/         catalog/ session/ registry/ link/ codec/ util/
  families/     modbus/ (common/ rtu/ ascii/ tcp/); terminal/ monitor/ can/ planned
  discovery/    port listing and protocol identification
  platform/     platform.h: the contract each system folder fulfils
  tests/        unit tests, end-to-end tests, simulator
app/            the programs, built on the core
  console/      console program (bussola, bussola-cli.exe on Windows)
  gui/          window program (Bussola): sokol + Nuklear, bus worker thread
  update/       update check and install: manifest, SHA-256, version compare
macos/          macOS:   src/, build.sh, make-app.sh, install.sh, make-pkg.sh
windows/        Windows: src/, res/ (icon, manifest), build.bat, make-dist.bat
linux/          Linux:   src/, build.sh, install.sh, make-dist.sh
third_party/    sokol, Nuklear (zlib/MIT), Inter font (OFL), see VERSIONS.txt
scripts/        make-manifest.py (used by the release workflow)
report/         technical report in LaTeX: en/ and it/
assets/logo/    logo and icon
docs/ examples/ releasing, security, contributing, example device files
```

## Saved devices

One JSON file per device under test, in your own folder, never in the
repository:

| System | Folder |
|---|---|
| macOS | `~/Library/Application Support/Bussola/devices` |
| Linux | `$XDG_CONFIG_HOME/bussola/devices` (default `~/.config/bussola/devices`) |
| Windows | `%APPDATA%\Bussola\devices` |

`bussola --devices-dir` prints it. The port is stored per system, so one file
works on all three. See `examples/devices/`.

## Documentation

The full technical report, with the standards, the design decisions and the
bibliography, is in `report/en` (English) and `report/it` (Italian). Open
`report/en/main.tex` in TeXstudio, or run `sh report/build.sh`.

Security choices per system are summarised in `docs/SECURITY.md`; coding rules
in `docs/CONTRIBUTING.md`.

## License

MIT, see `LICENSE`. Third-party code keeps its own licence: sokol (zlib),
Nuklear (MIT or public domain), Inter (SIL Open Font License); see
`third_party/`.

## Logo

The logo and the icon are in [`assets/logo`](assets/logo): SVG for documents
and the web, PNG icons from 16 to 1024 px for applications. The mark is a
compass holding a **B**: a vibration trace in the upper half and a monitoring
pulse in the lower half, on green. Text in the SVG files is drawn as outlines
(Space Grotesk and Inter, SIL Open Font License), so no font is needed.

<!-- Organisation logo: add the official file as assets/logo/boviar-logo.svg,
     then remove this comment's first and last line to show it.
<p align="center">
  <sub>Developed at</sub><br>
  <img src="assets/logo/boviar-logo.svg" alt="BOVIAR" height="40">
</p>
-->
