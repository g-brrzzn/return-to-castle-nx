# Changelog

What changed for players, newest first. The engineering record (every console session, what it measured) is
[docs/progress-log.md](docs/progress-log.md).

## Unreleased

- The app has an icon on the HOME menu: the top of the game's cover.
- The game files are read in larger pieces, without reading the same part of the card twice. In the emulator a
  village1 load went from 17.8-29.6 s to 8.0 s; on a console it made no difference (kit9).
- Fewer stutters right after a load: the CPU stays at full clock until the first frames in game settle.
- Loads should spend less time asking the SD card for files that are not there: the game remembers which folders
  do not exist (about 3 s of each load on a console, kit9), and reads the game files in bigger pieces. **UNVERIFIED**
  on a console (kit10 measures it).
- Menus with the controller: the d-pad and the left stick move from option to option, A chooses, B goes back, and
  the mouse pointer is hidden until the right stick moves it. Lists of saves load with A; up and down leave a list at
  its ends; left and right change a setting.
- The Controls page shows the Switch's buttons (ZR, A, the sticks...) instead of a keyboard's keys, and binds the
  button you press next (+ cancels). Its hints name the buttons.
- Options that mean nothing on the Switch are out of the menus: the mouse settings, the PC's video mode, colour depth,
  fullscreen, graphics-card options, the quality presets (they set 640x480), multiplayer and mods.
- "Quit the game?" and other yes/no questions open on No.

## v0.1.0 (25 November 2026)

The first public build, a **pre-release**: the campaign plays well in handheld mode, and a few things have not been
checked on a console yet (below).

**What you can play**
- The single-player campaign of *Return to Castle Wolfenstein*, from your own PC game files.
- The controller everywhere: a cursor on the sticks in menus, cutscenes skippable with A, B or +.
- Quick save (X) and quick load (Y, after asking) in the pause menu; the Save page fills in a name for you.
- The HUD and menus in their own proportions on the 16:9 screen.

**Performance** (handheld, 1280x720, measured on a Switch)
- 60 fps, on the console's usual handheld clocks.
- A map loads in 14-15 s; saving takes under a second.

**Installing:** extract the zip to the root of your SD card, copy your game's `.pk3` files, and start the game by
title override. Step by step: [README](README.md#how-to-install).

**Not yet checked on a console**
- Docked play (the game switches to 1920x1080 when docked).
- Pressing HOME and coming back, and sleep and wake, while the game runs.
- Starting from the album (the system gives homebrew less memory there).
- Gyro aiming (in the game, off by default).

If something goes wrong, [send us the log](README.md#reporting-a-problem).

## Test builds before v0.1.0

The builds ("kits") that went to a console while the port was made.

### kit7 build (24 November 2026)

**Loading and saving**
- Maps load in 14-15 s instead of 33 s (forest 33.0 → 14.0 s, escape1 32.6 → 15.2 s).
- Saving takes 0.15-0.6 s instead of 3.6-4.6 s, the quick save and the save at each map's start too.
- Starting the game: the longest frame before the main menu 15.4 → 1.9 s. After closing the game from HOME, the next
  start no longer restarts the video a second time from 640x480.

### kit6 build (24 November 2026)

**Performance**
- **60 fps in handheld at 1280x720**, up from 30. The port had left the system's CPU boost for loading on during
  play, which runs the GPU at 76.8 MHz; now it is on only while loading. Off switch: `nx_cpuBoost 2` (the old way).

**Known issue**
- Loads got slower in this build (33 s); fixed in kit7.

### kit5 build (24 November 2026)

- Test build: measured the clocks and the GPU's frame. Nothing changed for players.

### kit4 build (24 November 2026)

**Performance**
- Frames with lens flares no longer end in a `glFinish` that spun the CPU for ~26 ms (escape1).
- Mesa is given each draw's vertex range (`nx_drawRange 0` turns it off).

### kit3 build (24 November 2026)

**Menus and HUD**
- The HUD and menus keep their proportions on the 16:9 screen (round crosshair, HUD in the corners).
- Saving: the Save page fills in a name (map, date and time); quick save on X and quick load on Y in the pause menu,
  with a question before loading.

**Performance**
- Lens flares no longer make the CPU wait for the GPU each frame (occlusion queries read two frames later). Off
  switch: `nx_flareAsync 0`.

### kit2 build (24 November 2026)

**Controls**
- A confirms and B goes back (SDL had them by position).
- The system keyboard no longer opens by itself; it opens when a text field is clicked.
- Look and menu cursor slowed down, with a curve for fine aim.

### kit1 build (24 November 2026): the first console build

**What you can play**
- The single player campaign from your own PC game files, with the controller in menus and in play; cutscenes
  skippable; saving and loading; 1280x720 handheld and 1920x1080 docked.
- The Switch's keyboard for names; vsync with a 60 fps cap; full-size textures.
