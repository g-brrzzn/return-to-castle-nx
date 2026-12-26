# Progress log

[docs](README.md) › Progress log

The engineering record: every console session and the emulator milestones, newest first. Player-facing changes are in
[CHANGELOG.md](../CHANGELOG.md); what is still open is in [known-issues.md](known-issues.md).

Each console session ("kit") is one build staged with `nx/test/stage_console.ps1 -Label kitN` and one trip of the
tester's. Each entry says what changed, what was expected, what was measured, what it found and what stayed open.
When a later session overturned a conclusion, the entry keeps what was written and says so under **Later found**: a
record that quietly changes is no record.

How sessions are built and read: [TESTING.md](TESTING.md#console-sessions). The method (every number with the place
it was measured, null controls, nothing on the emulator's word about speed) is
[recomp-playbook](https://github.com/g-brrzzn/recomp-playbook) guide 01.

All sessions: handheld, firmware 23.0.1, started by title override (an application: full memory).

| Session | Build | Forest 720p | Escape1 720p | Forest load | Save | What it settled |
|---|---|---|---|---|---|---|
| [kit17](#kit17) | 3253d4f5 | — | 60 fps | — | — | dam's CPU cuts: 1 ms less a frame; gyro still at rest; gyro and aim assist work in play |
| [kit15](#kit15) | da86075b | 60 fps | 60 fps | 6.6 s | — | PGO build: 2-5 % less CPU a frame, loads 0.2-0.5 s shorter; dam docked 30-35 fps standing |
| [kit14](#kit14) | 7a5c8b16 | 60 fps | 60 fps | 6.8-7.0 s | — | Texture staging buffers kept: loads 2.0-2.7 s shorter; escape1 docked 60 fps at 1080p |
| [kit13](#kit13) | 8dc935c2 | 60 fps | 60 fps | 9.1-9.2 s | — | The log's flush off the main thread changes nothing; card requests counted |
| [kit12](#kit12) | c8b07afb | 60 fps | 60 fps | 9.0-9.3 s | — | Small files read small: loads 0.9-1.4 s shorter |
| [kit11](#kit11) | d1be1139 | 60 fps | 60 fps | 10.0-10.5 s | 0.17 s | The read ahead does nothing; small files read 64 KB each |
| [kit10](#kit10) | 5a5a4b9f | 60 fps | 60 fps | 10.5 s | — | Loads 2-2.6 s shorter; no black surfaces on a console |
| [kit9](#kit9) | b5124402 | 60 fps | 60 fps | 13.8 s | — | The whole campaign at 60 fps; loads unchanged |
| [kit8](#kit8) | 35a4aa92 | 60 fps | 60 fps | 12.8 s | — | Core 3 is the system's; seven loads in a row |
| [kit7](#kit7) | 0535e685 | 60 fps | 60 fps | 14.0 s | 0.15-0.6 s | Loads and saves fixed |
| [kit6](#kit6) | d9f7fa39 | 60 fps | 60 fps | 33.0 s | 3.6-4.6 s | 60 fps as shipped |
| [kit5](#kit5) | c0f957bf | 30 fps | 30 fps | 24.5 s | — | The GPU ran at 76.8 MHz |
| [kit4](#kit4) | 21f4c4ca | 30 fps | 30 fps | 25.0 s | — | Not a frame queued too early |
| [kit3](#kit3) | 44e3c257 | 30 fps | 30 fps | 21-25 s | — | A spinning `glFinish` |
| [kit2](#kit2) | 0780f7d7 | 30 fps | 20-30 fps | 21-28 s | — | 16:9, saving by name |
| [kit1](#kit1) | deaf1e91 | 30 fps | 30 fps | 26-33 s | — | First run on a console |

---

## kit17

**2026-12-20 · build 3253d4f5 · ~5 min, the gyro steps by hand, ~90 s of free play**

- **Changed:** dam's two CPU cuts (`nx_dlightNeon`, `nx_splineCache`, both on by default); the gyro rework with
  the console's zero-drift correction in its standard mode, a dead zone and a ramp (`nx_gyroDeadzone` 0.75,
  `nx_gyroTighten` 3 degrees per second), the controller-change fix; the aim assist stronger above 0.5. kit16 (the
  cuts only) did not run on a console; its session is the first part of this one.
- **Expected:** the emulator's 0.4-2.6 ms less a frame in dam with the cuts on; a still view with the console at
  rest and held still, and a slow turn still turning.
- **Measured:**
  - dam at its start, handheld, still, 8 s each in the order on, off, off, on: the main thread's CPU 14.64,
    14.71, 15.57, 13.63 ms (on 14.14, off 15.14 on average); the client's part 13.02, 13.21, 13.86, 12.12 ms. All
    60 fps.
  - dam's profile (2 ms samples): with the cuts off, `ProjectDlightTexture_scalar` 4.5-5.5 % and the splines
    (`totalDistance`, `getPosition`) 2.8-3.0 %; on, `NX_DlightNeon` 1.7-2.0 %, the engine's loop 0-0.5 % (the
    calls it declines) and the splines out of the list.
  - escape1, the same order: 7.98, 7.19, 8.02, 7.79 ms: no difference beyond the noise (few dynamic lights).
  - Loads, handheld: escape1 8.53, 8.18, 7.66 s, dam 8.11 s (kit15 7.62 and 7.85 s; this build is not PGO).
  - The gyro (`nx_gyroLog 1`, handheld, the saved config's loose mode replaced by standard when the gyro part
    began): on the table 15 s, held still 15 s and "turn slowly" 15 s, every 0.5 s line read exactly 0 on all three
    axes, and the view did not move. In free play, 130 of 173 lines had every axis under 0.003 turns a second (about
    1 degree a second): 115 of them moved the view not at all, 12.5 degrees in all over those 65 s, nearly all next
    to a real motion; the 43 lines of motion moved it 349 degrees.
  - Aim assist: free play stayed in escape1's cell, with no enemy in sight (`[RTC-AIM] scan`: 2 characters, 0
    enemies, 294 times); friction and pull never ran. No controller changed (no Pro Controller connected).
- **Found:** the cuts work on a console: 1.0 ms of dam's 15 ms frame, the profile's 7-8 % down to 2 %. Docked, dam
  measured 16.1 ms in kit15: about 15.1 ms with the cuts, under the 16.7 ms frame by less than 2 ms, not measured
  docked. The standard zero-drift mode holds the view still, but the console also reports a slow turn as zero:
  either the turn was below what it lets through, or there was none (the log cannot tell).
- **Open:** whether slow turns reach the game in standard mode (a session comparing loose and standard with the
  same three steps); the aim assist with enemies in sight; the controller change; dam docked with the cuts.
- **Later found:** the console was left lying during all three gyro steps, so the "held still" and "turn slowly"
  zeros are a console at rest too and say nothing about the hand or slow turns. In play on a console the gyro and the
  aim assist work (by feel, no numbers); no session comparing the zero-drift modes is needed. Still open: the
  controller change, dam docked with the cuts.

## kit15

**2026-12-19 · build da86075b (PGO) · ~7 min of the planned 9, two manual steps**

- **Changed:** the build only: profile-guided optimisation (`make -C nx PGO=use`, trained on `pgotrain` in the
  emulator). The session's settings are kit14's A and Z (`nx_texStage` 1).
- **Expected:** the emulator's −9 to −11 % of the main thread's CPU a frame, if the console followed; the first
  docked walks and the first docked forest and dam. States W (warm-up), D (docked, 1920x1080), then handheld A and
  B, each loading escape1, forest and dam, 6 s still and a scripted walk.
- **Measured:**
  - The main thread's CPU a frame, handheld, against kit14's four handheld states (normal build, same spots):
    escape1 still 7.95 ms against 8.04-8.13, forest still 7.21 against 7.52-7.65, forest walking 6.17 against
    6.47-6.59; escape1 walking 8.88 against 8.13-9.37 (as noisy as before). The client's part: forest 6.05 against
    6.32-6.41 ms, escape1 6.67 against 6.74-6.80. All 60 fps, p99 19.6-20.5 ms.
  - Loads, handheld (A): escape1 7.62 s, forest 6.65 s, dam 7.85 s; kit14's A and Z (same settings) escape1
    7.78-8.13 s, forest 6.85-7.03 s. The card's reads the same (2.8-3.3 s).
  - Docked (D, 1920x1080), still / walking: escape1 60 / 60 fps (CPU 8.4 / 8.3 ms, GPU 7.8 / 8.4 ms), forest
    60 / 60 fps (CPU 7.7 / 6.5 ms, GPU 9.5 / 9.2 ms), dam 34.4 / 59.9 fps. Loads docked: escape1 7.46 s, forest
    6.75 s, dam 8.13 s.
  - dam at its start, still: docked 34.4 fps, frames of 33 ms (p50 33.2 ms), the main thread's CPU 16.1 ms, the
    GPU 9.0 ms; the main thread waited 41 % of the time for a free framebuffer (`st_manager_validate_framebuffers`).
    Handheld at the same spot (A): 58.5 fps, p50 16.7 ms, p95 17.9 ms, CPU 14.9 ms, GPU 6.4 ms; kit9's dam 57.6 fps,
    CPU 14.7 ms. Docked, cgame and the front end cost 0.2-0.3 ms more a frame than handheld in all three maps.
  - dam's CPU at that spot (handheld, 2 ms samples): dynamic lights projected on the CPU
    (`ProjectDlightTexture_scalar`) 4.3 %; the client's camera splines (`idSplineList::totalDistance` under
    `getCameraInfo`, cgame's call) 1.7 %, with `getPosition`, `sin` and `cos` about 3.5 %.
  - Mesa configures three framebuffers (`switch_create_window_surface` loops over three slots).
- **Found:** the PGO build helps on a console, by a third to a half of the emulator's figure: the
  emulator overstates the gain. Nothing broke in seven states (loads, still, walking, both modes, two mode changes).
  Docked dam misses the 16.7 ms frame by its CPU alone and falls to 30 fps; handheld it passes by under 2 ms.
- **Open:** state B is missing. Both dam walks ended in a reload of dam about 10-15 s later (`qagame` reset, a
  141-144 ms load frame). In B the reload came after `spdevmap escape1`, which was lost: `@waitlevel` counted dam's
  reload but no pregame screen followed, and the session waited until the app was closed. The session's noise is
  taken from kit14's four handheld states instead.

## kit14

**2026-12-19 · build 7a5c8b16 · ~11 min, one manual step**

- **Changed:** `nx_texStage` (Mesa's staging buffer objects for texture uploads kept in a cache instead of made and
  freed per texture level), `nx_crc.c` (the pk3 CRCs on the CPU's CRC32 instructions) and `@waitmode`, for the first
  docked state.
- **Expected:** up to ~1.1 s less per load from the buffers (kit13 profile: `nvIoctl` and `_free_r`), ~0.15 s from
  the CRC; the first docked frames. States K (docked, `nx_texStage` 1), then handheld A (1), S (0), Z (1), T (0),
  each loading escape1 and forest, 6 s still and a scripted walk.
- **Measured:**
  - Loads, escape1 / forest, handheld: A 8.13 / 7.03 s, Z 7.78 / 6.85 with `nx_texStage` 1; S 10.76 / 9.11,
    T 10.47 / 8.81 with 0. −2.7 s and −2.0 s; kit13's were 10.75-10.79 / 9.15-9.18. The card's reads were the same
    in all four (escape1 3.3-3.6 s, forest 2.9-3.1 s).
  - Profile of the two loads under each label (2 ms samples): the waits in Mesa's GPU requests 2,262 (S) → 702 (A)
    samples, `_free_r` 731 → 102, `_malloc_r` 180 → 56. 85-93 % of each map's uploads reused a buffer; the cache's
    peak 18-22 MB, freed when each load settles.
  - CRC: 28 samples left of kit13's 161 (`__wrap_crc32`); self-check matched zlib's.
  - The longest frame right after each load (the client's first frames in game): forest 0.69 s with 1 against
    0.85-0.87 s with 0; escape1 0.76 s (Z) against 0.98 s (S, T).
  - Docked, escape1 at its start, standing (42 s): 60 fps at 1920x1080, p99 20 ms, the GPU 8.7 ms at 768 MHz, the
    main thread's CPU 8.6 ms. Handheld at the same spot: the GPU 4.8 ms at 307 MHz, the CPU 7.1 ms.
  - Frames in handheld still and walking, both maps: 16.67 ms in every state, p99 19.1-20.7 ms still; walking
    as kit13 except escape1-Sp (below).
  - escape1-Sp (`nx_texStage` 0) logged three frames of 2.3, 1.7 and 0.6 s while walking, with 2.6 ms of server
    and 6.6 ms of client in each and every core idle in that second: the process was not running. Not in T, the
    other state with 0, nor in any other walk.
- **Found:** the staging buffers were twice the expected gain (the profile's ~1.5 s a load, plus the frame after
  the load). On by default. The CRC change is too small to see in a load's time.
- **Open:** the console was not in the dock when the app started, and `@waitmode docked`'s line is not drawn over
  the main menu, so it gave up. escape1 was then loaded from the menu, and the console was docked by hand: K's
  `spdevmap escape1` reloaded the same map, which `@waitlevel` did not count (it waited 240 s; fixed since,
  `[RTC-LEVEL]` follows `sv_serverid`), and the console left the dock before K's still and walking states, which ran
  in handheld. Docked walking, forest and dam are unmeasured.

## kit13

**2026-12-10 · build 8dc935c2 · ~6 min, all automatic**

- **Changed:** `nx_logAsync` (the log written to the card by a thread of its own instead of the main thread's flush
  every second) and `RTC_FS_CENSUS` (every card request counted, `[RTC-FS]`), both from recomp-playbook guides 06-07.
- **Expected:** the main thread no longer waits on a log write each second; whether that shows in frames or loads.
  States W (warm-up), A (`nx_logAsync 0`), B (1), C (0), D (1), each loading escape1 and forest, 6 s still and a
  scripted walk.
- **Measured:**
  - Loads, escape1 / forest: A 10.79 / 9.18 s, C 10.75 / 9.15, B 10.87 / 9.15, D 11.24 / 9.15. No gain.
  - Frames: still, 16.67 ms in every state, p99 19.6-20.4 ms either way; walking, 17.5-17.9 ms and p99 19.1-20.6 ms
    either way; main thread CPU 8.2 (escape1) and 7.6 (forest) ms in every state.
  - The log's writes on the main thread: in the windows before a load (no saves), 10-12 writes, 79-102 ms with 0
    against 7 writes, 57-71 ms with 1; ~8-10 ms of card time per log write. With 1, the log's thread wrote 151 times
    (156 KB) in the session.
  - The card per forest load (one `[RTC-FS] load` line per state, 8.5-8.7 s): 3,665 reads, 135 MB, 2.5-2.6 s;
    766 opens 118-140 ms; 120 entry-type queries 92-110 ms; 40 folder opens 10-14 ms. Reads are under a third of the
    load; the metadata requests about 0.25 s.
  - Each walk logged one 360-470 ms frame in every state: the `screenshotJPEG` just before it (the test's own
    screenshot), not the game.
- **Found:** with ~8 ms of CPU in a 16.7 ms frame, a log write a second fits in the frame's slack: moving it to a
  thread buys nothing a player sees. `nx_logAsync` stays off. The census stays as a test switch.
- **Open:** escape1's loads got no `[RTC-FS] load` line of their own (their requests fall into the next periodic
  line); the rest of each load (~6 s) is CPU and Mesa (kit12: buffer objects ~1.8 s).

## kit12

**2026-11-27 · build c8b07afb · ~4 min automatic, then ~2.5 min manual**

- **Changed:** a small file in a pk3 is one read of its own size (`nx_pakSmallRead`), not 64 KB.
- **Expected:** shorter loads (kit11: ~3.4 s a load waiting on the header reads); states W (warm-up), A (all on), S
  (`nx_pakSmallRead 0`), Z (A again), each loading escape1 and forest.
- **Measured:**
  - Loads, escape1 / forest: W 11.81 / 8.94 s (cold card), A 10.47 / 9.27, Z 10.49 / 9.02, S 11.92 / 10.02 s.
    **A and Z against S: escape1 −1.44 s (−12 %), forest −0.88 s (−9 %)**; the A-Z spread 0.02 / 0.25 s.
  - File reads, escape1 / forest: 3.37 / 3.21 s on, 4.22 / 3.71 s off. One escape1 load: 1,689 header reads in
    13.5 MB instead of 106 MB.
  - Against kit11: the cold escape1 12.98 → 11.81 s, forest 10.2 → 9.0-9.3 s.
  - The load profile (`--label LA` against `LS`, both maps): 11,585 samples against 12,910 (−2.65 s over two loads);
    the wait in `fsFileRead < unz64local_getByte` 2,255 against 3,499 samples. Mesa's buffer objects (`nvIoctl`
    from `nouveau_bo_new` and `nouveau_bo_ref`) stay at ~1,800 samples, ~1.8 s a load: now the next cost after the
    reads.
  - `[RTC-TIME] local 14:16, UTC 17:16`: right again.
- **Found:** the header reads are still the biggest wait (~2.2 s a load): each file still costs one request to the
  file service (and its own handle on the pk3, `unzReOpen`).
- **Open:** again no dock event in the log, and the gyro moved mostly about the x axis (no turn like a wheel shows
  in the accelerometer): the manual steps left no clear trace; no screenshots sent.

## kit11

**2026-11-26 · build d1be1139 · ~5 min automatic, then ~2 min manual**

- **Changed:** the pk3s read ahead on core 2 while a file streams (`nx_pakPrefetch`); the loading screen redrawn at
  most every 100 ms (`nx_loadDrawMs`); save names in local time; menus cleaned further.
- **Expected:** the two load changes measured one at a time in one session: states A (all on), P (no read ahead), R
  (loading screen every redraw), Z (A again, the null control), each loading escape1 and forest, after a warm-up
  pair W.
- **Measured:**
  - Loads (command to pregame screen), escape1 / forest: W 12.98 / 10.18 s (cold card), A 11.67 / 10.28, Z 11.77 /
    10.05, P 11.85 / 10.23, R 11.95 / 10.50 s. kit10: escape1 13.50 s (cold), forest 10.55 s.
  - The read ahead: −0.1 s, inside the A-Z spread (0.1-0.23 s): nothing. It ran as built (63 of 76 blocks used, none
    waited for), but streamed reads were never the cost.
  - The loading screen every 100 ms: −0.2 to −0.35 s.
  - Where a load's wait is (`--label LA`, both maps, 2 ms samples): 54 % of the main thread in
    `svcSendSyncRequest`; of it 51 % `fsFileRead < nxz_read < unz64local_getByte` (the read at each file's header,
    ~3.4 s a load), 6 % reads of streamed data, ~32 % `nvIoctl` from Mesa creating and freeing buffer objects for
    texture uploads (`nouveau_bo_new`, `nouveau_bo_ref`: ~2 s a load). `_free_r` 7 %.
  - `[RTC-TIME] local 18:47, UTC 21:47`: local time right (UTC−3).
  - The Save page, quick save (a 168 ms frame) and quick load from the pause menu ran by script.
  - 60 fps in every state (forest p99 17.9 ms, GPU 6.5 ms).
- **Found:** each file opened in a pk3 began with a 64 KB read at its header, whatever its size: the emulator counts
  4,119 of them in one escape1 load, 258 MB asked of the card for 106 MB of files. Fixed after kit11: the header
  read is cut to the header and data's size (`nx_pakSmallRead`; the emulator: 32 MB instead of 258).
- **Open:** no dock event in the log (the docked step left no trace); the gyro moved mostly about one axis, so the
  yaw axis is unconfirmed; the screenshots were not sent.

## kit10

**2026-11-25 · build 5a5a4b9f · ~3 min automatic (kit8's seven loads), then ~3 min in forest**

- **Changed:** `Sys_FOpen` remembers folders that do not exist; inflate reads up to 128 KB at a time; the menus with
  the controller, the Controls page in the Switch's buttons, PC options out of the menus.
- **Expected:** loads ~3 s shorter (kit9's profile).
- **Measured:**
  - Loads, against kit8: escape1 16.1 → 13.5 s, escape2 14.1 → 11.8 s, tram 13.6 → 11.5 s, village1 15.1 → 12.0 s,
    crypt1 13.4 → 11.8 s, crypt2 12.1 → 10.0 s, forest 12.8 → 10.5 s (−2.0 to −2.6 s, −13 to −21 %). File reads
    6.2-7.8 → 3.7-4.8 s.
  - `Sys_FOpen` 14.2 % → 1.0 % of the load samples (`--label LD`).
  - 60 fps in every state and in the free play after (p99 17.6 ms).
  - The screenshots of kit8, kit9 and kit10 (54): kit8's crypt1, crypt2 and forest views, the ones the emulator
    drew with 10-85 % black, are 0.4-3.6 % black on the console; kit9's darkest (rocket 78 %, baseout 75 %, factory
    29 %, dam 26 %) are dark rooms and night, with nothing missing. The tester saw no black surfaces either.
- **Found:** what is left of a load: reading the pk3s (~4.3 s at ~19 MB/s, `fsFileRead`), frames waiting for the
  GPU while the loading and pregame screens show, and `_free_r` (4.5 % of the samples, CPU).
- **Open:** the tester's steps left no trace in the log (no save, no dock, no applet message); the menus on a
  console are unconfirmed.

## kit9

**2026-11-25 · build b5124402 · ~10 min automatic (the 26 maps), then ~4 min manual**

- **Changed:** the pk3s read through a 64 KB buffer of the port's own (`ioapi.c`); the CPU boost held until the first
  frames in game settle.
- **Expected:** shorter loads (the emulator went from 18-30 s to 6-8 s); 60 fps on every map, measured for the first
  time past the first seven.
- **Measured:**
  - 60 fps standing at the start of all 26 maps; the lowest is dam, 57.6 fps on average with the CPU at 14.7 ms a
    frame (p99 32 ms); every other map averages 59.8-60.
  - Loads 12.7-16.7 s, as before: escape1 16.7 s (kit8 16.1 s), forest 13.8 s (12.8 s); file reads 6.2-7.8 s. The
    emulator's gain did not carry over.
  - The boost now ends 0.35-1.85 s after the first frame in game.
  - Manual: the game came back from HOME and from sleep (8 s and 1.2 s frames, then minutes of play). Docked play
    was not done.
- **Found** (`profile_report.py --label LD`): ~3 s of each load is `Sys_FOpen` looking for loose files (a stat and a
  failed open per file and search folder: slow metadata requests on the card), and ~4.3 s is reading the pk3s at
  ~19 MB/s in 16 KB requests. The focus check once a frame never saw HOME or sleep: the game's threads stop.
- **Open:** docked play; the screenshots (black surfaces) did not come back.

## kit8

**2026-11-25 · build 35a4aa92 (after v0.1.0) · ~4 min automatic, then ~75 s in forest**

- **Changed:** nothing for players but the HOME icon; a start-up probe for core 3.
- **Expected:** core 3 refused (the process core mask is 0x7); the same loads and 60 fps as kit7 after seven maps in
  a row; whether the emulator's black surfaces show on a console (screenshots in crypt1, crypt2 and forest).
- **Measured:**
  - Core 3: `threadCreate` on it fails with 0xe201 (invalid core), as in the emulator. Cores 0-2 only.
  - Loads, in a row: escape1 16.1 s, escape2 14.1 s, tram 13.6 s, village1 15.1 s, crypt1 13.4 s, crypt2 12.1 s,
    forest 12.8 s. No slow-down along the row.
  - 60 fps in every state after each load, and in the free play at the end (p50 16.67 ms, p99 16.95 ms).
- **Open:** the screenshots did not come back with the logs, so the black surfaces are still unchecked on a console.
  The tester's steps were barely done (two moves of the gyro, no quick save, HOME, sleep, dock or album start).
  First frames after a load: 0.8-1.9 s (`client` in the `[RTC-HITCH]` lines right after each load).

## kit7

**2026-11-24 · build 0535e685 · ~3 min automatic, then ~9 min of free play in forest**

- **Changed:** the CPU boost from the client connecting to its first frame in game and around every video restart;
  `unzReOpen` instead of an `unzOpen` per file the game modules open; a 64 KB write buffer for written files.
- **Expected:** loads back under kit5's 24.5 s; saves well under a second; 60 fps unchanged.
- **Measured:**
  - Loads: forest 33.0 → 14.0 s (−58 %; −43 % against kit5), escape1 32.6 → 15.2 s (−53 %), a save of forest
    loaded from escape1 11.1 s. Startup's first frame (with its video restart) 15.4 → 1.9 s.
  - Saves: the one at a map's start 3.6-4.6 → 0.36-0.60 s, a save by command 0.15-0.17 s.
  - 60 fps in every state, in the scripted play and in 532 s of free play (p99 22.7 ms).
- **Found:** `r_mode` was 3 at every start. Closing from HOME ends the process without a quit, so iortcw's PID file
  stays; the next start took it for a crash and set the "safe" video mode (640x480, `com_abnormalExit`), which the
  port undid with a second video restart. Fixed in 0ac27596 (a stale PID file is only reported); checked in the
  emulator with a killed run followed by a normal one.
- **Open:** the tester's steps (quick save and quick load from the menu, HOME, docked play, sleep and wake) were not
  done. First frames after a load still take 1.2-1.5 s.

## kit6

**2026-11-24 · build d9f7fa39 · ~5 min, then a minute of free play in escape1**

- **Changed:** the CPU boost only inside `SV_SpawnServer` and `CL_InitCGame` (it had been on all game); the GPU
  clock's scale calibrated from the frame periods.
- **Expected:** 60 fps at 720p as shipped.
- **Measured:**
  - **60 fps in every state** on both maps, standing still, in scripted play and in the tester's play (p50 16.7 ms,
    p99 20-24 ms, worst frame of the free play 32 ms). Clocks in play: CPU 1020, GPU 307.2, memory 1331.2 MHz.
  - GPU 5-7 ms a frame (real time), the main thread 7.5-9.5 ms of CPU.
  - Control `B2` (the boost left on, as before): 30 fps again, GPU 27 ms. GPU at 384 or 460.8 MHz and the CPU at
    1785 changed nothing visible at 60 fps. Configuration `0x00020002` (CPU 1224) is refused (`0x494`).
- **Found:**
  - Loads got slower: forest 24.5 → 33.0 s, escape1 29.3 → 32.6 s, startup 8.8 → 15.4 s. 77 s of load samples ran
    outside the boost, most of it the UI restarting and parsing its menus; 38 s of it in `unzOpenInternal` (every
    file a game module opens reopened its pk3 and searched the zip's directory, ~70 small reads on the card). The
    CPU clock is the whole CPU's, so the system's file service ran at 1020 MHz too.
  - Saves took 3.6-4.6 s: `G_SaveGame` writes in small pieces and newlib flushed to the card every 1 KB.
- **Open:** fixed in kit7.

## kit5

**2026-11-24 · build c0f957bf · ~7 min**

- **Changed:** `[RTC-CLOCK]` lines (the clocks the system really runs, from `clkrst`); `nx_perfConfig` and
  `nx_gpuClockMHz` for tests; the GPU timeline (`[gpu]`).
- **Expected:** whether the GPU is held back by its clock or by memory; what the GPU's frame is made of.
- **Measured:**
  - **The GPU was at 76.8 MHz the whole game.** The port asked for the CPU boost at start
    (`appletSetCpuBoostMode(FastLoad)`) and never turned it off. It is a configuration of its own (`0x9222000A`:
    CPU 1785, GPU 76.8, memory 1331.2 MHz) that wins over the others: every `nx_perfConfig` was accepted and read
    back while the clocks did not move.
  - With the GPU set straight to 460.8 MHz (`C460`): forest and escape1 at 1280x720 at **60 fps**, GPU 5.8 and
    4.9 ms a frame (27.6 and 22.3 ms at 76.8 MHz).
  - The GPU's own clock runs at 0.614 of real time: frames 33.3 ms apart were 20.48 apart on it (span plus gap), and
    16.7 ms frames 10.24.
  - The GPU's frame: opaque surfaces 73-78 % in forest, 60-67 % in escape1; sky 7-11 %; sun, shadows and flares
    6-13 %; blended 5-14 %; 2D almost nothing.
  - Resolution at 90 %, 80 %, 75 %: GPU −15 %, −29 %, −36 % (pixels −19 %, −36 %, −44 %). The timeline costs
    nothing (`T0`).
- **Found:** the cause of every 30 fps so far. Fixed in d9f7fa39.

## kit4

**2026-11-24 · build 21f4c4ca · ~17 min (too long: the later kits are 3-7)**

- **Changed:** `nx_swapWait` (wait for the GPU before the swap: 0 no, 1 `glFinish`, 2 a fence polled with sleeps);
  states turning each renderer feature off alone.
- **Expected:** whether a frame sent before the GPU is done misses a refresh.
- **Measured:**
  - `nx_swapWait` changed nothing: forest 33.3 ms in all three; escape1 at 960x540 60 fps without it, a little
    worse with it. `glFinish` spins: 27 ms of CPU a frame; the fence sleeps.
  - The wait measured the GPU: after the CPU had sent the frame, the GPU took 27.6 ms more in forest (timer 17.3),
    22.6 in escape1 (timer 13.3-14.4).
  - Feature costs (GPU, forest / escape1): `r_fastsky 1` −11 % / −20 %, no fog −18 % / −13 %, `r_lodbias 2`
    −26 % / 0, no flares 0 / −8 %; dynamic lights, bilinear filtering, the sun, `r_picmip 1` and detail textures
    about 0.
  - The main thread: 4-7 ms of CPU a frame.
- **Written then:** "the timer leaves something out".
- **Later found (kit5):** nothing was left out: the timer runs at 0.614 of real time, and the GPU was at 76.8 MHz.
  The feature costs are relative and still hold.

## kit3

**2026-11-24 · build 44e3c257**

- **Changed:** flares through occlusion queries read from a buffer two frames later (`nx_flareAsync`); the
  profiler; core and thread lines.
- **Measured:**
  - escape1: the back end spent 26 ms of CPU a frame in `glFinish` before the swap, spinning in
    `nouveau_fence_wait`: the new flare path had stopped reading depth but still cleared `glState.finishCalled`, so
    the swap called `glFinish`. Fixed in fe103a07. With the engine's own flare read the CPU slept instead.
  - forest: 30 fps in every state, 960x540 too (CPU 5 ms); 87 % of the back end asleep in
    `nwindowDequeueBuffer`. Vsync off changed nothing. escape1 at 960x540: 60 fps.
  - Cores: the main thread does everything; core 2 idle; Mesa starts no thread; SDL's audio thread.
  - Loads 21-25 s, 6-7 s of it reading the card.
- **Written then:** "960x540 halves the GPU time".
- **Later found (kit5):** measured with the GPU at 76.8 MHz. With the right clock no lower resolution is needed.

## kit2

**2026-11-24 · build 0780f7d7 · the tester played escape1, saved and loaded through the menus**

- **Measured:**
  - Standing still, `nx_gpuBoost 1` changed nothing (sfm and forest 33.3 ms).
  - `r_swapInterval 0` and a video restart: forest still 33.3 ms.
  - escape1 in free play: 20-30 fps, frames of 33 and 50 ms: the "stuttering aim" the tester felt.
  - Loads 21-28 s, 6-8 s of it reading 73-92 MB from the card.
- **Found:** HUD and menus stretched from 4:3 (fixed: `cg_fixedAspect 2`); saving needed typing a name (fixed: the
  name is filled in; quick save and quick load on X and Y). Both in 00d528b6.
- **Written then:** "the boost did nothing: the frame is bound elsewhere".
- **Later found (kit5):** the CPU boost was on, and it overrides every configuration: `nx_gpuBoost` never reached
  the GPU.

## kit1

**2026-11-24 · build deaf1e91 · the first run on a console**

- **Measured:**
  - Heavy scenes at 30 fps (p50 33.3 ms), light ones (boss2, xlabs) at 60.
  - Loads 26-33 s per map (9-11 s in Ryubing).
  - Heap in use 480-580 MB in play.
- **Found (fixed in 0780f7d7):** SDL's text input opened the system keyboard at every input restart and left it up;
  SDL mapped buttons by position, so A went back and B confirmed; look and menu cursor far too fast.
- **Open then:** the `nx_gpuBoost` A/B was inconclusive (the script walked, so the scenes differed): kit2 stood
  still.

---

## Emulator milestones

Ryubing 1.3.3. The emulator proves "it runs, nothing broke, the same game"; never speed
([TESTING.md](TESTING.md)).

| Date | Build | Result |
|---|---|---|
| 2026-12-19 | efcbc6fb | dam's CPU cuts (`nx_dlight.c`, `nx_spline.c`, `damcpu`): with `nx_dlightNeon 2` and dynamic lights on (a fresh home's first-run preset turns them off), 48 million dynamic-light vertices in dam and escape1, no difference from the engine's loop; a first version differed in the last bit of a third of the texture coordinates, because GCC fused its multiplies and adds where the engine's are not (fixed: `fp-contract=off` on that function). `nx_splineCache 2`: ~6,300 calls, no difference. `smoke`, `console-quick` (kit16) and `levels` (27 maps, clean exit) pass. The game hung at exit, in SDL's audio close, in 4 of 10 `damcpu` runs of these builds and in none of 6 of the builds before (kit15's, and the commit before without PGO); the last 3 runs and the three checks above exited cleanly |
| 2026-12-19 | 5704c48d | PGO (`make -C nx PGO=gen` / `PGO=use`, `nx_pgo.c`, `pgotrain`): the counting build streams 447 objects' counts (0.6 MB a snapshot, 20-360 ms); the use build takes 442 profiles with no `coverage mismatch`. `bench`, normal against PGO twice: the main thread's CPU forest 3.3, 3.2 → 3.0, 2.9 ms, escape1 2.8, 2.8 → 2.4, 2.6 ms. `smoke`, `levels` and the kit15 session (`console-quick`) pass with the PGO build. Two steps of the merge write nothing without a message: a `.gcda` whose folder is missing, and a stream name the rename does not match (it lands in the counting build's folder) |
| 2026-12-19 | 34eb61bb | `nx_texStage` and `nx_crc.c`: `smoke`, `levels` (26 maps, clean exit), `blackcheck` and the kit14 session (`console-quick`, docked) pass. 85-93 % of each map's texture uploads reuse a staging buffer (escape1: 4,383 of 4,727; the cache's peak 15-22 MB); the CRC self-check matches zlib's. `blackcheck` (fresh forest): 1.7-3.5 % black with `nx_texStage` 1 and 0 alike. `blackseq` ×4 (1, 0, 1, 0): the emulator's black surfaces after several loads in runs of both values (up to 86 % with 0), as before the change. Loads with 1 against 0 (CPU only, relative): escape1 3.5-3.7 / 3.9-4.0 s, forest 3.1 / 3.4-3.7 s. A first version tracked the buffers by any drop of a reference inside the unmap and lost most of them to the pushbuf's own references (10 % reused) |
| 2026-12-10 | 9b6d4cb5 | `RTC_FS_CENSUS` and `nx_logAsync`: `bench` ×12 and `smoke` pass. Main thread's CPU per frame, forest / escape1: switches off 3.2-3.5 / 2.7-3.0 ms (4 runs), census only 3.4 / 2.9-3.0 (2), log thread only 3.4-3.5 / 2.8-3.0 (2), both 3.5-3.7 / 3.0-3.2 (3), profiler off 3.3 / 3.0 (1): each alone inside the control's own spread. The log's writes move to another thread (5 a 5 s). A map load in the census: ~4,000-4,700 reads (150-190 MB), ~800-1,100 opens, ~290-320 entry-type queries, ~80 folder opens, all on the main thread; standing still, 3-4 reads of 128 KB each 5 s. Card times in the emulator mean nothing |
| 2026-11-24 | 0535e685 | `savemenu`, `smoke` and the kit7 session pass with the zip reopen and the write buffer. Loads (relative only): forest 11.5 → 8.7 s, startup 3.1 → 1.3 s; zip reopens 5,800 profile samples → none |
| 2026-11-24 | c0f957bf | The GPU timeline's read one frame back waited for the GPU (back end 2 → 5 ms of CPU); read before the slot is reused, it costs nothing |
| 2026-11-24 | 00d528b6 | Flares: the engine's depth read made the CPU wait for the GPU every frame (22-30 % of the back end). Occlusion queries into a buffer: 7.5 %, screenshots identical |
| 2026-11-24 | 0027182a | `smoke`, `level` and `levels` pass with the GOG game files: all 26 campaign maps, each past its pregame screen; qagame and cgame loaded 26 times each |
| 2026-11-24 | ab089383 | Handheld 1280x720 and docked 1920x1080; the controller opened once; built-in modules reset on every reload |
| 2026-11-24 | f11077f7 | First boot: GL 4.3 compatibility on Mesa 20.1 nouveau, 20 s of menu frames, auto exit |

Heaviest maps by median vertices per frame in the `levels` run: sfm (~12.0k, peak 17.5k), forest (~11.9k), boss2
(~10.8k), xlabs (~10.6k). Forest and escape1 (flares, dynamic lights) are the scenes every kit measures.
