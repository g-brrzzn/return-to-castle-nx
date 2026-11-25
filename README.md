# Return to Castle NX

A native Nintendo Switch port of *Return to Castle Wolfenstein* (single player), as homebrew. It is built on
[iortcw](https://github.com/iortcw/iortcw), the community-maintained version of the game's GPL source code. It is not
an emulator: the engine and the game code are compiled for the Switch's ARM64 processor, and draw through desktop
OpenGL on Mesa (nouveau).

**Bring your own game files.** This project contains no game data. You need your own copy of the PC game.

> **Status: in testing, no release yet.** On a Switch in handheld mode the campaign's maps run at **60 fps at
> 1280x720**, a map loads in 14-15 s and a save takes under a second. Not yet checked on a console: docked play,
> HOME and sleep while running. See [Known issues](#known-issues).

## Requirements

- **A Switch that runs homebrew** (custom firmware such as Atmosphère). Tested on firmware 23.0.1.
- **Your own copy of Return to Castle Wolfenstein for PC** (retail, GOG or Steam), with the latest official patch.
- About 1 GB free on the SD card.

## How to install

`sdmc:/` is the root of your SD card.

1. **Get the app:** `return-to-castle-nx.nro`, into `sdmc:/switch/`. There is no public release yet; testers get a
   build in a test kit, or build it themselves ([Building](#building-from-source)).
2. **Copy the game's files** from the `Main` folder of your PC install to `sdmc:/return-to-castle/main/`:
   `pak0.pk3`, `sp_pak1.pk3`, `sp_pak2.pk3`, `sp_pak3.pk3`, and `sp_pak4.pk3` if your copy has it (the Game of the
   Year edition does).
3. **Start it by title override:** hold R while opening any installed game, then pick the app in the Homebrew Menu.
   (From the album the system gives homebrew less memory than the game uses: untested.)

```text
sdmc:/
  switch/return-to-castle-nx.nro
  return-to-castle/
    main/  pak0.pk3  sp_pak1.pk3  sp_pak2.pk3  sp_pak3.pk3  (sp_pak4.pk3)
```

The game writes its settings, saves, shader cache and log under `sdmc:/return-to-castle/`.

**Updating:** replace the `.nro`; settings and saves stay. **Uninstalling:** delete the `.nro` and the
`return-to-castle` folder (copy `main/save/` first to keep your saves).

More: [docs/playing.md](docs/playing.md).

## Controls

| Button | In play | In menus |
|---|---|---|
| Left stick | Move (click: sprint) | Menu cursor |
| Right stick | Look (click: crouch) | Menu cursor |
| ZR / ZL | Fire / binoculars and scopes | |
| R / L | Next weapon / alternate fire mode | |
| B / A | Jump / use | Back / click |
| Y / X | Reload / kick | |
| D-pad | Previous weapon, use item, lean left and right | Arrow keys |
| + / - | Menu / notebook | Back |

- **Pause menu:** X quick save, Y quick load (after asking: A loads, B cancels).
- **Saving:** the Save page fills in a name (map, date, time), so saving is A on Save.
- **Cutscenes:** A, B or + skips them.
- The HUD and menus keep their proportions on the 16:9 screen. Your changes in the game's controls menu are kept.

## Known issues

- Docked play, HOME and back, and sleep and wake have not been checked on a console yet.
- The first frames after a load take about a second.
- Gyro aiming is written but off (`nx_gyro 1`) until its axes are checked.
- Single player only.

The full list, with what is fixed and what is open: [docs/known-issues.md](docs/known-issues.md).

## Reporting a problem

1. When something goes wrong, **mark the moment**: hold ZL + ZR and click the left stick.
2. Close the game (HOME, then X).
3. Send `sdmc:/return-to-castle/logs/return-to-castle-nx.log` in an issue (bug report template), with what you saw.

Never send the game's files, saves or keys. Details: [docs/playing.md](docs/playing.md#sending-logs).

## Performance

Handheld, 1280x720, on the console:

| | Before | Now |
|---|---|---|
| Frame rate (forest, escape1) | 30 fps | **60 fps** |
| GPU per frame (forest) | 27.6 ms | 5-7 ms |
| Loading a map | 24.5-33 s | 14-15 s |
| Saving | 3.6-4.6 s | 0.15-0.6 s |
| Start to the main menu (longest frame) | 8.8-15.4 s | 1.9 s |

- **Clocks:** the port had left the system's CPU boost for loading on all game, a configuration that runs the GPU at
  76.8 MHz. The boost now runs only while loading, so play runs on the usual handheld clocks (GPU 307.2 MHz).
- **Loads and saves on the SD card:** each file the game opened inside a `.pk3` searched the zip again (~70 small
  reads); saves were written to the card 1 KB at a time. Both fixed.
- **No GPU waits in the frame:** lens flares through occlusion queries read two frames later, instead of a depth
  read that stopped the CPU every frame.

Every change has a switch to turn it off and a measurement behind it: [docs/performance.md](docs/performance.md).

## Building from source

Needs devkitPro (devkitA64, libnx) and the Switch portlibs for SDL2 and Mesa; then `make -C nx`.
[docs/BUILDING.md](docs/BUILDING.md).

## How to collaborate

- [docs/playing.md](docs/playing.md): installing, controls, saves, settings, sending logs.
- [docs/settings.md](docs/settings.md): every setting the port adds.
- [docs/progress-log.md](docs/progress-log.md): every console session, what it measured and what it changed.
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md): how the port is put together, and every change inside the engine.
- [docs/TESTING.md](docs/TESTING.md): emulator tests, console sessions, the log, the profiler.
- [CONTRIBUTING.md](CONTRIBUTING.md): how changes are made and measured.
- [CHANGELOG.md](CHANGELOG.md): what changed for players.

The method behind the testing is [recomp-playbook](https://github.com/g-brrzzn/recomp-playbook).

## Licence and credits

Return to Castle NX is free software under the **GNU GPL version 3**, with id Software's additional terms:
[LICENCE.md](LICENCE.md) and [SP/COPYING.txt](SP/COPYING.txt). Third-party components and their licences:
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

- **Return to Castle Wolfenstein GPL source code:** Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company.
- **iortcw:** the iortcw contributors. Its original README is kept in [docs/README-iortcw.md](docs/README-iortcw.md).
- **The Switch port** (`nx/` and the changes marked "Return to Castle NX" in `SP/`): Return to Castle NX
  contributors.

**Disclaimer.** This is an unofficial fan project. It is not affiliated with or endorsed by id Software, ZeniMax
Media, Bethesda Softworks or Nintendo. *Return to Castle Wolfenstein* and *Wolfenstein* are trademarks of ZeniMax
Media Inc.; they are used here only to say which game this port runs. The repository contains none of the game's
data: use your own legally obtained copy.
