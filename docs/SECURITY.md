# Security choices

Bussola talks to equipment that may control a process. These rules hold on
every system; the report (chapter "Discovery and platforms") gives the
reasons and sources.

## Common to all systems

- **No elevated rights.** Bussola never asks for root, sudo or administrator
  rights. When the system refuses a port, the message says how to grant access
  the normal way.
- **Exclusive ports.** A port is opened for exclusive use; a second program
  gets "in use" instead of mixing its bytes with ours.
- **Client only.** Modbus TCP connects out; Bussola never listens on a
  network port.
- **Transmission only on request.** Listing ports sends nothing. Identification
  and scans send read requests (FC03) only when the user starts them, and the
  user can stop them with Enter.
- **Untrusted files.** Device files are parsed with size (64 KB), depth and
  string limits; file names are derived from the device name with letters,
  digits and hyphens only, so a name cannot point outside the folder.
- **Private storage.** Device files live in the user's own folder, written
  atomically (temporary file, then rename).

## macOS (Apple Silicon and Intel)

- Opens the call-out node `/dev/cu.*`, never `/dev/tty.*`.
- Folder and files created with modes 0700 and 0600.
- A USB adapter whose driver is a system or driver extension must be approved
  once in System Settings > Privacy & Security; Bussola does not try to bypass
  it.
- A future sandboxed app will need the `com.apple.security.device.serial`
  entitlement; the console program is not sandboxed and needs none.

## Linux

- `O_NOCTTY | O_CLOEXEC`, `TIOCEXCL` and `flock` for exclusive use.
- Access through the device group (`dialout` or `uucp`); the message names the
  group of the actual device file.
- Folder and files created with modes 0700 and 0600, following the XDG Base
  Directory Specification.
- Ports are listed from `/sys/class/tty`; nothing is opened to list them.

## Windows

- `CreateFile` with share mode 0 (exclusive) and the `\\.\COMn` form.
- Storage under `%APPDATA%`, protected by the profile's own access rights.
- Network adapters and COM ports are listed with calls that need no
  administrator rights (`QueryDosDevice`, `GetAdaptersInfo`).

## Reporting a problem

Open an issue without details that could harm installed systems, and ask for
a private contact; we will reply with one.
