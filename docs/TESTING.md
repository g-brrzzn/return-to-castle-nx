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
| `RTC_CMD_SCRIPT` | | Console commands at given times: `<ms>:<command>\|<ms>:<command>...`, each `<ms>` after the previous command (e.g. `15000:devmap escape1\|40000:savegame test`) |
| `RTC_ARGS` | | Extra command line, e.g. `+devmap escape1 +set timescale 4` |

The engine's own cvars are the A/B switches: anything a test changes goes in `RTC_ARGS` as `+set`, so one build
can be compared with itself.

## Log lines

| Line | Meaning |
|---|---|
| `[RTC] ...` | Version, image base, the full command line |
| `[RTC-LEVEL] <map> (load frame N ms)` | A map finished loading; the frame it loaded in took N ms |
| `[perf] <t>s fps <f> frame_ms <ms> max_ms <ms> batches <n> verts <n> tris <n> map <map> ab <label> \| p50 p95 p99 \| sv avg/max cl avg/max snd swap avg/max \| gpu avg/max (n)` | Since the last line: frame rate, frame time percentiles, work per rendered frame (batches are the renderer's shader flushes), and where the time went, in ms: `sv` server and game logic, `cl` the client (cgame, renderer, sound, swap), `snd` sound mixing, `swap` the buffer swap (with vsync, mostly waiting for the screen), `gpu` the GPU's own time from GL timer queries (n results). `ab` is `nx_abLabel` |
| `[RTC-HITCH] <ms>: server .. client .. (sound .. swap ..)` | One frame of at least `RTC_HITCH_MS`, split by piece |
| `[RTC-STALL] no frame for N ms ...` / `[RTC-STALL] over ...` | No frame for `RTC_HANG_SECS` while in focus, and what the main thread was doing. A long map load is one; a stall with no `over` after it is a hang |
| `[RTC-SYS] ...` | Applet type (full or limited memory), cores, heap size, firmware, performance configuration; battery and temperatures |
| `[RTC-MEM] <why>: heap in use ... hunk free ...` | Memory at start, at each map load, on marks and stalls, every `RTC_SYS_LOG` s |
| `[RTC-MARK] ...` | A tester's mark (hold ZL + ZR, click the left stick) or a script's `@mark` |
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
| `smoke` | Your game files | 15 s of main menu, `spdevmap escape1`, the pregame screen with the controller, a screenshot, walking and firing by pad script, `savegame`, `loadgame` |
| `level` | Your game files | `spdevmap village1` (edit the map in its `RTC_CMD_SCRIPT`), pregame with the controller, god mode, play by script, a screenshot |
| `savemenu` | Your game files | The pause menu with the controller: Save, the name field (software keyboard, answered by `RTC_SWKBD_TEXT`), the Save button. Passes when `save/rtcmenu.svg` is written |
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

The session (`nx/test/console/env.txt`), about 15 minutes:

1. **Automatic, ~12 min, handheld:** main menu; on `sfm` and `forest`, standing still (the same scene in every
   state), `A` (as shipped), `B` (`nx_gpuBoost 1`) and `A2` (A again: the null control, whose difference from `A` is
   the session's noise); on `forest` also `V`, `VB`, `V2` with vsync off (`r_swapInterval 0` and a `vid_restart`),
   which show each frame's real time instead of the 16.7/33.3 ms steps of vsync; some play on each map; `boss2` and
   `xlabs`; then `escape1`. `[RTC-LOAD]` gives each load's time and how much was read from the card. A `[perf]` line every second, battery, temperatures and memory
   every 10 s, every hitch and stall, memory at each map.
2. **Manual, ~5 min, each step after a mark:** saving through the menu with the software keyboard; still, yaw and
   pitch movements with `nx_gyroLog 1` (to work out the gyro's axes); HOME and back; sleep and wake; dock and undock;
   free play.
3. **Optional:** starting from the album (applet mode), to see whether the game fits in its memory.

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
