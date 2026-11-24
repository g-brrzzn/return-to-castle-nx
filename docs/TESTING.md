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
| `RTC_CMD_SCRIPT` | | Console commands at given times: `<ms>:<command>\|<ms>:<command>...`, each `<ms>` after the previous command (e.g. `15000:devmap escape1\|40000:savegame test`) |
| `RTC_ARGS` | | Extra command line, e.g. `+devmap escape1 +set timescale 4` |

The engine's own cvars are the A/B switches: anything a test changes goes in `RTC_ARGS` as `+set`, so one build
can be compared with itself.

## Log lines

| Line | Meaning |
|---|---|
| `[RTC] ...` | Version, image base, the full command line |
| `[RTC-LEVEL] <map>` | A map finished loading |
| `[perf] <t>s fps <f> frame_ms <ms> max_ms <ms> batches <n> verts <n> tris <n> map <map>` | Averages per rendered frame since the last line; batches are the renderer's shader flushes |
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
console.

## Emulator runs

Ryubing 1.3.3, portable, in `_work/emu/ryubing-1.3.3/` (not in git). Copy your existing portable Ryubing folder there,
without its `portable/` data except `Config.json`. Homebrew needs no firmware or keys.

```powershell
powershell -File nx/test/emu_run.ps1 -Test h0
powershell -File nx/test/emu_run.ps1 -Test smoke -GameDir "D:\Games\RTCW\Main" -Secs 240
powershell -File nx/test/emu_run.ps1 -Test level -GameDir "D:\Games\RTCW\Main" -ExtraArgs "+devmap assault"
powershell -File nx/test/emu_run.ps1 -Test h0 -Docked
```

- `-Docked` runs in TV mode (Ryubing is docked unless `--disable-docked-mode` is passed, which the script does by
  default).
- `-ExtraArgs` is appended to the test's `RTC_ARGS`.
- With `-GameDir`, the script also sets `fs_homepath` to `sdmc:/return-to-castle/testhome`, so configs and saves stay
  on the emulated card instead of going through the junction into your game folder.

The script copies the NRO and the test's files to the emulated card, starts Ryubing headless, stops at
`[RTC-EXIT]` or a crash, and prints the game's log. `-GameDir` links your own game folder as `main/` (a junction,
never a copy). Exit code 0 means the run reached its exit with no `[RTC-CRASH]` or `[RTC-ERROR]`.

### Tests

| Test | Needs | Covers |
|---|---|---|
| `h0` | Nothing: `nx/test/h0/` holds a tiny base game written for this project | Start-up, file system, desktop GL context on Mesa, sound, controller, the built-in UI module, 20 s of menu frames, auto exit |
| `smoke` | Your game files | 15 s of main menu, `devmap escape1`, walking by pad script, `savegame`, `loadgame` |
| `level` | Your game files | `+devmap village1` (or `-ExtraArgs "+devmap <map>"`), god mode, walking by pad script |
| `levels` | Your game files | Every campaign map in order, 40 s each, to catch state carried across map changes |

The three game-data tests are written but **not run yet**: the game files are not on the development PC.

### H0 results

| Date | Build | Where | Result |
|---|---|---|---|
| 2026-11-24 | f11077f7 + phase 1 | Ryubing 1.3.3 | Pass. GL 4.3 compatibility profile on Mesa 20.1 nouveau, 1920x1080, menu frames for 20 s, auto exit. Known: the controller is reopened once per npad slot at start; binding the IPv4 socket fails (`0.0.0.0` does not resolve in the emulator; unknown on the console) |
| 2026-11-24 | ab089383 + fixes | Ryubing 1.3.3 | Pass, handheld (1280x720) and docked (1920x1080). Controller opened once; the UI module reloaded 3 times (two `vid_restart`), reset to its first state each time; frame limiter at `com_maxfps` (76) by sleeping. Not testable here: docking while running, HOME/sleep focus changes (UNVERIFIED) |
