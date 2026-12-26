# Releasing

[docs](README.md) › Releasing

How a version goes from the repository to the [releases page](https://github.com/g-brrzzn/return-to-castle-nx/releases).
A release is only the app: never the game's data.

## 1. Decide it is ready

- The console sessions since the last release are in [progress-log.md](progress-log.md), and nothing they found
  breaks play. Open items are in [known-issues.md](known-issues.md).
- In the emulator, with this commit: `h0`, `smoke`, `savemenu`, `aspect`, `menupad`, `menuclean` and `levels` pass
  ([TESTING.md](TESTING.md#tests)); look at the screenshots of `menupad` and `menuclean`.
- Anything not yet checked on a console goes in [known-issues.md](known-issues.md), not in the release notes. While
  something that matters to players is unchecked (docked play, HOME, sleep), the release is a **pre-release**.

## 2. Write it down

1. Set `APP_VERSION` in `nx/Makefile` (it goes into the app's NACP and the log's first line).
2. Add a `## vX.Y.Z (day month year)` section at the top of [CHANGELOG.md](../CHANGELOG.md), for players: what you can
   play, what changed, installing in one line. It becomes the release notes.
3. Commit both.

## 3. Build and package

```powershell
powershell -File nx/tools/make_release.ps1 -Version X.Y.Z
```

The script refuses uncommitted changes and a version that is not the Makefile's, builds from clean (the log's first
line reads `Return to Castle NX vX.Y.Z-<commit>`) and makes `release/vX.Y.Z/`:

| File | What it is |
|---|---|
| `return-to-castle-nx-vX.Y.Z.zip` | For players: extract to the SD card's root. `switch/return-to-castle-nx.nro`, and `return-to-castle/main/` with a note saying which game files go there |
| `return-to-castle-nx-vX.Y.Z-debug.zip` | The ELF of the same build, to read crash offsets from a player's log ([TESTING.md](TESTING.md#reading-a-crash)) |
| `SHA256SUMS.txt` | Checksums of both |
| `notes.md` | The CHANGELOG section, with links made absolute |

## 4. Check the zip

Extract the player zip into an empty folder and check it holds the two paths above and nothing else. Then run the
release's own NRO in the emulator once: `powershell -File nx/test/emu_run.ps1 -Test smoke -GameDir <game>\Main`
(the script uses `release/return-to-castle-nx.nro`, which the release build just made). The log's first line must
show the version.

## 5. Publish

```powershell
git tag -a vX.Y.Z -m "Return to Castle NX vX.Y.Z"
git push origin main vX.Y.Z
gh release create vX.Y.Z release/vX.Y.Z/return-to-castle-nx-vX.Y.Z.zip release/vX.Y.Z/return-to-castle-nx-vX.Y.Z-debug.zip release/vX.Y.Z/SHA256SUMS.txt --title "Return to Castle NX vX.Y.Z" --notes-file release/vX.Y.Z/notes.md --prerelease
```

Leave out `--prerelease` for a release with nothing important unchecked. Keep `release/vX.Y.Z/` (it is not in git):
its ELF names the crashes players send.

## History

| Version | Date | Commit | Kind |
|---|---|---|---|
| v1.3.0 | 26 December 2026 | see the tag | release |
| v1.2.0 | 10 December 2026 | see the tag | release (published as a pre-release, made the latest release the same day) |
| v1.1.0 | 27 November 2026 | see the tag | release |
| v1.0.0 | 25 November 2026 | see the tag | release |
| v0.1.0 | 25 November 2026 | see the tag | pre-release |
