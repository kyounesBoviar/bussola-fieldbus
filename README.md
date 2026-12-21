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

## Build and run

| System | Command (from this folder) | Needs |
|---|---|---|
| macOS 10.13 and newer | `sh platform/macos/build.sh` (add `universal` for arm64 + x86_64) | Command Line Tools (`xcode-select --install`) |
| Linux | `sh platform/linux/build.sh` | gcc or clang |
| Windows 7 and newer | `platform\windows\build.bat` | Visual Studio 2015 or newer, or MinGW-w64 |
| Any, with CMake 3.10+ | `cmake -S . -B build/cmake && cmake --build build/cmake` | CMake |

Add `test` to any build script to run the tests. Then start
`build/<os>/bussola` (`bussola.exe` on Windows).

Try it without hardware (macOS, Linux): run `build/<os>/sim_slave 2` in one
terminal; it prints a port name. Use that port in Bussola with unit 2.

## Where things are

```
include/        public header for interfaces
core/           shared C99 core, no operating-system calls
  catalog/      families, protocols, media, limits and sources (data)
  session/      request/reply state machine, retries, statistics, trace
  registry/     devices under test: JSON files
  link/ codec/ util/
families/
  modbus/       common/ (PDU, functions)  rtu/  ascii/  tcp/
  terminal/  monitor/  can/        planned
discovery/      port listing and protocol identification
platform/       one folder per system: macos/  linux/  windows/
cli/            the console interface
tests/          unit tests, end-to-end tests, simulator
report/         technical report in LaTeX: en/ and it/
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
