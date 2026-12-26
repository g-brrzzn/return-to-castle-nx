# Performance

[docs](README.md) › Performance

Where the time goes on the console, what was changed, and the switch that turns each change off. All numbers are
from the console (handheld, 1280x720) unless marked; the sessions behind them are in
[progress-log.md](progress-log.md).

## Where it stands

| | Before (kit1-kit5) | Now (kit7) | Change |
|---|---|---|---|
| Frame rate, forest and escape1 at 720p | 30 fps | 60 fps | ×2 |
| GPU per frame, forest | 27.6 ms | 5-7 ms | −75 to −80 % |
| Main thread's CPU per frame | 4-7 ms (CPU at 1785 MHz) | 7.5-9.5 ms (1020 MHz) | the CPU's normal clock |
| Loading forest | 24.5-33 s | 14.0 s | −43 to −58 % |
| Loading escape1 | 29.3-32.6 s | 15.2 s | −48 to −53 % |
| Start to the main menu (the longest frame) | 8.8-15.4 s | 1.9 s | −78 to −88 % |
| Saving | 3.6-4.6 s | 0.15-0.6 s | −87 to −96 % |

Clocks in play: CPU 1020 MHz, GPU 307.2 MHz, memory 1331.2 MHz, the system's usual handheld configuration. A frame is
16.7 ms at 60 fps: the GPU uses about a third of it, the main thread about half.

## What changed, and how to turn it off

| Change | Effect | Off switch |
|---|---|---|
| **The CPU boost only while loading** (`nx_sys.c`). The boost the port asked for at start is a configuration of its own with the GPU at 76.8 MHz; it was never turned off | 30 → 60 fps | `nx_cpuBoost 2` (the old way), `0` (never) |
| **The boost over the whole load**: from the server's map load to the first frame in game, and every video restart | part of the load gain; the system's file service runs on the same CPU clock | `nx_cpuBoost 0` |
| **One zip handle per file without searching the pk3 again** (`unzReOpen`, `files.c`). Each file a game module opened searched the zip's directory from the end: ~70 small reads | most of the load gain (38 s of one session's load samples) | none (engine change) |
| **64 KB write buffer** (`Sys_FOpen`). Saves flushed every 1 KB | saves 3.6-4.6 → 0.15-0.6 s | none |
| **The pk3s read through a buffer of the port's own** (`zlib-1.2.11/ioapi.c`). newlib refilled 1 KB per request to the file service and dropped its buffer at every seek, so each file in a pk3 read its header and then its data separately. Now a seek only moves the position: one 64 KB read holds a small file whole. Loose files read through 64 KB too (`Sys_FOpen`) | emulator: village1 load 17.8-29.6 → 8.0 s, its file reads 9.2-17.1 → 3.4 s; console: no change (kit9, escape1 16.7 s against 16.1 s) | none |
| **Folders that do not exist, remembered** (`Sys_FOpen`, `sys_unix.c`). Before the pk3s the engine looks for every file as a loose file in each search folder: a stat and an open that fails, metadata requests the SD card answers slowly (kit9: ~3 s of each load). One stat per folder now answers for every file in it; `Sys_Mkdir` forgets the list | with the next row (kit10): loads −2.0 to −2.6 s (escape1 16.1 → 13.5 s, forest 12.8 → 10.5 s), file reads 6.2-7.8 → 3.7-4.8 s; `Sys_FOpen` 14.2 → 1.0 % of the load samples | none |
| **Bigger reads for inflate** (`UNZ_BUFSIZE` 16 → 128 KB, `unzip.c`). kit9 read the pk3s at ~19 MB/s in 16 KB requests (and the port's 64 KB buffer did not change the console's load time: escape1 16.7 s against kit8's 16.1 s) | shipped with the row above; the read rate stayed ~19 MB/s, so most of kit10's gain is the folders | none |
| **The boost until the first frames settle** (`nx_sys.c`): 15 frames in a row under 40 ms, at most 4 s after the first frame in game. kit8 had 0.3-0.8 s frames after the boost went off, before the pregame screen | **UNVERIFIED** (kit9) | `nx_cpuBoost 0` |
| **The loading screen redrawn at most every 100 ms** (`nx_sys.c`, wrap of `SCR_UpdateScreen`): cgame redrew it after each thing it loaded, each redraw a swap waiting for the screen. Emulator: 14 of 46 redraws in an escape1 load; `[RTC-LOAD] loading screen` line | **UNVERIFIED** (up to ~0.5 s a load if each skipped redraw waited a refresh) | `nx_loadDrawMs 0` |
| **pk3 read ahead on core 2** (`ioapi.c`): once a file streams, the next 256 KB block is read by a thread on core 2 while the main thread inflates. Emulator, escape1: 85 blocks asked, 66 used (~16 of 106 MB); `[RTC-LOAD] pk3 read ahead` line | **UNVERIFIED** (at most ~0.9 s a load at the card's ~19 MB/s) | `nx_pakPrefetch 0` |
| **Texture staging buffers kept** (`nx_texstage.c`): Mesa's nvc0 makes a new buffer object for each texture level it uploads and frees it after the copy; on the Switch each is several requests to the GPU's services plus a large malloc and free (kit13 profile of two loads: `nvIoctl` 18.4 % of the samples, 850 of 932 `_free_r` samples under those buffers). A finished buffer now waits in a cache for the next upload of its size; 85-93 % of a map's uploads reuse one (`[RTC-LOAD] texture staging` line) | kit14, handheld, against `nx_texStage 0` in the same session: escape1 10.5-10.8 → 7.8-8.1 s, forest 8.8-9.1 → 6.8-7.0 s (−2.0 to −2.7 s); the GPU requests of two loads 2,262 → 702 samples, `_free_r` 731 → 102 | `nx_texStage 0` |
| **pk3 CRCs on the CPU's CRC32 instructions** (`nx_crc.c`): zlib's byte-table CRC was 161 samples of the same profile (~0.16 s a load) | kit14: on in both arms of the A/B, so not measured alone; the `nx_texStage 0` loads were 0-0.35 s shorter than kit13's, within the noise; 28 samples left of 161 | none (same result; falls back to zlib's if the self-check differs) |
| **No "safe" video mode after a close from HOME** (`sys_main.c`). Every start did a second video restart from 640x480 | the start's longest frame | none |
| **Flares without waiting for the GPU** (`nx_flares.c`): an occlusion query read two frames later instead of a depth read per flare | the back end's waits 22-30 % → 7.5 % (emulator) | `nx_flareAsync 0` |
| **No `glFinish` in frames without a 3D view** (menus, loading screens) | the CPU stops spinning there | `r_finish 1` |
| **Profile-guided optimisation** (`make -C nx PGO=use`, [BUILDING.md](BUILDING.md#profile-guided-optimisation-pgo)): trained in the emulator on `pgotrain` (six maps walked and fought through); code 9.19 → 9.92 MB. Emulator `bench`, two runs each way: the main thread's CPU per frame forest 3.2-3.3 → 2.9-3.0 ms, escape1 2.8 → 2.4-2.6 ms (−9 to −11 %) | Console (kit15, against kit14's four handheld states): the main thread's CPU a frame forest 7.52-7.65 → 7.21 ms still, 6.47-6.59 → 6.17 ms walking, escape1 8.04-8.13 → 7.95 ms still (−2 to −5 %); loads escape1 7.78-8.13 → 7.62 s, forest 6.85-7.03 → 6.65 s | the normal build (`make -C nx`); the release build is not PGO yet |
| **Vertex ranges to Mesa** (`glDrawRangeElements`) | Mesa skips scanning the indices of every draw | `nx_drawRange 0` |
| **The dynamic lights' vertex loop in NEON** (`nx_dlight.c`): kit15, dam at its start, 4.3 % of the main thread's time in `ProjectDlightTexture_scalar` and 0.5 % in its `lrintf` calls; escape1 2.1-4.4 %. Four vertices at a time, the same result: 48 million vertices checked with `nx_dlightNeon 2` in the emulator (dam and escape1), no difference in coordinates, colours or clip bits | kit17, with the next row: dam at its start, handheld, still, on / off / off / on 14.64 / 14.71 / 15.57 / 13.63 ms of the main thread's CPU a frame (1.0 ms less on average); the profile's dynamic-light loop 4.5-5.5 % → 1.7-2.0 %. escape1 unchanged within the noise | `nx_dlightNeon 0` |
| **Splines' distances summed once** (`splines.cpp`, `nx_spline.c`): the lights that follow a spline (dam's searchlights) summed the whole spline twice per frame each, under cgame's `getCameraInfo`: ~3.5 % with `sin` and `cos` in kit15's dam profile. Now summed when the spline is built and the point found by bisection, in the same order and types: ~6,300 calls checked with `nx_splineCache 2`, no difference | kit17, with the row above: the splines' 2.8-3.0 % of dam's profile gone | `nx_splineCache 0` |

## What the GPU's frame is made of

From the GPU timeline (`[gpu]` lines), standing still at each map's start:

| Kind of surface | forest | escape1 |
|---|---|---|
| Opaque (walls, ground, models) | 73-78 % | 60-67 % |
| Sky | 7-11 % | 7-9 % |
| Sun, shadows, flares (after the scene) | 6-7 % | 11-13 % |
| Blended (glass, effects) | 5-6 % | 11-14 % |
| HUD and menus | ~0 | ~0 |

What each renderer feature costs the GPU (kit4, one off at a time; relative, so still valid):

| Off | forest | escape1 |
|---|---|---|
| Sky (`r_fastsky 1`) | −11 % | −20 % |
| Fog | −18 % | −13 % |
| Model detail (`r_lodbias 2`) | −26 % | 0 |
| Flares | 0 | −8 % |
| Dynamic lights, trilinear filtering, sun, texture size, detail textures | ~0 | ~0 |

Lower resolutions cut the GPU time less than the pixels (90 %, 80 %, 75 %: −15 %, −29 %, −36 %) and are not needed:
`nx_resolutionScale` stays at 1.

## How it is measured

- **On the console:** a `[perf]` line every second (frame time percentiles, CPU and wall time of each part of the
  frame), a `[gpu]` line (the GPU's own clock, scaled to real time: it runs at 0.614 of it), `[RTC-CLOCK]` (the clocks
  the system really runs), the sampling profiler (`RTC_PROFILE`), busy cores and threads. Sessions change one thing
  at a time under a label and keep a null control. [TESTING.md](TESTING.md).
- **In the emulator:** the main thread's CPU time on a fixed scene ranks CPU changes (the `bench` test, ~72 s, about
  10 % noise; the console takes 1.5-2.5 times the emulator's CPU time). Never frame rate or GPU time.

## Next

Where a load's time goes now (kit14 profile of escape1 and forest, label `LA`, 2 ms samples, 7-8 s a load):

| Part | A load | Next step |
|---|---|---|
| Reading the pk3s from the card (`fsFileRead`, one request per file) | ~2.9 s | the largest wait left; fewer, larger requests would need the files repacked |
| Mesa's GPU requests (`nvIoctl`): the textures' own buffer objects and the pushbuffer | ~0.7 s | was ~2.3 s before `nx_texStage` |
| Inflate | ~0.55 s | a faster codec only with repacked files |
| JPEG decoding (libjpeg 9, scaled IDCT for chroma) | ~0.5 s | libjpeg-turbo's NEON decoder (a devkitPro package) |
| Heap frees (`_free_r`) | ~0.1 s | was ~0.7 s before `nx_texStage` |
| CRC of each file | ~0.03 s | |
| Lighting and mipmaps of textures on the CPU | ~0.15 s | |

In play the main thread's CPU work is about 65 % game code, 25 % Mesa and libdrm, 7 % the C library (kit13, both
maps, still and walking); half of each frame waits for vsync. The release build is `-O2` without profile-guided
optimisation; the PGO build (above) took 2-5 % off on a console (kit15). Docked (kit15, 1920x1080): escape1 and forest 60 fps still
and walking, the GPU 7.8-9.5 ms of the 16.7 ms frame at 768 MHz. dam at its start, still, is the one scene that
misses: 34 fps docked (the main thread's CPU 16.1 ms, the GPU 9.0 ms), 58.5 fps handheld (CPU 14.9 ms). Its CPU
there: dynamic lights projected on the CPU (`ProjectDlightTexture_scalar`, 4.3 %), the client's camera splines
under cgame's `getCameraInfo` (~3.5 % with `sin`/`cos`; `idSplineList::totalDistance` walks the whole spline on
every call), the world's surfaces (`R_AddWorldSurfaces`, `RB_SurfaceFace`, ~8 %).

- The first frames in play after the pregame screen: a 300-350 ms frame in the server (the save at the map's start)
  and a 350-380 ms frame in the client (kit13).
- CPU headroom for heavier fights: the main thread does everything on one core while two sit idle; Quake III's
  old SMP split (the renderer's back end on a thread of its own) is the obvious next step if a scene needs it.
