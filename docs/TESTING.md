# Testing

[docs](README.md) › Testing

The method follows [recomp-playbook](https://github.com/g-brrzzn/recomp-playbook) guide 01: each place proves
something different, and every number says where it was measured.

| Where | Proves | Does not prove |
|---|---|---|
| Build | It compiles and links | That it runs |
| Emulator (Ryubing) | No crash, no new error, same images, same game played; the CPU work of a change ([below](#measuring-in-the-emulator)) | **Frame rate, GPU time** |
| Console | Speed, memory, the real driver | — |

Anything not measured on the console is **UNVERIFIED** for speed.

## Settings file: `sdmc:/return-to-castle/env.txt`

One `KEY=VALUE` per line, `#` starts a comment. Without the file the game runs with the release settings. Every
key, and every cvar the port adds: [settings.md](settings.md).

The engine's own cvars are the A/B switches: anything a test changes goes in `RTC_ARGS` as `+set`, so one build
can be compared with itself.

## Log lines

| Line | Meaning |
|---|---|
| `[RTC] ...` | Version, image base, the full command line |
| `[RTC-LEVEL] <map> (load frame N ms)` | A map finished loading (a new `sv_serverid`: the same map loaded again or a saved game counts too); the frame it loaded in took N ms |
| `[perf] <t>s fps <f> frame_ms <ms> max_ms <ms> batches <n> verts <n> tris <n> map <map> ab <label> \| p50 p95 p99 \| sv avg/max cl avg/max snd swap avg/max \| gpu avg/max (n) \| cpu frame cl \| cg front back (wall/cpu) \| gpu3d \| flares` | Since the last line: frame rate, frame time percentiles, work per rendered frame (batches are the renderer's shader flushes), and where the time went, in ms: `sv` server and game logic, `cl` the client (cgame, renderer, sound, swap), `snd` sound mixing, `swap` the buffer swap (with vsync, mostly waiting for the screen), `gpu` the GPU's own time from GL timer queries (n results), `cpu` the main thread's CPU time per frame and in the client (from the kernel; the rest of the frame is waiting: GPU, vsync, locks); then the client in pieces, wall and CPU ms per frame: `cg` cgame (which includes `front`), `front` the renderer's front end (culling, sorting, building the surface list), `back` its back end (the GL calls and the swap); `gpu3d` the GPU's time in 3D scenes per frame (the rest of `gpu` is 2D: HUD, menus); `flares` probed, results used, late, unmatched (`nx_flares.c`). `ab` is `nx_abLabel` |
| `[gpu] map <map> ab <label> \| gpu span gap latency \| pre clear sky opaque alpha fog blend post 2d` | Right after each `[perf]` line, the GPU's own clock per frame (`nx_gputime.c`), in ms: `span` from the frame's first GPU timestamp to its last, `gap` the GPU with nothing of ours to do since the previous frame, `latency` from the CPU sending the frame's first command to the GPU reaching it, `clock` the GPU clock's units to real time (every time on the line is already scaled by it; `?` for the first 2 s), then the time per kind of surface (by shader sort: sky and portals, opaque, alpha-tested, fog, blended; `post` the sun, shadows and flares after each scene's list, `2d` the HUD and menus). `nx_gpuTimeline 0` turns it off |
| `[RTC-CLOCK] <why>: cpu .. gpu .. memory .. MHz` | The clocks the system really runs (clkrst): at start, after each `nx_perfConfig` / `nx_gpuBoost` / `nx_gpuClockMHz` change and every `RTC_SYS_LOG` s |
| `[RTC-HITCH] <ms>: server .. client .. (sound .. swap ..)` | One frame of at least `RTC_HITCH_MS`, split by piece |
| `[RTC-STALL] no frame for N ms ...` / `[RTC-STALL] over ...` | No frame for `RTC_HANG_SECS` while in focus, and what the main thread was doing. A long map load is one; a stall with no `over` after it is a hang |
| `[RTC-SYS] ...` | Applet type (full or limited memory), cores, heap size, firmware, performance configuration; battery and temperatures |
| `[RTC-MEM] <why>: heap in use ... hunk free ...` | Memory at start, at each map load, on marks and stalls, every `RTC_SYS_LOG` s |
| `[RTC-AIM] scan: N characters, N enemies, nearest D deg, N near the crosshair, target E` | `nx_aimAssistLog 1`, every 0.5 s while playing: what the aim assist's scan sees (`nearest -1`: no enemy in front) |
| `[RTC-AIM] friction\|pull entity E err YAW PITCH cone C scale\|turn X strength S` | `nx_aimAssistLog 1`, at most every 0.5 s each: the turning slowed to `scale`, or the view turned by `turn` of the error toward entity E |
| `[RTC-RUMBLE] low L high H N ms (nx_rumble S) -> rc` | `nx_rumbleLog 1`: a vibration pulse sent (`rc` 0: SDL took it), or `...: weaker than the one running` when a stronger one is already on |
| `[RTC-MARK] ...` | A tester's mark (hold ZL + ZR, click the left stick) or a script's `@mark` |
| `[RTC] swap interval now N` | The swap interval SDL really uses, at start and on every change (`r_swapInterval` is only a request) |
| `[RTC-CORES] busy core0 ..% core1 ..% core2 ..%` | How busy each core an application may use was over the last second (core 3 is the system's), from the kernel's idle time |
| `[RTC-THREADS] <name>#n core mask prio cpu by ...` | Each thread: ideal core, allowed cores, priority, its share of one core since the last line, and who created it (`profile_report.py --log` names the `image+0x...` callers) |
| `[RTC-FS] <why> <span> s \| main: read <calls> <KB> <ms> write ... open ... stat ... \| other: ...` | With `RTC_FS_CENSUS`: the SD card requests since the last line (`play` every N s, `before load`, `load` from the client connecting to its first frames settling), for the main thread and for all the others; kinds with no call are left out. In the emulator the counts hold, the times do not |
| `[RTC-LOG] nx_logAsync ...` | The log's writer changed (`nx_logAsync`); on the way back to 0, how often the log's thread wrote and how much |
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
| `@say text` | The text on screen as a yellow `TEST:` line (in play, not over the menus) and a `[RTC-MARK] said:` line; for steps done by hand |
| `@waitmode docked\|handheld [s]` | Waits until the console is in that mode (60 s at most); meanwhile a yellow `TEST:` line every 5 s says what to do (shown in play, not in menus); logs `[RTC-CMD] @waitmode: ...` or that it gave up |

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
| `console-quick` | Your game files | The console session with each state held 2 s instead of 8 (generated with it by `nx/test/console/make_env.py`): checks the session goes through to its end before a tester runs it; `-Env "RTC_AUTO_EXIT_SECS=300"` |
| `console` | Your game files | The console session (below); in the emulator with `-Env "RTC_AUTO_EXIT_SECS=900;RTC_ERROR_DIALOG=0"` |
| `levels` | Your game files | Every campaign map in order, 40 s each, each one past its pregame screen and played a little, to catch state carried across map changes. village1 counts twice in `levels reached`: the map reloads its game module once after its start |
| `menupad` | Your game files | The menus with the controller, a screenshot per step: the d-pad moving the focus with the pointer hidden, A opening Options, the Controls page in Switch buttons, binding a button (A, then X; the script binds X back to kick at its end), B back, the Load list, the quit question on NO, the right stick bringing the pointer back |
| `menuclean` | Your game files | The menus as cleaned for the Switch: the main menu without MULTIPLAYER, the Controls, System and Game Options pages without the mouse's and the PC's video options, the quit question opening on NO |
| `menutabs` | Your game files | The d-pad by place on screen (`nx_uiPadSpatial`): the main menu walked with down, Options, the Controls tabs (down into the list and back up to the open tab, right from tab to tab, A opening Shoot, left on the list staying put). With `developer 1` every move logs `[RTC-UIPAD] focus <from> <dx> <dy> -> <to>` |
| `aimassist` | Your game files | The aim assist: the Aim Assist slider on Controls > Misc (screenshots, left and right move it); village1's friendly characters never a target; in escape2 `aicast spawn ai_soldier` puts a soldier on the crosshair, and turns and strafes past him at `nx_aimAssist` 1, 0.5 and 0 must log friction and pull lines at 1 and 0.5, none at 0 |
| `controlopts` | Your game files | Controls > Misc's rows on both Controls pages (Aim Assist, Look Speed, Invert Look turned on with A, Gyro Aiming, Vibration); a right stick turn at `nx_lookSpeed` 1 and 2 (`viewpos`, about twice the angle); `[RTC-RUMBLE]` lines for luger and MP40 shots, a panzerfaust, a grenade's explosion and its damage (god off), none at `nx_rumble 0` |
| `menuall` | Your game files | A screenshot of every tab of Options (Controls: Look, Move, Shoot, Misc; System: Graphics, Sound; Game Options: Performance, View) and of the pause menu in game, in the order its `env.txt` lists; run it after any menu change and look at every screenshot |
| `blackcheck` | Your game files | forest, fresh: a screenshot every eighth of a turn standing, then after a few steps. Count the black pixels with `python nx/tools/black_report.py <screenshots folder> [<another run's>...]` |
| `damcpu` | Your game files | dam and escape1 at their start, standing still: `nx_dlightNeon` and `nx_splineCache` first in check mode (`[RTC-DLIGHT]`, `[RTC-SPLINE]`: differences counted), then off and on twice, 8 s each, no frame cap, dynamic lights on (a fresh home's first-run preset turns them off). Labels `d*`/`e*` |
| `pgotrain` | Your game files | The PGO training route: escape1, village1, forest, dam, castle and factory, each loaded, walked and fought through with god on and the enemies fighting back (~45 s each). Run it with `-Nro release/return-to-castle-nx-pgogen.nro -Secs 1000` ([BUILDING.md](BUILDING.md#profile-guided-optimisation-pgo)) |
| `blackseq` | Your game files | The first eight campaign maps loaded in a row, screenshots in crypt1 and crypt2, then `blackcheck`'s forest screenshots (`-Secs 540`). The emulator's black surfaces after several map loads ([known issues](known-issues.md#black-surfaces-in-the-emulator-after-several-map-loads)) |

Options for a comparison: `-Nro <path>` runs another build (an older commit built in a `git worktree`),
`-Graphics Vulkan` the emulator's other graphics backend, `-Memory SoftwarePageTable` its safe memory mode.

### Results

Every run that settled something is in [progress-log.md](progress-log.md#emulator-milestones).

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
scene; what changes between states happens under the label `-`. The current one (kit17): kit16's session (it did not run on a console), the
normal build, handheld only (the main thread's CPU a frame is measured whatever the refresh waits, at the same CPU
clock as docked): a warm-up load of escape1 (`W`); state `A` loads dam, then escape1, and stands still in each while
`nx_dlightNeon` and `nx_splineCache` switch together, on and off in the order 1, 0, 0, 1 (labels `dam-A1a`,
`dam-A0a`, `dam-A0b`, `dam-A1b`; 8 s each), with no reload between. No walking: in kit15 dam reloaded itself 10-15 s after the scripted walk, and a
map command given in that window was dropped (`@waitlevel` counted the reload, no pregame screen followed); standing
57 s in dam in the emulator, it did not reload. `RTC_FS_CENSUS=10` counts every card request. Where kit16 quit,
kit17 loads escape1 again for the gyro and the aim assist by hand: `@say`
lines on screen ask for the console on a table, held still, and turned slowly (labels `gyro-rest`, `gyro-still`,
`gyro-slow`, ~15 s each, `nx_gyroLog 1`: how far the gyro turned the view every 0.5 s), then free play with the aim
assist at 1 (`free`, `nx_aimAssistLog 1`), left from HOME. `@waitmode` (kit14-15) runs in play, where its `TEST:` line is drawn (not over the menus).

Earlier sessions (kit15: the PGO build and docked walks, forest and dam; kit14: `nx_texStage` and the first docked state; kit13: `nx_logAsync`; kit10-12: loads with and without each load change; kit9: the 26 campaign maps; kit8: the gyro's axes, the Save page's name, a start from the album)
are in the history of `make_env.py`.

Every line of the log is on: `[perf]` and `[gpu]` every second, the profile, cores and threads every 5 s, battery,
temperatures, clocks and memory every 10 s, every hitch and stall.

Compare states only by their `ab` label within one session; compare frame times only between similar loads
(`batches`, `verts`).

### Console results

Every session, newest first, with what it changed, expected, measured and found:
[progress-log.md](progress-log.md). Where the time goes now: [performance.md](performance.md).
