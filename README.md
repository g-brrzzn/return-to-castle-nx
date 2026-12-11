<p align="center"><img src="docs/images/header.png" alt="Return to Castle Wolfenstein" width="720"></p>

<h1 align="center">Return to Castle NX</h1>

<p align="center"><em>Return to Castle Wolfenstein's single-player campaign, on the Nintendo Switch</em></p>

Play the PC version of *Return to Castle Wolfenstein*'s single-player campaign on your Nintendo Switch, as homebrew:
the campaign, played with the controller, with quick saves and 60 fps in handheld mode. It is not an emulator. The game's own
source code is compiled to run directly on the Switch's processor, so it runs as a native app.

Under the hood: the port is built on [iortcw](https://github.com/iortcw/iortcw), the community-maintained version of
the game's GPL source code, with a Switch layer for the system's services (files, controllers, the screen, sleep and
HOME) and graphics through OpenGL on Mesa/Nouveau.

## Features

**Made for the Switch**
- **60 fps in handheld mode**, the whole campaign, and maps that load in about 9-12 seconds.
- **Widescreen done right:** the HUD and the menus keep their proportions on the 16:9 screen, the crosshair stays
  round, and the HUD sits in the corners.
- **Docked and handheld:** the picture follows the mode, 1280x720 in your hands and 1920x1080 on the TV, switching by
  itself when you dock or undock (docked play is not yet checked on a console).
- **HOME and sleep:** the game pauses its sound when you leave it and picks up where you were.

**Played with the controller, everywhere**
- **Menus with the d-pad:** move from option to option with the d-pad or the left stick, by where they are on the
  screen, **A** to choose, **B** to go back; no mouse pointer to steer. The right stick still brings a pointer back
  if you want one.
- **Aim assist, look speed and vibration:** near an enemy the aim slows and leans toward him; the controller
  vibrates with your shots, hits and explosions. How much of each, look speed and invert are on Options › Controls ›
  Misc.
- **A Controls page in Switch buttons:** it shows ZR, A, the sticks and so on, and you change a control by pressing
  the new button.
- **Only options that make sense here:** the PC's mouse, video-mode and graphics-card settings, multiplayer and mods
  are taken out of the menus.
- **Safer questions:** "quit the game?" opens on **No**, so two presses of **A** never close it by accident.
- **Cutscenes** skip with **A**, **B** or **+**.

**Saving made quick**
- **Quick save and quick load** from the pause menu: **X** saves, **Y** loads (it asks first).
- **Saves with a name filled in** (the map, the date and the time); typing your own name opens the Switch's keyboard.

**And also**
- **Gyro aiming**, off by default (Options › Controls › Misc; not yet checked on a console).
- **A log for every run**, with a marker you can drop at the moment something goes wrong
  ([Reporting a problem](#reporting-a-problem)).

## Requirements

- **A Switch that runs homebrew** (custom firmware such as Atmosphère).
- **About 1 GB free on the SD card:** the game's data (about 750 MB) plus the app and your saves.
- **Your own copy of the PC game**, *Return to Castle Wolfenstein*, from a disc, GOG or Steam, with the latest
  official patch. Only its data files are used: the four or five `.pk3` files of its `Main` folder.

## How to install

`sdmc:/` below is the root of your SD card.

1. **Download the app:** `return-to-castle-nx-vX.Y.Z.zip` from the [latest release](../../releases), and extract it
   to the root of your SD card. It puts the app at `sdmc:/switch/return-to-castle-nx.nro` and makes the
   `sdmc:/return-to-castle/main/` folder.
2. **Copy the game's files** to `sdmc:/return-to-castle/main/`: `pak0.pk3`, `sp_pak1.pk3`, `sp_pak2.pk3`,
   `sp_pak3.pk3`, and `sp_pak4.pk3` if your copy has it (the Game of the Year edition does). They are in the `Main`
   folder where the game is installed on your PC, see [Finding the game's files](#finding-the-games-files).
3. **Start the game by title override:** on the HOME menu, hold **R** while you open any game you own, and the
   Homebrew Menu opens in its place. Choose *Return to Castle NX* there.

Started this way the game gets all of the console's memory. It also starts from the album, but there the system
gives homebrew much less memory than the game uses, so it may not run.

The settings for play are built in, so no settings file is needed. The game makes its own folders on the card for
your settings, saves and logs.

The finished SD card:

```text
sdmc:/
  switch/return-to-castle-nx.nro
  return-to-castle/
    main/  pak0.pk3  sp_pak1.pk3  sp_pak2.pk3  sp_pak3.pk3  (sp_pak4.pk3)
```

**Updating:** download the new release and replace `sdmc:/switch/return-to-castle-nx.nro` with the new one. Your
saves, settings and game files are kept. [CHANGELOG.md](CHANGELOG.md) lists what each version changes.

**Uninstalling:** delete `sdmc:/switch/return-to-castle-nx.nro` and `sdmc:/return-to-castle/`. Your saves are in
`sdmc:/return-to-castle/main/save/`: copy that folder first if you want to keep them.

### Finding the game's files

- **GOG:** usually `C:\GOG Games\Return to Castle Wolfenstein\Main`. In GOG Galaxy, the game's *Manage installation*
  menu has *Show folder*.
- **Steam:** right-click the game in your library, choose *Manage* and then *Browse local files*, and open `Main`.
- **Disc:** install the game on a PC and apply the latest official patch; the files are in `Main` in the folder
  you installed to.

Copy only the `.pk3` files. The game's other files (programs, configs, the multiplayer files `mp_pak*.pk3`) are not
needed.

## Controls

The game is played with the controller everywhere, menus included. In menus, the d-pad or the left stick moves from
option to option, left and right change a setting, **A** chooses and **B** goes back; the right stick brings out a
pointer if you prefer one. In play:

| Button | In play | In menus |
|---|---|---|
| Left stick | Move (click: sprint) | Move between options |
| Right stick | Look (click: crouch) | Pointer |
| ZR / ZL | Fire / binoculars and scopes | |
| R / L | Next weapon / alternate fire mode | |
| B / A | Jump / use | Back / choose |
| Y / X | Reload / kick | |
| D-pad | Previous weapon, use item, lean left and right | Move between options, change a setting |
| + / - | Pause menu / notebook | Back |

- **Quick save and quick load:** in the pause menu (**+**), **X** saves and **Y** loads, after asking first (**A**
  loads, **B** cancels).
- **Saving with a name:** the Save page already has one filled in (the map, the date and the time), so **A** on Save
  is enough. Choosing your own name opens the Switch's keyboard.
- **Cutscenes:** **A**, **B** or **+** skips them.
- **Changing a control:** Options › Controls, choose the action with **A**, then press the new button (**+**
  cancels). Changes are kept.

[docs/playing.md](docs/playing.md) has every control, the settings you can change, saves, and how to send logs.

## Reporting a problem

The game always writes a log that shows us what happened. To send it:

1. **Play** until the problem happens. When it does, hold **ZL + ZR and click the left stick**: it marks that moment
   in the log.
2. **Close the game** from the HOME menu.
3. **Take the log** from your SD card: `sdmc:/return-to-castle/logs/return-to-castle-nx.log` (the run before is kept
   next to it as `return-to-castle-nx.prev.log`). A session's log is small; zip it if GitHub does not take it.
4. **Open a [bug report](../../issues/new?template=bug_report.md)**, fill it in (handheld or docked, where in the game,
   what you saw or heard) and attach the log.

Never send the game's files, saves or keys. The log holds no personal data.

## Performance

What the port does to run well on the Switch. Every change was measured on a real Switch; its session and evidence
are in [docs/progress-log.md](docs/progress-log.md), and each one can be turned off ([docs/performance.md](docs/performance.md)).

**Frame rate**
- 60 fps in handheld mode at 1280x720, on the console's usual handheld clocks (the GPU at 307.2 MHz). The GPU uses
  about a third of each frame, the game's code about half.
- The system's CPU boost speeds up loading but drops the GPU to 76.8 MHz, so the port turns it on only while a map
  loads. Left on, the game ran at 30 fps.
- Lens flares are tested with occlusion queries the GPU answers two frames later, instead of a depth read that made
  the processor wait for the GPU every frame.
- Mesa gets each draw's vertex range, and frames without a 3D view (menus, loading screens) no longer wait for the
  GPU.

**Loading and saving**
- A map loads in 10-13.5 s (it took 25-33 s). Each file the game opened inside a `.pk3` used to search the whole
  archive again, about 70 small reads from the card; now it reuses what the first search found.
- The CPU boost covers the whole load, the system's file service included.
- The game no longer asks the card about files that are not there: before each file in a `.pk3` it looked for a
  loose copy in every folder, a slow question for an SD card. Remembering which folders do not exist took 2-2.6 s off
  each load (escape1 16.1 → 13.5 s).
- Saving takes 0.15-0.6 s (it took 3.6-4.6 s): saves were written to the card 1 KB at a time, now 64 KB.
- Starting the game no longer restarts the video a second time after it was closed from the HOME menu.

**Next:** reading the card while the processor works (a second core), and measurements in docked mode.

## Building from source

Only needed to change the code: players use the release. Tested on Windows with devkitPro (devkitA64, libnx) and its
Switch packages for SDL2 and Mesa. In outline:

1. **Install devkitPro** and the packages `switch-dev switch-sdl2 switch-mesa switch-libdrm_nouveau`.
2. **Build** with `make -C nx` from the repository's root. The app is `release/return-to-castle-nx.nro`.

Details, and sending a build to the console over Wi-Fi: [docs/BUILDING.md](docs/BUILDING.md).

## How to collaborate

- **Test and bring logs:** see [Reporting a problem](#reporting-a-problem); [docs/playing.md](docs/playing.md) has the
  details.
- **Change the code:** read [CONTRIBUTING.md](CONTRIBUTING.md). Then [docs/progress-log.md](docs/progress-log.md) has
  every console session, newest first, [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) the code map and every change
  inside the engine, and [docs/settings.md](docs/settings.md) every setting the port adds.
- **Tests** (in the Ryubing emulator and on the console): [docs/TESTING.md](docs/TESTING.md).
- **What is still open:** [docs/known-issues.md](docs/known-issues.md).

The testing method is [recomp-playbook](https://github.com/g-brrzzn/recomp-playbook)'s.

## Credits

This port is developed by Gabriel B ([g-brrzzn](https://github.com/g-brrzzn)). It is built on id Software's GPL
release of the game's source code and on iortcw; the components it uses, and their licences, are listed in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Return to Castle NX is free software under the GNU GPL version 3,
with id Software's additional terms ([LICENCE.md](LICENCE.md), [SP/COPYING.txt](SP/COPYING.txt)).

**Disclaimer.** This is a fan project, not affiliated with or endorsed by id Software, ZeniMax Media, Bethesda
Softworks or Nintendo. *Return to Castle Wolfenstein* and *Wolfenstein* are trademarks of ZeniMax Media Inc., used here
only to say which game this port runs; the game's content belongs to its owners. The repository contains none of the
game's data. Use your own legally obtained copy. Made by fans, for fans. Thanks for playing.

<br>

<p align="center"><em>I am Death Incarnate!</em></p>
