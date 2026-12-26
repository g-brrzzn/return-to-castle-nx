# Changelog

What changed for players, newest first. The engineering record (every console session, what it measured) is
[docs/progress-log.md](docs/progress-log.md).

## v1.3.0 (26 December 2026)

Gyro aiming redone, a stronger aim assist for those who want it, and shorter loads.

**Faster**
- Maps load 2-2.7 s sooner than in v1.2.0 (measured on a Switch: escape1 10.8 → about 8 s, forest 9.2 → about 7 s):
  the memory used to send textures to the GPU is kept for the next one instead of being asked for again each time.
- Scenes with moving lights ask less of the processor (1 ms less a frame at the start of dam).

**Aiming**
- Gyro aiming turns when you bring one wrist towards your eye and the other away (or turn the screen like a steering
  wheel), and looks up and down as you tilt the screen forward or back. It uses every motion sample of the frame, so
  it follows the hand more closely. The steering-wheel motion turns 25 % faster than before.
- With the controller at rest or held still, the view stays still: the console's drift correction stays on, and
  the slowest motions (a hand's tremor) are ignored or scaled down; a slow, deliberate turn still turns.
- A controller connected while playing (a Pro Controller after handheld, say) takes over the gyro at once.
- Options > Controls > Misc > Gyro Sensitivity sets how far the view turns.
- The settings `nx_gyroYawAxis`, `nx_gyroPitchAxis` and `nx_gyroYawSign` are gone; `nx_gyroSign`,
  `nx_gyroPitchSign`, `nx_gyroRoll` and `nx_gyroPitch` replace them ([docs/settings.md](docs/settings.md)).
- Aim assist is stronger in the upper half of its slider: the turning slows more on an enemy, the view turns toward
  him faster and from a little further, and when a new enemy comes near the crosshair while you aim, the view
  takes a short quick pull onto him. At the middle (the default) and below it works as before.

**Installing or updating:** extract the zip to the root of your SD card (it replaces the app; your saves and
settings stay). First time: copy your game's `.pk3` files too, see the [README](README.md#how-to-install).

If something goes wrong, [send us the log](README.md#reporting-a-problem).

Gyro aiming in this version started from [jackazz86](https://github.com/jackazz86)'s
[pull request](https://github.com/g-brrzzn/return-to-castle-nx/pull/1).

## v1.2.0 (10 December 2026)

Aim assist, vibration, look options, and menus that follow the d-pad.

**Menus**
- The d-pad moves by what is on the screen: on the Controls page up and down walk the list (they used to jump from
  tab to tab), up from the top of the list reaches the open tab, left and right go from Look to Move, Shoot and Misc.

**Aiming**
- Aim assist: near an enemy the right stick turns slower, and while a stick moves the view turns a little toward
  him. Options > Controls > Misc > Aim Assist sets how much (off at the left end); it starts in the middle. It takes
  the place of the mouse sensitivity slider, which did nothing on the Switch.
- Options > Controls > Misc also sets Look Speed, Invert Look and Gyro Aiming (off by default).

**Vibration**
- The controller vibrates with your shots (by weapon), when you are hit and with explosions nearby. Options >
  Controls > Misc > Vibration sets how much (off at the left end).

**Installing or updating:** extract the zip to the root of your SD card (it replaces the app; your saves and
settings stay). First time: copy your game's `.pk3` files too, see the [README](README.md#how-to-install).

If something goes wrong, [send us the log](README.md#reporting-a-problem).

## v1.1.0 (27 November 2026)

Shorter loads, save names in your own time, tidier menus.

**Faster**
- Maps load 1.4-1.7 s sooner than in v1.0.0 (measured on a Switch: escape1 13.5 → 11.8 s, forest 10.5 → 9.0-9.3 s).
  Each small file in the game's `.pk3`s is now read at its own size instead of 64 KB at a time, and the loading
  screen is redrawn at most ten times a second.

**Saves**
- The name the Save page fills in shows the time on your console's clock (it was UTC).

**Menus**
- Actions with no button show a dash instead of `???` on the Controls page.
- No more gaps where PC-only options were taken out of a list (Options > System).
- Crosshair Size shows its value; the empty Sound Quality row is gone.

**Installing or updating:** extract the zip to the root of your SD card (it replaces the app; your saves and
settings stay). First time: copy your game's `.pk3` files too, see the [README](README.md#how-to-install).

If something goes wrong, [send us the log](README.md#reporting-a-problem).

## v1.0.0 (25 November 2026)

The whole campaign, played on a Switch at 60 fps, with menus made for the controller.

**Menus made for the controller**
- The d-pad and the left stick move from option to option, **A** chooses, **B** goes back; no mouse pointer to
  steer (the right stick brings one back if you want it). Left and right change a setting; **A** on a save in the
  Load list loads it.
- The Controls page shows the Switch's buttons (ZR, A, the sticks...) instead of a keyboard's keys; choose an action
  with **A** and press the new button (**+** cancels).
- Options that mean nothing on the Switch are out of the menus: the mouse settings, the PC's video mode, colour
  depth, fullscreen, graphics-card options, the quality presets (they set 640x480), multiplayer and mods.
- "Quit the game?" and the other yes/no questions open on **No**.

**Faster**
- Maps load in 10-13.5 s instead of 13.5-16 s: the game no longer asks the SD card about files that are not there
  (measured on a Switch: escape1 16.1 → 13.5 s, forest 12.8 → 10.5 s).
- Fewer stutters right after a load: the processor stays at full speed until the first frames in game settle.
- 60 fps measured on all 26 maps of the campaign in handheld mode (dam, the busiest, averages 57.6).

**And**
- An icon on the HOME menu.
- HOME and sleep checked on a Switch: the game comes back where it was.

**Installing or updating:** extract the zip to the root of your SD card (it replaces the app; your saves and
settings stay). First time: copy your game's `.pk3` files too, see the [README](README.md#how-to-install).

If something goes wrong, [send us the log](README.md#reporting-a-problem).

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
