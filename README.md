# Return to Castle NX

A native Nintendo Switch port of *Return to Castle Wolfenstein* (single player), as homebrew. It is built on
[iortcw](https://github.com/iortcw/iortcw), the community-maintained version of the game's GPL source code.
It is not an emulator: the engine and the game code are compiled for the Switch's ARM64 processor.

**Bring your own game files.** This project contains no game data. You need your own copy of the PC game.

> **Status: early development.** In the Ryubing emulator, with the real game files, the game starts, its menus work
> with the controller, maps load and play, and saves work ([docs/TESTING.md](docs/TESTING.md)). Not yet run on a
> console: speed, memory and the real driver are untested.

## Requirements

- **A Switch that runs homebrew** (custom firmware such as Atmosphère).
- **Your own copy of Return to Castle Wolfenstein for PC** (retail, GOG or Steam), with the latest official patch.

## How to install

`sdmc:/` below is the root of your SD card.

1. **Download the app:** `return-to-castle-nx.nro` from the latest release, and put it in `sdmc:/switch/`.
2. **Copy the game's files** from the `Main` folder of your PC install to `sdmc:/return-to-castle/main/`:
   `pak0.pk3`, `sp_pak1.pk3`, `sp_pak2.pk3` and `sp_pak3.pk3`, plus `sp_pak4.pk3` if your copy has it (the Game of
   the Year edition does).
3. **Start the game** from the Homebrew Menu.

The finished SD card:

```text
sdmc:/
  switch/return-to-castle-nx.nro
  return-to-castle/
    main/  pak0.pk3  sp_pak1.pk3  sp_pak2.pk3  sp_pak3.pk3  (sp_pak4.pk3)
```

Configs and saves are written under `sdmc:/return-to-castle/`.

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

In the pause menu (+), X makes a quick save and Y loads it, after asking (A loads, B cancels). The Save page
opens with a name already filled in (map, date and time), so saving is A on Save; picking a name opens the Switch's
keyboard. In a cutscene, A, B or + skips it.

The HUD and menus keep their proportions on the 16:9 screen (iortcw's `cg_fixedAspect 2`, set on the first run).
Gyro aiming is in the game but off (`nx_gyro 1` in the console) until it has been checked on a console.

The layout is applied on the first run and saved with your config, so changes made in the game's controls menu stay.

## Roadmap

- [x] Switch target in the build (devkitA64, libnx), kept apart from upstream in [`nx/`](nx)
- [x] qagame, cgame and ui linked into the executable (the Switch has no `dlopen`)
- [x] The engine links into a `.nro` (system layer gaps filled in `nx/`)
- [x] Log on the SD card and in the emulator's log, crash handler, test settings (`env.txt`)
- [x] Boots to the menu in the emulator with a test base game (desktop GL on Mesa)
- [x] Resolution follows handheld/docked; network off by default (single player needs none)
- [x] Built-in game modules start fresh on every reload, like shared libraries
- [x] With the real game files in the emulator: menus with the controller, a level, save and load
- [x] Controller layout; menus playable with the controller (cursor on the sticks)
- [ ] First run on a console
- [x] Video: desktop OpenGL through Mesa (EGL), handheld 720p and docked 1080p (switching while running UNVERIFIED)
- [x] Software keyboard for text fields; cutscenes skippable with the controller
- [ ] Gyro aiming (written, off by default until checked on a console)
- [ ] Audio through SDL
- [ ] Suspend and resume without hanging
- [ ] Release automation and a HOME-menu forwarder
- [ ] Multiplayer (later)

## Building

See [docs/BUILDING.md](docs/BUILDING.md). How the port is put together: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).
Testing, the settings file and the log: [docs/TESTING.md](docs/TESTING.md).

## Licence and credits

Return to Castle NX is free software under the **GNU GPL version 3**, with id Software's additional terms. See
[LICENCE.md](LICENCE.md) and [SP/COPYING.txt](SP/COPYING.txt).

- **Return to Castle Wolfenstein GPL source code:** Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company.
- **iortcw:** the iortcw contributors. Its original README is kept in [docs/README-iortcw.md](docs/README-iortcw.md).
- **The Switch port** (`nx/` and the changes marked "Return to Castle NX" in `SP/`): Return to Castle NX
  contributors.

This is an unofficial fan project. It is not affiliated with or endorsed by id Software, ZeniMax Media, Bethesda
Softworks or Nintendo. *Return to Castle Wolfenstein* and *Wolfenstein* are trademarks of ZeniMax Media Inc.; they
are used here only to say which game this port runs.
