# Bussola for Windows

Works on Windows 7 or newer, 64-bit. No installation and no administrator
rights: `bussola.exe` is one self-contained program.

## Use

1. Unzip `bussola-<version>-windows-x64.zip` into a folder you own, for
   example `Documents\Bussola`.
2. Double-click `bussola.exe`, or run it from a Command Prompt:
   `bussola.exe --list-ports`.

The program is not signed with a code-signing certificate, so Windows may
show "Windows protected your PC" the first time: choose More info › Run
anyway.

## Build

With Visual Studio 2015 or newer (x64 Native Tools Command Prompt) or
MinGW-w64:

```bat
windows\build.bat              rem -> windows\build\bussola.exe
windows\build.bat test         rem build and run the tests
windows\make-dist.bat          rem -> windows\dist\bussola-<version>-windows-x64.zip
```

## Security

- Opens `\\.\COMn` with sharing off, so a port used by another program is
  reported as busy; never asks for administrator rights.
- Saved devices: `%APPDATA%\Bussola\devices`, protected by your profile's
  permissions.

## Folder

| Path | Content |
|---|---|
| `src\` | Windows code: COM ports, Winsock, port listing, clock, files |
| `build.bat`, `make-dist.bat` | build, package |
| `build\`, `dist\` | made by the scripts; not kept in Git |

The code shared by all systems is in `..\common`.
