# Changelog

What changed for players, newest first. The engineering record (every console session, what it measured) is
[docs/progress-log.md](docs/progress-log.md). There is no public release yet: the entries below are the test builds
("kits") that went to a console.

## Unreleased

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
