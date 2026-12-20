# Settings reference

[docs](README.md) › Settings

Every setting the port adds, and the engine settings it changes. Two kinds:

- **Cvars** (`nx_*` and the engine's own): set with `+set name value` in `RTC_ARGS` (below), or in the game's
  console. Cvars marked *saved* go into `sdmc:/return-to-castle/main/wolfconfig.cfg` and stay; the others last one
  run, so a test never changes the game for later.
- **The settings file** `sdmc:/return-to-castle/env.txt` (`RTC_*`): read once at start. Without the file the game runs
  with the release settings. One `KEY=VALUE` per line; `#` starts a comment.

To change a saved cvar once, start the game with a line like this in `env.txt`, then remove the line (or keep it:
it is applied at every start):

```text
RTC_ARGS=+set nx_gyro 1
```

## Controls

| Cvar | Default | Saved | What it does |
|---|---|---|---|
| `nx_uiPad` | `1` | yes | In menus: A clicks, B and + go back, the d-pad sends arrows, a stick moves the menu cursor |
| `nx_uiPadSpatial` | `1` | yes | In menus the d-pad and the left stick move the focus by the items' place on the screen: up and down walk a list and reach a row of tabs only from its top (back to the open tab), left and right walk a row; a menu that is one row (the main menu) also walks with up and down. `0`: the order in the .menu file, as on PC |
| `nx_uiCursorSpeed` | `250` | yes | Menu cursor speed at full tilt, in the menu's 640x480 units per second |
| `nx_stickCurve` | `2` | yes | Response curve of the look stick: 1 linear, 2 squared (fine aim near the centre) |
| `nx_inputDefaults` | `0` → current | yes | Version of the controller layout applied once; each version sets only what it adds, so your own bindings stay |
| `nx_aimAssist` | `0.5` | yes | Aim assist, `0` off to `1` the most (Options > Controls > Misc > Aim Assist): near a living enemy in sight the turning slows (to 70% at `0.5`, 25% at `1`, on him), and while a stick moves the view turns toward him; above `0.5` it grows faster, and a new enemy coming near the crosshair while a stick moves gets a short quick pull (`nx_aimassist.c`) |
| `nx_aimAssistLog` | `0` | no | `1`: `[RTC-AIM]` lines, what the aim assist sees and does |
| `nx_lookSpeed` | `1` | yes | Look speed, `0.25` to `2` (Options > Controls > Misc > Look Speed): multiplies the right stick's turning and the turn buttons' (`nx_look.c`) |
| `nx_lookInvert` | `0` | yes | `1`: up and down swapped for the right stick and the look buttons (Misc > Invert Look) |
| `nx_rumble` | `0.5` | yes | Vibration, `0` off to `1` (Misc > Vibration): pulses for the player's shots, damage taken and explosions nearby; `0.5` plays them as written, `1` twice as strong (`nx_rumble.c`; **UNVERIFIED**: strengths not felt on a console) |
| `nx_rumbleLog` | `0` | no | `1`: a `[RTC-RUMBLE]` line per pulse asked |
| `nx_gyro` | `0` | yes | Gyro aiming, Misc > Gyro Aiming |
| `nx_gyroSensitivity` | `1` | yes | Gyro sensitivity, 0.25-3, Misc > Gyro Sensitivity (1 is about 360 degrees of view per turn of the controller) |
| `nx_gyroRoll` | `1.25` | yes | How much the steering-wheel motion (turning the screen in its own plane, sensor Z) adds to the wrist motion (one wrist in, the other out, sensor Y); `0` uses the wrist motion only |
| `nx_gyroPitch` | `1` | yes | Up and down against turning (sensor X, tilting the screen forward or back) |
| `nx_gyroSign`, `nx_gyroPitchSign` | `1` | yes | `-1` to reverse the turn or the pitch |
| `nx_gyroDrift` | `1` | yes | The console's zero-drift mode: `0` loose, `1` standard (the system's), `2` tight. Loose lets slower turns through but also the sensor's own drift (the view creeps with the controller at rest). Applied as soon as it changes |
| `nx_gyroDeadzone` | `0.75` | yes | Turn rate the gyro ignores, in degrees per second: the drift left after the console's correction and a still hand's tremor |
| `nx_gyroTighten` | `3` | yes | Turn rate, in degrees per second, from which the gyro's motion is whole; between `nx_gyroDeadzone` and this it is scaled down in proportion (a shaking hand barely moves the view, a slow deliberate turn still does). `0`: no ramp |
| `nx_gyroLog` | `0` | no | The averaged sensor axes, and how many new samples each frame had, in the log (`[RTC-GYRO]`) |

## Video

| Cvar | Default | Saved | What it does |
|---|---|---|---|
| `nx_autoResolution` | `1` | yes | The resolution follows the mode: 1280x720 handheld, 1920x1080 docked, with a video restart on docking and undocking |
| `nx_resolutionScale` | `1` | yes | Render below the screen's size (0.25-1, sizes rounded to multiples of 4); the system scales it up. Applied at the next video restart (`nx_vidRestart`) |
| `nx_videoDefaults` | `0` → current | yes | Version of the port's video defaults applied once (below) |
| `nx_dlightNeon` | `1` | yes | The dynamic lights' vertex loop in NEON (`nx_dlight.c`). `0`: the engine's loop; `2`: both, the engine's result used and the differences counted (`[RTC-DLIGHT]`). Only with `r_dlightBacks 1` |
| `nx_splineCache` | `1` | yes | A spline's distances summed once when it is built, not on every call (dam's searchlights). `0`: summed on every call; `2`: both, the old result used and the differences counted (`[RTC-SPLINE]`) |
| `nx_drawRange` | `1` | yes | Give Mesa each draw's vertex range (`glDrawRangeElements`) so it does not scan the indices |
| `nx_flareAsync` | `1` | yes | Lens flares: 1 occlusion queries read two frames later (no wait), 0 the engine's depth read (waits for the GPU every flare), 2 the query read at once, 3 no depth test |

The port's video defaults (applied once, then yours to change):

| Version | Sets |
|---|---|
| 1 | `r_swapInterval 1` and `com_maxfps 60` (one frame per refresh: the game's default 76 judders on a 60 Hz screen), `r_picmip 0` (full-size textures) |
| 2 | `cg_fixedAspect 2` (HUD and menus in their own proportions on 16:9, anchored to the corners) |

Command: `nx_vidRestart` restarts the video at the Switch's resolution and scale.

## Performance and clocks

| Cvar | Default | Saved | What it does |
|---|---|---|---|
| `nx_cpuBoost` | `1` | no | The system's CPU boost (CPU 1785 MHz) while loading: 1 from the start to the main menu, during each map load (from the server's map load to the first frame in game) and video restart; 0 never; 2 always (**the GPU then runs at 76.8 MHz**: 30 fps) |
| `nx_loadDrawMs` | `100` | yes | While a map loads, redraw the loading screen at most once per this many ms (each redraw waits for the screen's refresh); `0` redraws after everything loaded, as iortcw does |
| `nx_pakPrefetch` | `0` | yes | `1`: while a file inside a pk3 streams (two 256 KB blocks read in a row), a thread on core 2 reads the next block while the game inflates this one. Off: kit11 measured it at −0.1 s a load |
| `nx_pakSmallRead` | `1` | yes | The read at a file's header in a pk3 is cut to the header and data's size (rounded up to 4 KB) instead of 64 KB; `0` reads 64 KB |
| `nx_texStage` | `1` | yes | Mesa's staging buffer for each texture level upload is kept once its copy has finished (up to 512 buffers, 32 MB) and given to the next upload of the same size, instead of a new buffer object each level; the cache is freed when a load settles and before every video restart (`nx_texstage.c`). `0`: a new buffer each level |
| `nx_gpuBoost` | `0` | yes | Handheld configuration `0x92220008` (GPU 460.8 MHz instead of 307.2). Not needed: 720p already runs at 60 fps. Costs battery |
| `nx_perfConfig` | `0` | no | Tests: any handheld performance configuration, in hex (`0x00020003` usual, `0x00020001` memory 1600, `0x00020004` GPU 384, `0x92220008` GPU 460.8, `0x92220007` both). Wins over `nx_gpuBoost` |
| `nx_gpuClockMHz` | `0` | no | Tests: the GPU clock set straight (307.2, 384 or 460.8); 0 puts back the clock found before; put back on exit too |
| `nx_cpuClockMHz` | `0` | no | Tests: the same for the CPU (1020, 1224, 1785) |
| `nx_swapWait` | `0` | no | Tests: wait for the GPU before the swap: 1 `glFinish` (spins the CPU), 2 a fence polled with sleeps |
| `nx_gpuTimeline` | `1` | no | The GPU timeline behind the `[gpu]` log line (costs nothing measurable) |

## Tests and logging

| Cvar | Default | What it does |
|---|---|---|
| `nx_abLabel` | `-` | A label printed on every `[perf]` and `[gpu]` line and on profile samples, so one session compares states |
| `nx_readbackWide` | `0` | Screenshots through a 4x wider target: Ryubing returns only a quarter of each row on a plain read |
| `nx_logAsync` | `0` | `1`: the log goes to memory and a thread of its own writes it to the card once a second, instead of the main thread flushing it every second. Markers and crashes still write at once. kit13: no change in frames or loads (each log write is ~8-10 ms of card time, which the frame's slack absorbs) |

## The settings file (`env.txt`)

| Key | Default | What it does |
|---|---|---|
| `RTC_ARGS` | | Extra command line, e.g. `+set nx_gyro 1` or `+spdevmap escape1` |
| `RTC_LOG` | `1` | Write the log, `sdmc:/return-to-castle/logs/` |
| `RTC_LOG_FILE` | `sdmc:/return-to-castle/logs/{nro}.log` | Log path; `{nro}` is the running NRO's name, so two builds keep two logs. The previous run's log is kept as `.prev.log` |
| `RTC_DEBUG_OUT` | `1` | Every line to `svcOutputDebugString` too (it shows in the emulator's log) |
| `RTC_ERROR_DIALOG` | `1` | Fatal errors in the system's error applet; tests set `0` |
| `RTC_MESA_CACHE` | `1` | Points Mesa's shader cache at `sdmc:/return-to-castle/cache`. devkitPro's Mesa 20.1 is built without the disk cache (its `disk_cache.c` defines nothing), and Mesa does not cache fixed-function programs anyway, so the folder stays empty |
| `RTC_PERF_LOG` | `0` | A `[perf]` and a `[gpu]` line every N seconds |
| `RTC_SYS_LOG` | `0` | Battery, temperatures, clocks and memory every N seconds |
| `RTC_CORES_LOG` | `0` | How busy each core was, and every thread's CPU share, every N seconds |
| `RTC_FS_CENSUS` | `0` | Every SD card request (libnx's file calls: reads, writes, flushes, opens, creates, deletes, renames, entry types, folder opens) counted with its bytes and time, main thread apart from the others: an `[RTC-FS]` line every N seconds, before each map load and over it |
| `RTC_PROFILE` | `0` | Sample the main thread every N ms (2 is fine) into `profile.txt` beside the log |
| `RTC_HITCH_MS` | `50` | Log every frame at least this long |
| `RTC_HANG_SECS` | `5` | No frame for this long while in focus: a `[RTC-STALL]` line, with what the main thread was doing |
| `RTC_AUTO_EXIT_SECS` | `0` | Quit after N seconds |
| `RTC_CMD_SCRIPT` | | Console commands and test actions at given times ([TESTING.md](TESTING.md#pad-script)) |
| `RTC_PAD_SCRIPT` | | Buttons pressed by themselves |
| `RTC_SWKBD_TEXT` | | Answer the software keyboard with this text instead of showing it |

What each log line means: [TESTING.md](TESTING.md#log-lines).
