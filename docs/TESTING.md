# Testing

The method follows [recomp-playbook](https://github.com/g-brrzzn/recomp-playbook) guide 01: each place proves
something different, and every number says where it was measured.

| Where | Proves | Does not prove |
|---|---|---|
| Build | It compiles and links | That it runs |
| Emulator (Ryubing) | No crash, no new error, same images, same game played | **Speed** |
| Console | Speed, memory, the real driver | — |

Anything not measured on the console is **UNVERIFIED** for speed.

## Settings file: `sdmc:/return-to-castle/env.txt`

One `KEY=VALUE` per line, `#` starts a comment. Without the file the game runs with the release settings.

| Key | Default | What it does |
|---|---|---|
| `RTC_LOG` | `1` | Write the log file |
| `RTC_LOG_FILE` | `sdmc:/return-to-castle/logs/{nro}.log` | Log path; `{nro}` is the running NRO's name, so two builds keep two logs. The previous run is kept as `.prev.log` |
| `RTC_DEBUG_OUT` | `1` | Also send every line to `svcOutputDebugString` (it shows in the Ryujinx log) |
| `RTC_ERROR_DIALOG` | `1` | Show fatal errors in the system's error applet. Tests set `0` |
| `RTC_AUTO_EXIT_SECS` | `0` | Quit after N seconds |
| `RTC_PERF_LOG` | `0` | A `[perf]` line every N seconds |
| `RTC_PAD_SCRIPT` | | Buttons to press by themselves (below) |
| `RTC_SWKBD_TEXT` | | Answer the software keyboard with this text instead of showing it (tests) |
| `RTC_HITCH_MS` | `50` | Log every frame at least this long as `[RTC-HITCH]` |
| `RTC_HANG_SECS` | `5` | No frame for this long while in focus: `[RTC-STALL]` |
| `RTC_SYS_LOG` | `0` | Battery, temperatures and memory every N seconds |
| `RTC_MESA_CACHE` | `1` | Mesa's shader disk cache in `sdmc:/return-to-castle/cache` |
| `RTC_CORES_LOG` | 0 | Every N s, how busy each application core was and each thread's CPU share (`[RTC-CORES]`, `[RTC-THREADS]`) |
| `RTC_PROFILE` | 0 | Sample the main thread every N ms (2 is fine) into `profile.txt` next to the log; see Profiling below |
| `RTC_CMD_SCRIPT` | | Console commands at given times: `<ms>:<command>\|<ms>:<command>...`, each `<ms>` after the previous command (e.g. `15000:devmap escape1\|40000:savegame test`) |
| `RTC_ARGS` | | Extra command line, e.g. `+devmap escape1 +set timescale 4` |

The engine's own cvars are the A/B switches: anything a test changes goes in `RTC_ARGS` as `+set`, so one build
can be compared with itself.

## Log lines

| Line | Meaning |
|---|---|
| `[RTC] ...` | Version, image base, the full command line |
| `[RTC-LEVEL] <map> (load frame N ms)` | A map finished loading; the frame it loaded in took N ms |
| `[perf] <t>s fps <f> frame_ms <ms> max_ms <ms> batches <n> verts <n> tris <n> map <map> ab <label> \| p50 p95 p99 \| sv avg/max cl avg/max snd swap avg/max \| gpu avg/max (n) \| cpu frame cl \| cg front back (wall/cpu) \| gpu3d \| flares` | Since the last line: frame rate, frame time percentiles, work per rendered frame (batches are the renderer's shader flushes), and where the time went, in ms: `sv` server and game logic, `cl` the client (cgame, renderer, sound, swap), `snd` sound mixing, `swap` the buffer swap (with vsync, mostly waiting for the screen), `gpu` the GPU's own time from GL timer queries (n results), `cpu` the main thread's CPU time per frame and in the client (from the kernel; the rest of the frame is waiting: GPU, vsync, locks); then the client in pieces, wall and CPU ms per frame: `cg` cgame (which includes `front`), `front` the renderer's front end (culling, sorting, building the surface list), `back` its back end (the GL calls and the swap); `gpu3d` the GPU's time in 3D scenes per frame (the rest of `gpu` is 2D: HUD, menus); `flares` probed, results used, late, unmatched (`nx_flares.c`). `ab` is `nx_abLabel` |
| `[gpu] map <map> ab <label> \| gpu span gap latency \| pre clear sky opaque alpha fog blend post 2d` | Right after each `[perf]` line, the GPU's own clock per frame (`nx_gputime.c`), in ms: `span` from the frame's first GPU timestamp to its last, `gap` the GPU with nothing of ours to do since the previous frame, `latency` from the CPU sending the frame's first command to the GPU reaching it, `clock` the GPU clock's units to real time (every time on the line is already scaled by it; `?` for the first 2 s), then the time per kind of surface (by shader sort: sky and portals, opaque, alpha-tested, fog, blended; `post` the sun, shadows and flares after each scene's list, `2d` the HUD and menus). `nx_gpuTimeline 0` turns it off |
| `[RTC-CLOCK] <why>: cpu .. gpu .. memory .. MHz` | The clocks the system really runs (clkrst): at start, after each `nx_perfConfig` / `nx_gpuBoost` / `nx_gpuClockMHz` change and every `RTC_SYS_LOG` s |
| `[RTC-HITCH] <ms>: server .. client .. (sound .. swap ..)` | One frame of at least `RTC_HITCH_MS`, split by piece |
| `[RTC-STALL] no frame for N ms ...` / `[RTC-STALL] over ...` | No frame for `RTC_HANG_SECS` while in focus, and what the main thread was doing. A long map load is one; a stall with no `over` after it is a hang |
| `[RTC-SYS] ...` | Applet type (full or limited memory), cores, heap size, firmware, performance configuration; battery and temperatures |
| `[RTC-MEM] <why>: heap in use ... hunk free ...` | Memory at start, at each map load, on marks and stalls, every `RTC_SYS_LOG` s |
| `[RTC-MARK] ...` | A tester's mark (hold ZL + ZR, click the left stick) or a script's `@mark` |
| `[RTC] swap interval now N` | The swap interval SDL really uses, at start and on every change (`r_swapInterval` is only a request) |
| `[RTC-CORES] busy core0 ..% core1 ..% core2 ..%` | How busy each core an application may use was over the last second (core 3 is the system's), from the kernel's idle time |
| `[RTC-THREADS] <name>#n core mask prio cpu by ...` | Each thread: ideal core, allowed cores, priority, its share of one core since the last line, and who created it (`profile_report.py --log` names the `image+0x...` callers) |
| `[RTC-SWKBD] ...` | The software keyboard's result |
| `[RTC-GYRO] ...` | Raw motion sensor values, with `nx_gyroLog 1` |
| `[RTC-PAD] ...` | The pad script started, finished, or was rejected |
| `[RTC-CMD] <command>` | A command from `RTC_CMD_SCRIPT` ran |
| `[RTC] module <name>: load <n>, ...` | A built-in game module was loaded; from the second load on, its data and bss were put back to their first state |
| `[RTC-APPLET] ...` | Docked or handheld, in focus or not (at start and on every change) |
| `[RTC-ERROR] <text>` | The engine stopped with a fatal error (its usual `crashlog.txt` is written too) |
| `[RTC-CRASH] ...` | A CPU exception: registers, `image+0x...` offsets and the frame chain, ending with `[RTC-CRASH] end` |
| `[RTC-EXIT] ...` | Auto exit, or the normal exit |

### Reading a crash

Each build keeps its ELF next to the NRO (`release/return-to-castle-nx.elf`). Keep the ELF of every build you test.

```sh
aarch64-none-elf-addr2line -f -C -i -e release/return-to-castle-nx.elf 0x<offset> 0x<offset> ...
```

Use the `image+0x...` values (the ELF is linked at 0). In an emulator run, Ryujinx also prints its own
`PrintGuestStackTrace` and registers above an `InvalidAccessHandler` line: read those the same way before guessing a
fix (playbook guide 05).

## Profiling

With `RTC_PROFILE=2` a thread pauses the main thread every 2 ms, reads where it is and the calls that led there (the
frame pointer chain, which goes through the game exactly even when the sample is deep in Mesa or libnx), and counts the
sample under the frame phase (`cgame`, `renderer front end`, `renderer back end`, `swap`, `server`, ...) and the
`nx_abLabel` of the moment. Every 30 s the table goes to `logs/profile.txt`. On the PC, with the ELF of the same build
(`release/return-to-castle-nx.elf`, or `pc/` in a console kit):

```
python nx/tools/profile_report.py profile.txt return-to-castle-nx.elf [--label A] [--phase "back end"] [--top 25]
```

With `--log` and the game's log instead of `profile.txt`, it prints the `[RTC-CORES]` and `[RTC-THREADS]` lines with
the creating calls named.

It prints the split by phase and label, how much was waiting in the kernel, the functions where the thread was (all
samples, and running ones only: the CPU work), inclusive time, and for waits the game function that waited and the
driver or system call it waited in. Example from Ryubing: `RB_TestFlare` waited in `nvFenceWait`, a depth read that
made the CPU wait for the GPU every frame (now `nx_flares.c`).

## Measuring in the emulator

The `bench` test loads forest and escape1 and stands at each start (the scenes of the console kits) for 8 s, with
no frame cap: about 72 s a run (it was 3.5 min with sfm and 15 s each). `nx/tools/bench_report.py` summarises a run and compares it with a saved one:

```
powershell -File nx/test/emu_run.ps1 -Test bench -GameDir <game>\Main -Secs 360
python nx/tools/bench_report.py <testhome log> --save before        # once
python nx/tools/bench_report.py <testhome log> --base before        # after a change
```

What it measures, and what it does not:
- The main thread's CPU time per frame and its pieces (cgame, renderer front end, back end) follow the guest
  code's work: a CPU change shows there. Against kit3 on the console in the same scenes, the console takes about
  1.5 to 2.5 times the emulator's CPU time. Run to run noise is about 10% (6% with 15 s states): for a change
  under ~10%, run it twice.
- The work per frame (batches, vertices, flare probes) is the same as on the console.
- Not the frame rate: Ryubing presents at the PC monitor's rate (165 fps here on every map).
- Not the GPU: Ryubing's timer queries return 0. GPU time and how frames reach the screen are console only
  (the console kits measure them by state).
- The profiler works the same; keep the ELF of each build to name an old profile.

## Pad script

`RTC_PAD_SCRIPT=<ms>:<key>[+<key>][:<hold_ms>],...`

- `<ms>`: wait after the previous step started (the first step counts from the first frame).
- `<key>`: Switch names `a b x y plus minus l r zl zr lstick rstick dup ddown dleft dright lup ldown lleft lright
  rup rdown rleft rright`, or any engine key name (`enter`, `escape`, `space`, `w`, `f1`, `pad0_a`, ...).
  `wait` presses nothing.
- `<hold_ms>`: how long the keys stay down, 100 by default.

Example: `RTC_PAD_SCRIPT=3000:a,1500:ddown,500:a:200,10000:wait,0:plus`

The keys go through the engine's own event queue, so the same script plays the same way in the emulator and on the
console. Stick directions (`lup`, `rright`, ...) are bound to movement and look (`nx_input.c`), so in play they walk and
turn; in a menu they move the menu cursor like a stick at full tilt (`nx_uipad.c`), and `a` clicks.

**Menus need the cursor.** Every map opens on its pregame screen, whose forward arrow sits at about (600, 450) of
the menu's 640x480 space; the cursor starts at (0, 0) each time the UI module loads. The tests use
`rright:1200,1400:rdown:900,1100:a` at the default `nx_uiCursorSpeed` (500 units/s).

**Command script actions.** Besides console commands, `RTC_CMD_SCRIPT` takes actions that wait for the game, so
a script follows the real loading times instead of guessing them:

| Action | Does |
|---|---|
| `@waitlevel [s]` | Waits until a map has loaded since the last console command and a menu has the input (its pregame screen); logs `[RTC-LOAD] <map>: N ms` from the command |
| `@waitgame [s]` | Waits until no menu, console or camera cutscene has the input |
| `@skipcam [s]` | While a camera cutscene runs, presses enter every 0.7 s |
| `@cursor dx dy` | Moves the menu cursor (640x480 units; `-2000 -2000` reaches the corner) |
| `@key k`, `@hold k ms` | Presses, or holds, a key (pad names as in pad scripts) |
| `@mark text`, `@mem` | A `[RTC-MARK]` or `[RTC-MEM]` line |

The pregame screen in three steps: `@cursor -2000 -2000`, `@cursor 600 450`, `@key mouse1`.

**Single player maps:** use `spdevmap` (or `spmap`). `devmap` starts a free-for-all game, where saving and the
single-player rules are off.

## Emulator runs

Ryubing 1.3.3, portable, in `_work/emu/ryubing-1.3.3/` (not in git). Copy your existing portable Ryubing folder there,
without its `portable/` data except `Config.json`. Homebrew needs no firmware or keys.

```powershell
powershell -File nx/test/emu_run.ps1 -Test h0
powershell -File nx/test/emu_run.ps1 -Test smoke -GameDir "D:\Games\RTCW\Main" -Secs 240
powershell -File nx/test/emu_run.ps1 -Test level -GameDir "D:\Games\RTCW\Main"
powershell -File nx/test/emu_run.ps1 -Test h0 -Docked
```

- `-Docked` runs in TV mode (Ryubing is docked unless `--disable-docked-mode` is passed, which the script does by
  default).
- `-ExtraArgs` is appended to the test's `RTC_ARGS`.
- Each run with `-GameDir` starts from an empty `testhome` (fresh config, no saves) unless `-KeepHome`.
- `screenshotJPEG` in a command script writes to `testhome/main/screenshots/`. The tests set `nx_readbackWide 1`:
  Ryubing returns only a quarter of each row on a plain read (`nx_readback.c`).
- With `-GameDir`, the script also sets `fs_homepath` to `sdmc:/return-to-castle/testhome`, so configs and saves stay
  on the emulated card instead of going through the junction into your game folder.

The script copies the NRO and the test's files to the emulated card, starts Ryubing headless, stops at
`[RTC-EXIT]` or a crash, and prints the game's log. `-GameDir` links your own game folder as `main/` (a junction,
never a copy). Exit code 0 means the run reached its exit with no `[RTC-CRASH]` or `[RTC-ERROR]`.

### Tests

| Test | Needs | Covers |
|---|---|---|
| `h0` | Nothing: `nx/test/h0/` holds a tiny base game written for this project | Start-up, file system, desktop GL context on Mesa, sound, controller, the built-in UI module, 20 s of menu frames, auto exit |
| `smoke` | Your game files | 15 s of main menu, `spdevmap escape1`, the pregame screen with the controller, a screenshot, walking and firing, `savegame`, `loadgame` |
| `level` | Your game files | `spdevmap village1` (edit the map in its `RTC_CMD_SCRIPT`), pregame with the controller, god mode, play by script, a screenshot. With `-Env "RTC_PROFILE=2"`, a quick profile |
| `savemenu` | Your game files | The pause menu with the controller: Save, the name the page fills in, the Save button. Passes when `save/escape1_<date>_<time>.svg` is written |
| `aspect` | Your game files | Screenshots for the 16:9 layout (main menu, pregame, HUD, pause menu), the quick save, the quick load question (cancelled with B, then loaded with A) and the Save page's automatic name. Compare `cg_fixedAspect` values with `-Env "RTC_ARGS=... +set cg_fixedAspect N"` |
| `console-quick` | Your game files | The console session with each state held 2-3 s instead of 10-12 (generated with it by `nx/test/console/make_env.py`): checks the session goes through in ~6 min instead of ~21; `-Env "RTC_AUTO_EXIT_SECS=420"` |
| `console` | Your game files | The console session (below); in the emulator with `-Env "RTC_AUTO_EXIT_SECS=900;RTC_ERROR_DIALOG=0"` |
| `levels` | Your game files | Every campaign map in order, 40 s each, each one past its pregame screen and played a little, to catch state carried across map changes |

### Results

| Date | Build | Where | Result |
|---|---|---|---|
| 2026-11-24 | f11077f7 + phase 1 | Ryubing 1.3.3 | Pass. GL 4.3 compatibility profile on Mesa 20.1 nouveau, 1920x1080, menu frames for 20 s, auto exit. Known: the controller is reopened once per npad slot at start; binding the IPv4 socket fails (`0.0.0.0` does not resolve in the emulator; unknown on the console) |
| 2026-11-24 | ab089383 + fixes | Ryubing 1.3.3 | Pass, handheld (1280x720) and docked (1920x1080). Controller opened once; the UI module reloaded 3 times (two `vid_restart`), reset to its first state each time; frame limiter at `com_maxfps` (76) by sleeping. Not testable here: docking while running, HOME/sleep focus changes (UNVERIFIED) |
| 2026-11-24 | 0027182a + input | Ryubing 1.3.3, GOG game files | `smoke` pass: main menu, `spdevmap escape1`, pregame screen with the controller cursor and A, walking and firing, `savegame` wrote `rtcsmoke.svg` (and the game's autosave), `loadgame` reloaded qagame reset to its first state. `level` pass: `village1` at 1280x720, full-width screenshot. `levels` pass: all 26 campaign maps loaded, each pregame passed with the controller, qagame and cgame loaded 26 times each, no error or crash |

Heaviest maps in the `levels` run by median vertices per frame (emulator, so scene load only, **not speed**): `sfm`
(~12.0k, peak 17.5k), `forest` (~11.9k), `boss2` (~10.8k), `xlabs` (~10.6k). Good candidates for the `level` test
and for console measurements.

## Console sessions

Only the console measures speed, memory and the real driver, and a tester's time is scarce, so one session answers
as much as it can (recomp-playbook guide 06).

```powershell
powershell -File nx/test/stage_console.ps1 -Label kit1
```

builds the app with the label in its version and makes `release/console-kit1/`: `sd/` to copy to the card,
`LEIA-ME.txt` with the steps, the ELF kept in `pc/` for reading crash offsets, and a SHA-256 manifest.

The session is generated: `python nx/test/console/make_env.py` writes `nx/test/console/env.txt` and, with the same
steps and 2 s states, `nx/test/console-quick/env.txt`, which runs in the emulator first to check that the session
goes through (`emu_run.ps1 -Test console-quick`). Each state is a label (`nx_abLabel`) standing still in the same
scene, 8 s; what changes between states happens under the label `-`. The current one (kit7), about 3 minutes
automatic and 4 for the tester, handheld:

1. **Loads and saves:** startup, `forest` (load, `N3` standing still, a save by command, 17 s of play), `escape1`
   (the same), then the forest save loaded from `escape1` (`@waitgame` gives its time: a save has no pregame
   screen). Each save's time is the `[RTC-HITCH]` after its mark.
2. **Manual:** quick save (X) and quick load (Y, then A) from the in-game menu; HOME and back; a minute docked;
   sleep and wake.

Every line of the log is on: `[perf]` and `[gpu]` every second, the profile, cores and threads every 5 s, battery,
temperatures, clocks and memory every 10 s, every hitch and stall.

Compare states only by their `ab` label within one session; compare frame times only between similar loads
(`batches`, `verts`).

### Console results

**kit1, 2026-11-24, handheld, firmware 23.0.1, title override (full memory):** the automatic part ran through.
- Heavy scenes ran at **30 fps**: p50 33.3 ms with the GPU at 10-16 ms per frame and `swap` near 0; light scenes
  (`boss2`, `xlabs`, ~1.1-1.5k vertices) at 60. Double-buffered vsync at 60 Hz: a frame a little over 16.7 ms waits
  for the next refresh. In free play on `escape1`, 182 frames over 50 ms (median 53 ms), some from game logic
  (`server` 50+ ms).
- `nx_gpuBoost` A/B inconclusive: the script walked during the states, so the scenes differed. kit2 stands still.
- Loads took **26-33 s** per map (9-11 s in Ryubing), almost all of it the client loading after the server
  spawned (1.4-2 s). kit2 measures the card reads.
- Heap in use 480-580 MB in play: fine with full memory; applet mode not tried.
- Found: SDL's text input opened the system keyboard at every input restart and left it up (fixed: no
  `SDL_StartTextInput` on the Switch); SDL mapped buttons by position, so A went back and B confirmed (fixed:
  `SDL_GAMECONTROLLERCONFIG` by label); look and menu cursor far too fast (fixed: input defaults version 2,
  ~200/140 degrees a second at full tilt with a squared curve, cursor 250).

**kit2, 2026-11-24, handheld, title override:** the automatic part ran through; the tester played `escape1`, saved
and loaded through the menus.
- Standing still, `nx_gpuBoost 1` changed nothing: `sfm` 33.3 ms in A, B and A2, `forest` the same (GPU 12-18 ms).
- With `r_swapInterval 0` and a `vid_restart`, `forest` still ran at 33.3 ms: either vsync stayed on (the engine
  only reports a failed `SDL_GL_SetSwapInterval` with `developer 1`) or the frame is bound elsewhere. kit3 logs the
  interval SDL really has and the main thread's CPU time.
- `escape1` in free play: 20-30 fps (frames of 33 and 50 ms, GPU 15-22 ms): the "stuttering aim" the tester felt.
  With the in-game menu open, 50 ms frames.
- Loads 21-28 s, of which 6-8 s reading the card (73-92 MB per map).
- Found: HUD and menus stretched from 4:3 (fixed: `cg_fixedAspect 2` by the video defaults, version 2); saving
  needed typing a name (fixed: the name is filled in, and the quick save on X / Y).

**Profiler findings in Ryubing, 2026-11-24** (Mesa is the same as on the console; times are not):
- In the renderer's back end, 22-30% of samples waited in `nvFenceWait` under `RB_TestFlare`: each flare's
  `glReadPixels` of one depth value waits for the GPU to finish everything, so the CPU and GPU take turns. On the
  console this would explain frames of CPU + GPU (33-50 ms with the GPU at 15-22 ms).
- A pixel buffer does not avoid it (Mesa 20.1 reads depth as float through the CPU), nor does reading an occlusion
  query (nvc0 keeps queries in one buffer, so waiting for an old one waits for the newest; "available" never says yes).
  An occlusion query whose result the GPU writes into a buffer of its own (`GL_ARB_query_buffer_object`), read 2
  frames later, does: back-end waits fell to 7.5%, every result used, in-game screenshots the same as with the
  engine's read. kit3 compares the modes on the console (`A` queries, `F0` the engine's read, `F3` no depth test).

The tests wait for the game (`@waitlevel`, `@cursor`, `@waitgame`) instead of pressing buttons at fixed times: the
16:9 menus (`cg_fixedAspect 2`) moved what the timed pad scripts clicked.
- Cores and threads (`RTC_CORES_LOG`): the main thread runs alone on core 0 (mask 1) and does everything; cores 1
  and 2 sit nearly idle; Mesa starts no thread; the only other one is SDL's audio (any core). A second thread for
  the renderer's back end or sound would have two free cores.

**kit3, 2026-11-24, handheld:** standing still, 720p unless noted.
- escape1 (flares): the back end spent 26 ms of CPU a frame in `glFinish` before the swap, busy-waiting in
  `nouveau_fence_wait` (69% of back-end samples): the async flares had stopped syncing but `RB_TestFlare` still set
  `glState.finishCalled = qfalse`. With the engine's flare read (F0) the CPU slept instead (6 ms of CPU a frame).
  Fixed. At 960x540 it ran at 60 fps (16.8 ms, GPU 7 ms).
- forest (no flares): 30 fps in every state, 960x540 too (CPU 5 ms, GPU 8.8 ms); 87% of the back end slept in
  `nwindowDequeueBuffer`. Vsync off changed nothing. kit4 tests waiting for the GPU before the swap (`nx_swapWait`).
- GPU at 720p: forest 17 ms, escape1 13-14 ms, sfm 12 ms; 960x540 halves it.
- Cores: the main thread (any core) does everything; core 2 idle; Mesa has no thread; SDL's audio thread.
- Loads 21-25 s, 6-7 s of it reading the card.

**kit4, 2026-11-24, handheld:** standing still, 720p unless noted (about 17 minutes: too long; kit5 is 7).
- Waiting for the GPU before the swap changed nothing: forest 33.3 ms with `nx_swapWait` 0, 1 and 2, escape1 at
  960x540 60 fps without it and a little worse with it. `glFinish` (1) spins: 27 ms of CPU a frame; the fence (2)
  sleeps. So the frame is not queued too early.
- But the wait measured the GPU: after the CPU had sent the whole frame, the GPU took 27.6 ms more in forest
  (GL timer 17.3), 15.5-17.5 at 960x540 (timer 8.8-11.6), escape1 22.6 (13.3-14.4) and 11.5 (6.8-7.5): 1.6-1.8
  times the timer. That fits 30, 30, 30 and 60 fps. The timer leaves something out; kit5 times the frame by parts.
- What each feature costs the GPU (`gpu3d`, forest / escape1, against 16.7 / 13.3 ms): `r_fastsky 1` -11% / -20%,
  no fog -18% / -13%, `r_lodbias 2` -26% / 0, no flares 0 / -8%; dynamic lights, bilinear filtering, the sun,
  `r_picmip 1` and detail textures about 0. Texture size changing nothing points away from texture bandwidth.
- The main thread's CPU: 4-7 ms a frame, a fifth of one core at 30 fps. The CPU is not what holds it back.

**kit5, 2026-11-24, handheld:** standing still, 720p. ~7 minutes.
- **The GPU ran at 76.8 MHz the whole game** (`[RTC-CLOCK]`). The port asked for the CPU boost at start
  (`appletSetCpuBoostMode(FastLoad)`, for loading) and never turned it off; it is a configuration of its own
  (`0x9222000A`: CPU 1785, GPU 76.8, memory 1331.2) that wins over the others. Every `nx_perfConfig` was accepted
  and read back, and the clocks did not move: that is why `nx_gpuBoost` never did anything (kit2).
- With the GPU set straight to 460.8 MHz (`C460`): **forest and escape1 at 1280x720 ran at 60 fps**, the GPU at
  3.6 and 3.0 ms on its timer (17.0 and 13.7 at 76.8 MHz). Fixed: the boost only while loading (`nx_cpuBoost`).
- **The GPU's clock runs at 0.614 of real time:** frames 33.3 ms apart were 20.48 apart on it in every 30 fps
  state (a frame's `span` plus `gap`), and 10.24 in the 60 fps ones. So the GL timer read 1.63 times short (kit4's
  1.6-1.8). The `[gpu]` line and the `[perf]` line's `gpu` and `gpu3d` are now scaled to real time by the ratio
  measured from the frame periods (`clock` on the `[gpu]` line). In real time, forest at 720p: 27.6 ms of GPU at
  76.8 MHz, 5.8 at 460.8.
- The GPU's frame: opaque surfaces 73-78% in forest and 60-67% in escape1, sky 7-11%, what follows the scene's
  list (sun, shadows, flares) 6-13%, blended 5-14%; the 2D almost nothing. Resolution cuts the GPU time less than
  the pixels: forest R90/R80/R75 -15%, -29%, -36% (pixels -19%, -36%, -44%). The timeline costs nothing (`T0`).
- The main thread at 60 fps (CPU at 1785 MHz): 42% running, about 7 ms a frame. Without the boost the CPU runs at
  1020 MHz in play; kit6 measures it.

**kit6, 2026-11-24, handheld:** ~5 minutes; the tester played escape1 for a minute.
- **60 fps as shipped** in every state, standing still, in the scripted play and in the tester's play (p50 16.7 ms,
  p99 20-24, the worst frame of the tester's play 32 ms). The clocks in play: CPU 1020, GPU 307.2, memory 1331.2.
  The GPU takes 5-7 ms of the 16.7 (real time), the main thread 7.5-9.5 ms of CPU.
- The control: the boost left on (`B2`) gave 30 fps again, the GPU at 27 ms. GPU 384 / 460.8 (`N4`, `N8`) and the
  CPU at 1785 (`K17`) changed nothing visible at 60 fps; `0x00020002` (CPU 1224) is refused (`0x494`).
- **Loads got slower:** forest 24.5 -> 33.0 s, escape1 29.3 -> 32.6, startup 8.8 -> 15.4 s. The profile: 77 s of
  load samples ran outside the boost (it was only in `SV_SpawnServer` and `CL_InitCGame`), most of it the UI's
  restart parsing its menus; and the whole CPU's clock is the system's file service's too. 38 s of it was
  `unzOpenInternal`: every file the game modules open (`uniqueFILE`) opened its pk3 again and searched the zip's
  central directory from the end (~70 small reads on the SD card). Fixed: the boost from connecting to the first
  frame in game and around every video restart; `unzReOpen` copies the open pak's state instead (emulator: forest
  11.5 -> 8.7 s, startup 3.1 -> 1.3 s).
- **Saves took 3.5-4.6 s** (the one at each map's start): `G_SaveGame` writes in small pieces, flushed to the card
  every 1 KB. Fixed: a 64 KB buffer for written files (emulator: 25 write calls -> 1).
- Every startup restarts the video once ("first run preset changed the video mode"); the line now says what the
  values were.

**kit7, 2026-11-24, handheld:** ~3 minutes automatic; then 9 minutes at 60 fps in forest (the manual steps,
quick save/load, HOME, dock and sleep, were not done: still to test).
- **Loads:** forest 33.0 -> 14.0 s (-58%; kit5 24.5), escape1 32.6 -> 15.2 s (-53%), a save loaded from another
  map 11.1 s. Startup's first frame 15.4 -> 1.9 s.
- **Saves:** the one at a map's start 3.6-4.6 s -> 0.36-0.60 s, a save by command 0.15-0.17 s.
- 60 fps in every state and in play, as in kit6.
- The startup's video restart: `r_mode` was 3. Closing from HOME ends the process without a quit, so the engine's
  PID file stays, and at the next start it takes the last run for a crash and sets the "safe" video mode (640x480,
  `com_abnormalExit`), which the port then put back with a second restart. Fixed: on the Switch a stale PID file is
  only reported (emulator, a run killed and one after it: no restart).
