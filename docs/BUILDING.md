# Building Return to Castle NX

[docs](README.md) › Building

## What you need

- [devkitPro](https://devkitpro.org/wiki/Getting_Started) with **devkitA64** and **libnx**.
- The Switch portlibs for SDL2 and Mesa:

  ```sh
  dkp-pacman -S --needed switch-dev switch-sdl2 switch-mesa switch-libdrm_nouveau
  ```

  (On Windows, run it in the devkitPro MSYS2 shell; elsewhere you may need `sudo`.)

`DEVKITPRO` must be set (the devkitPro installer and shell do this). Tested with devkitA64 (GCC 16.1), switch-sdl2
2.28.5 and switch-mesa 20.1.

On Windows, from PowerShell, through devkitPro's MSYS2 shell:

```powershell
& C:\devkitPro\msys2\usr\bin\bash.exe -lc "cd /e/path/to/return-to-castle-nx && make -C nx -j8"
```

## Commands

From the repository root:

| Command | What it builds |
|---|---|
| `make -C nx modules` | Only the three game modules (`qagame`, `cgame`, `ui`). Needs no SDL. |
| `make -C nx` | The whole app: `release/return-to-castle-nx.nro`. |
| `make -C nx clean` | Removes `SP/build-nx/` and the build's own files in `release/` (versions and console kits there stay). |
| `make -C nx PGO=gen` / `PGO=use` | The counting build and the build with the merged profile ([below](#profile-guided-optimisation-pgo)). |

Add `-j8` (or your core count) to build in parallel.

The objects go to `SP/build-nx/release-switch-aarch64/`.

## Testing on the console

With the Homebrew Menu open on the Switch, send and start the build over Wi-Fi with its log on your PC:

```sh
$DEVKITPRO/tools/bin/nxlink -s release/return-to-castle-nx.nro
```

`-s` keeps the connection open, so everything the engine prints appears in your terminal.

## A console test kit

```powershell
powershell -File nx/test/stage_console.ps1 -Label kit8
```

builds with the label in the version and makes `release/console-kit8/` (the card's files, the steps for the tester,
the ELF kept for crash offsets, a manifest). [TESTING.md](TESTING.md#console-sessions).

## Profile-guided optimisation (PGO)

A build compiled with the counts of a played route: the compiler lays hot paths out together and inlines by what ran.
Technique from [recomp-playbook](https://github.com/g-brrzzn/recomp-playbook) guide 04.

1. `make -C nx -j8 PGO=gen`: the counting build, `release/return-to-castle-nx-pgogen.nro`, in
   `SP/build-nx-pgogen/`. Every object counts its paths; `nx/code/nx_pgo.c` writes all the counts to
   `sdmc:/return-to-castle/pgo/rtcw_<run>.stream` every 60 s and at exit. Much slower than the normal build: never
   measure with it.
2. Train: play it, or run the route in the emulator (empty `sdmc:/return-to-castle/pgo/` first):
   `powershell -File nx/test/emu_run.ps1 -Test pgotrain -Nro release/return-to-castle-nx-pgogen.nro -Secs 1000 ...`.
3. Merge the streams into `.gcda` files (an empty profile folder: merging twice adds the counts):
   `python nx/tools/pgo_merge.py <folder with the .stream files> --profile-dir _work/pgo/profile
   --gcov-tool <devkitA64>/bin/aarch64-none-elf-gcov-tool --rename '<repo>\SP\build-nx-pgogen/release-switch-aarch64/=<repo>/_work/pgo/profile/'`
   (the names in a stream are the counting build's object paths as the compiler saw them, here with backslashes up
   to `SP`). The script also sets each file's summary, which the stream path leaves at zero. A name the rename does
   not match is merged into the counting build's own folder instead.
4. `make -C nx -j8 PGO=use`: copies the profile next to the objects in `SP/build-nx-pgo/` and builds
   `release/return-to-castle-nx.nro` with it. After a new profile, `make -C nx PGO=use clean` first. A function that
   changed since the training loses its counts (`coverage mismatch` warnings): train again after large changes.

The counts stay out of the repository (`_work/` is ignored). A console kit with the PGO build:
`stage_console.ps1 -Label kitN -Pgo`.

## Keeping up with iortcw

The repository keeps iortcw's history and has it as the `upstream` remote:

```sh
git fetch upstream
git merge upstream/master
```

The Switch code lives in `nx/`, and each change inside `SP/` is a small block marked "Return to Castle NX", so
merges rarely conflict. Keep it that way: put new Switch code in `nx/` and only leave hooks in `SP/`.
