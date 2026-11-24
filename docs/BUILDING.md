# Building Return to Castle NX

## What you need

- [devkitPro](https://devkitpro.org/wiki/Getting_Started) with **devkitA64** and **libnx**.
- The Switch portlibs for SDL2 and Mesa:

  ```sh
  dkp-pacman -S --needed switch-dev switch-sdl2 switch-mesa switch-libdrm_nouveau
  ```

  (On Windows, run it in the devkitPro MSYS2 shell; elsewhere you may need `sudo`.)

`DEVKITPRO` must be set (the devkitPro installer and shell do this).

## Commands

From the repository root:

| Command | What it builds |
|---|---|
| `make -C nx modules` | Only the three game modules (`qagame`, `cgame`, `ui`). Needs no SDL. |
| `make -C nx` | The whole app: `release/return-to-castle-nx.nro`. |
| `make -C nx clean` | Removes `SP/build-nx/` and `release/`. |

Add `-j8` (or your core count) to build in parallel.

The objects go to `SP/build-nx/release-switch-aarch64/`.

## Testing on the console

With the Homebrew Menu open on the Switch, send and start the build over Wi-Fi with its log on your PC:

```sh
$DEVKITPRO/tools/bin/nxlink -s release/return-to-castle-nx.nro
```

`-s` keeps the connection open, so everything the engine prints appears in your terminal.

## Keeping up with iortcw

The repository keeps iortcw's history and has it as the `upstream` remote:

```sh
git fetch upstream
git merge upstream/master
```

The Switch code lives in `nx/`, and each change inside `SP/` is a small block marked "Return to Castle NX", so
merges rarely conflict. Keep it that way: put new Switch code in `nx/` and only leave hooks in `SP/`.
