# Bussola for Windows

Windows 7 or newer, 64-bit (Intel/AMD). No installation and no administrator
rights: `Bussola.exe` is the window with the logo, `bussola-cli.exe` the
console program. Both are self-contained.

## Use

1. Unzip `Bussola-<version>-windows-x64.zip` into a folder you own, for
   example `Documents\Bussola` (not `C:\Program Files`, or updates cannot
   replace it).
2. Double-click `Bussola.exe`. Console: `bussola-cli.exe --list-ports`.

The programs are not signed with a code-signing certificate, so Windows may
show "Windows protected your PC" the first time: choose More info > Run
anyway.

## Updates

In the sidebar: **Check for updates**, and **Check when Bussola starts**.
**Update and restart** downloads the new `Bussola.exe` and
`bussola-cli.exe` from the GitHub release, checks their SHA-256, swaps them
in place and starts the new version; the old copy (`*.old`) is removed at
the next start. Close any console window running `bussola-cli.exe` first.

## Build

With Visual Studio 2019 or newer (x64 Native Tools Command Prompt), or
MinGW-w64 gcc:

```bat
windows\build.bat              rem -> windows\build\Bussola.exe, bussola-cli.exe
windows\build.bat test         rem build and run the tests
windows\make-dist.bat          rem -> windows\dist\: the zip and the update files
```

From Linux or macOS with MinGW-w64: `sh windows/make-dist.sh`.

## Security

- Opens `\\.\COMn` with sharing off, so a port used by another program is
  reported as busy; never asks for administrator rights (manifest:
  `asInvoker`).
- Saved devices: `%APPDATA%\Bussola\devices`, protected by your profile's
  permissions.
- Updates: `..\docs\SECURITY.md`.

## Folder

| Path | Content |
|---|---|
| `src\` | Windows code: COM ports, Winsock, port listing, clock, threads, files, updates |
| `res\` | icon, manifest and version resource |
| `build.bat`, `make-dist.bat`, `make-dist.sh` | build, package |
| `build\`, `dist\` | made by the scripts; not kept in Git |

Shared code: `..\common` (core library) and `..\app` (programs).
