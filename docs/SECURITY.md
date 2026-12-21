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

## Updates (macOS and Windows window program)

- **One source.** The repository name is compiled in
  (`app/update/update.h`); the program reads only
  `https://github.com/kyounesBoviar/bussola-fieldbus/releases/latest/download/bussola-latest.json`
  and builds every download address itself from that repository, the version
  and a file name restricted to letters, digits and `.-_`. Nothing in the
  manifest can point elsewhere or outside the temporary folder.
- **HTTPS only**, redirects included: macOS uses Apple's `/usr/bin/curl` with
  `--proto =https --proto-redir =https`; Windows uses WinHTTP with TLS 1.2
  or 1.3 and refuses a redirect to plain HTTP. Certificates are checked by
  the system's own trust store.
- **Integrity.** Each file must match the SHA-256 listed in the manifest
  before anything is replaced; sizes are capped (manifest 64 KB, file
  200 MB). A file installs only under a fixed name (`Bussola.exe`,
  `bussola-cli.exe`, or the whole `Bussola.app`).
- **No elevation.** Updates replace only a copy the user can write
  (`~/Applications`, a folder of the user's on Windows). In `/Applications`
  or `C:\Program Files`, or on macOS when the system runs the app from a
  translocated copy, the program says so and offers the release page.
- **On request.** Nothing is checked unless the user presses *Check for
  updates* or ticks *Check when Bussola starts*; nothing is installed
  without *Update and restart*.
- **Limit, said plainly.** The SHA-256 list is published by the same
  GitHub release as the files, so it protects against damaged or swapped
  downloads, not against someone who controls the repository. Signing the
  manifest with a key kept off GitHub (Ed25519) is the planned next step;
  an Apple Developer ID and a Windows code-signing certificate would also
  remove the first-start warnings.
- **Releases** are built by GitHub's own runners from the tagged source;
  only the publishing job may write to the repository.

## Reporting a problem

Open an issue without details that could harm installed systems, and ask for
a private contact; we will reply with one.
