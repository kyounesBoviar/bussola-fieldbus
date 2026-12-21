# Publishing a new version

A copy of Bussola finds a new version by reading `bussola-latest.json` from
the latest release of `kyounesBoviar/bussola-fieldbus`. GitHub writes that
file and builds every download when a version tag is pushed
(`.github/workflows/release.yml`). You only change the version and push a tag.

## Steps

1. Change the version in **one** file, `common/include/bs_version.h`: the four
   lines `BUSSOLA_VERSION_MAJOR`, `_MINOR`, `_PATCH` and `BUSSOLA_VERSION`,
   for example 0.2.1 and `"0.2.1"`. Versions are `MAJOR.MINOR.PATCH`: patch
   for fixes, minor for new features.
2. Add a section `## 0.2.1` at the top of `CHANGELOG.md` with a few lines on
   what changed. Its first lines become the note shown in the program's
   update screen (450 characters at most); the whole section becomes the
   release page.
3. Build and test on your Mac: `sh macos/build.sh gui test`.
4. Commit and push, then tag:

   ```sh
   git add -A
   git commit -m "Bussola 0.2.1"
   git push
   git tag v0.2.1
   git push origin v0.2.1
   ```

5. Follow the run: `gh run watch` (or the Actions tab). About 10 minutes.
   The run stops at once if the tag and `bs_version.h` disagree.
6. When it is green, the release page lists:
   - `Bussola-0.2.1-macOS-arm64.zip` (the app, used by updates) and the `.pkg`
   - `Bussola-0.2.1-windows-x64.zip` (for people) and two `.exe` files (used by updates)
   - `bussola_0.2.1_amd64.deb`, `bussola-0.2.1-linux-x86_64.tar.gz`
   - `bussola-latest.json` and `SHA256SUMS.txt`

Every copy of 0.2.0 or later then shows "Bussola 0.2.1 is available" under
**Check for updates**, or at start if "Check when Bussola starts" is ticked.

## If something went wrong

- A release with a mistake: delete it on GitHub and its tag
  (`git push --delete origin v0.2.1`, `git tag -d v0.2.1`), fix, tag again.
  Copies that already updated keep that version until the next one.
- Never publish a lower version to undo one: Bussola only offers versions
  higher than its own. Publish the fix as the next patch (0.2.2).
- A draft or pre-release is not "latest", so no copy sees it: useful for a
  lab test before everyone gets it.

## What the update does on each system

| | Check | Install |
|---|---|---|
| macOS | `/usr/bin/curl`, HTTPS only | Unzips the new app next to the old one, waits for Bussola to close, swaps them, reopens. Needs the app in a folder you can write (`~/Applications` from `install.sh`); in `/Applications` from the `.pkg`, or run from Downloads, it offers the release page instead. |
| Windows | WinHTTP, TLS 1.2/1.3 | Renames the running `Bussola.exe` to `Bussola.exe.old`, puts the new one in place, starts it; the old copy is deleted at the next start. Needs a folder you can write (not `C:\Program Files`). |
| Linux | `curl` | Not installed by the program: it opens the release page (`.deb` / `.tar.gz`). |

No administrator password is ever asked. The release files are checked
against the SHA-256 in `bussola-latest.json` before anything is replaced.
