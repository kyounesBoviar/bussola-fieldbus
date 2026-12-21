<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/logo/bussola-logo-dark.svg">
    <img src="assets/logo/bussola-logo.svg" alt="Bussola, bench tool for fieldbus devices" width="560">
  </picture>
</p>

# Bussola

Bench tool for fieldbus devices under test. Version 0.1 covers the **Modbus**
family (RTU, ASCII, TCP) over RS-232, RS-422, RS-485 (2- and 4-wire),
Ethernet and single-pair Ethernet (10BASE-T1L, T1S, T1M). It runs the same
way on **macOS** (Apple Silicon and Intel), **Linux** and **Windows**, old
versions included, and needs nothing installed but a C compiler.

*Bussola* is Italian for compass.

## What it does

- Lists the serial ports and network interfaces of the computer, and says
  which ones you may open and why not.
- Identifies the settings a Modbus device answers on (speed, parity, unit).
- Guides you through describing a **device under test**: family, protocol,
  medium (with a topology drawing and the limits of that medium, each with its
  source), port, parameters, name. The device is saved and listed on the home
  screen.
- Talks to it: read, write, raw frames, address scan, repeat, a named register
  map decoded with type, scale and unit, statistics and a frame trace.

## Get it

Each system has its own folder with its code, its build script and its
installer. The code shared by all three is in `common/`.

| System | Ready-made download | From the source |
|---|---|---|
| **Windows** 7 and newer, 64-bit | `bussola-<version>-windows-x64.zip`: unzip, run `bussola.exe` (no installation, no admin rights) | `windows\build.bat` (Visual Studio 2015+ or MinGW-w64) |
| **Linux**, any distribution | `bussola_<version>_amd64.deb` (`sudo apt install ./…deb`), or `bussola-<version>-linux-x86_64.tar.gz` with `install.sh` | `sh linux/install.sh` (gcc or clang) |
| **macOS** 10.13 and newer, Apple Silicon and Intel | `Bussola-<version>-macOS-universal.pkg` (made with `sh macos/make-pkg.sh`) | `sh macos/install.sh` (Command Line Tools) |

Downloads are attached to each [release](../../releases), and every build on
GitHub keeps them for 30 days under the run's *Artifacts*. Details, security
notes and uninstalling: [`windows/`](windows/README.md),
[`linux/`](linux/README.md), [`macos/`](macos/README.md).

Build only: `sh macos/build.sh`, `sh linux/build.sh` or `windows\build.bat`;
add `test` to run the tests. The program is then `<system>/build/bussola`
(`bussola.exe` on Windows). With CMake 3.10+:
`cmake -S . -B cmake-build && cmake --build cmake-build`.

Try it without hardware (macOS, Linux): run `<system>/build/sim_slave 2` in one
terminal; it prints a port name. Use that port in Bussola with unit 2.

## Where things are

```
windows/        Windows: src/ (COM ports, Winsock), build.bat, make-dist.bat
linux/          Linux:   src/ (termios, /sys/class/tty), build.sh, install.sh, make-dist.sh
macos/          macOS:   src/ (termios, /dev/cu.*), build.sh, install.sh, make-pkg.sh
common/         code shared by the three systems, no operating-system calls
  include/      public header for interfaces
  core/         catalog/ session/ registry/ link/ codec/ util/
  families/     modbus/ (common/ rtu/ ascii/ tcp/); terminal/ monitor/ can/ planned
  discovery/    port listing and protocol identification
  platform/     platform.h: the contract each system folder fulfils
  cli/          the console interface
  tests/        unit tests, end-to-end tests, simulator
report/         technical report in LaTeX: en/ and it/
assets/logo/    logo and icon
docs/ examples/ contributing, security, example device files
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

MIT, see `LICENSE`.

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
