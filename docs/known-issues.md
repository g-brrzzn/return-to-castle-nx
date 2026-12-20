# Known issues

[docs](README.md) › Known issues

What is fixed, what is still open, and the evidence (sessions in [progress-log.md](progress-log.md)). Nothing here
stops the game from being played.

## Not yet checked on a console

- **Fixed:** HOME and back, sleep and wake: the game came back from both and played on (kit9).
- **Fixed:** quick save and quick load from the pause menu (kit11, by script).
- **Fixed:** docking and undocking while running: the video follows the mode both ways (1920x1080 and back to
  1280x720) and play goes on (kit14).
- **Still open:** starting from
  the album (applet mode: limited memory; the game uses 480-610 MB of heap in play).
- **Still open (v1.2.0):** how strong the aim assist and the vibration feel, and the motors themselves (the emulator
  logs the `SDL_GameControllerRumble` calls, not the vibration); gyro aiming (`nx_gyro`, off by default): its axes,
  its default sensitivity and how still the view stays with the controller at rest.
- **Evidence:** kit9's log (8 s and 1.2 s frames, then minutes of play); kit14's `[RTC-APPLET]` lines.

## Black surfaces in the emulator after several map loads

- **Seen:** in Ryubing, after several maps loaded in a row, whole world surfaces draw black: triangles of the forest
  ground, a crypt wall, beams and lids. A fresh start on the same map is fine. In about half of the runs of
  `nx/test/blackseq`; when it happens, the same surfaces each time.
- **Not the cause** (each ruled out by a run): the port's changes since kit1 (the kit1 commit shows it too),
  `nx_drawRange`, lightmaps (`r_vertexLight 1`), GL fog (its values logged, sane), the emulator's graphics backend
  (OpenGL and Vulkan) and its memory mode (`SoftwarePageTable`), the texture staging cache (`nx_texStage` 0 and 1
  alike in four `blackseq` runs). The game uploads no world texture with black data,
  and every draw's indices are inside the vertex range it gives.
- **Settled: the emulator's only.** A Switch does not show it: kit8's screenshots of the same views after the same
  seven loads are 0.4-3.6 % black (the emulator: 10-85 %), none of the 54 console screenshots of kit8-kit10 has a
  missing surface, and the tester saw none.

## dam's start runs at 30-35 fps docked

- **Fixed:** the resolution follows the mode (1920x1080 docked) and the CPU boost fix applies there too. kit15:
  escape1 and forest 60 fps docked, still and walking (the GPU 7.8-9.5 ms of the 16.7 ms frame at 768 MHz); dam
  walking 60 fps.
- **Still open:** dam at its start, still: 34 fps docked, frames of 33 ms. The main thread's CPU is 16.1 ms there
  (handheld 14.9 ms, 58.5 fps), so docked it misses the 16.7 ms frame and waits for the next refresh. About 1.5 ms
  less CPU there would hold 60 fps ([performance.md](performance.md)). kit17: the dynamic-light and spline cuts
  take 1.0 ms off there handheld (about 15.1 ms docked, if docked adds the same 0.2-0.3 ms), not yet measured docked.
- **Evidence:** kit15, states `dam-D` and `dam-A` (`profile_report.py --label dam-D`); kit17, `dam-A1a` to `dam-A1b`.

## Loads and the first frames after one

- **Fixed:** loads 33 → 14-15 s and the start 15.4 → 1.9 s (kit7); 10-13.5 s since kit10 (the card is no longer
  asked about loose files that do not exist). The CPU boost now stays on until the first frames in game settle (15
  frames in a row under 40 ms, at most 4 s; kit9: it ends 0.35-1.85 s after the first frame).
- **Kit11:** reading ahead while a file streams changed nothing (−0.1 s); the loading screen redrawn every 100 ms
  saves 0.2-0.35 s. Most of the read wait was a 64 KB read at every small file's header (~3.4 s a load); those reads
  are now cut to the file's size (`nx_pakSmallRead`): kit12 measured escape1 −1.44 s, forest −0.88 s
  (loads 9-10.5 s). Each small file is still one request to the card (~2.2 s a load).
- **Kit14:** Mesa's staging buffers for texture uploads are kept (`nx_texStage`): escape1 10.5-10.8 → 7.8-8.1 s,
  forest 8.8-9.1 → 6.8-7.0 s.
- **Kit15:** the PGO build: escape1 7.6 s, forest 6.65 s, dam 7.85 s handheld (0.2-0.5 s shorter than kit14).
- **Still open:** the card's reads (~2.9 s of each load in the kit14 profile), Mesa's requests for the textures' own
  buffers (~0.7 s), inflate and JPEG decoding (~0.5 s each). kit13's card census of a forest load: 3,665 reads (135 MB) in 2.5-2.6 s, and
  about 0.25 s of opens, entry-type queries and folder opens: the card is under a third of a load.
- **Evidence:** kit9 and kit10 profiles (`profile_report.py --label LD`), `[RTC-LOAD]` lines.

## Occasional long frames

- **Still open:** a few frames of 50-75 ms standing still in escape1 (three in 8 s in one kit6 state, none in
  free play); a 35-38 ms sound mix twice in a minute of play (a sound loaded the first time it plays, which the zip
  reopen should have made cheaper: **UNVERIFIED**).
- **Evidence:** kit6 `N8`, `play` and `manual` states.

## Gyro aiming

- **Fixed:** written (`nx_gyro`), off by default. The turn comes from the wrist motion (sensor Y) and the
  steering-wheel motion (Z) together, the pitch from the tilt (X); every sample since the last frame is averaged, not
  one per frame; the console's zero-drift correction in its standard mode, and a dead zone and ramp on the turn
  rate (`nx_gyroDeadzone`, `nx_gyroTighten`), so the view stays still with the controller at rest or held still
  (the loose mode of the first version let the view creep). A controller connected while playing takes over at
  once. Sensitivity is on the Misc page.
- **Still open:** kit17: with the console on a table and held still the view did not move, but a "turn slowly"
  step read exactly zero too, so whether slow turns get through the standard zero-drift mode is open (or there was no
  turn: the log cannot tell). The axes, the dead zone and the ramp are **UNVERIFIED** (chosen by feel, not measured);
  the default sensitivity (`nx_gyroSensitivity` 1) is a starting point, not measured here; it was
  carried over from the same motion on another Switch port. Reversed directions are fixed with `nx_gyroSign` and
  `nx_gyroPitchSign` set to `-1`.

## Save names used UTC

- **Fixed (not yet checked on a console):** newlib's `localtime()` has no time zone on the Switch, so the Save page's
  automatic name read 00:13 at 21:13 local time (emulator). The game now asks the system for the console's local
  time; the log's `[RTC-TIME]` line at start shows local and UTC side by side.

## Not included

- Multiplayer (single player only).
- Mods other than the base game.
