# How the port is put together

[docs](README.md) › Architecture

## Layout

```text
SP/            iortcw single player, as upstream except for small marked hooks
MP/            iortcw multiplayer, untouched for now
nx/
  Makefile     top-level Switch build: runs SP/Makefile for PLATFORM=switch, then makes the .nro
  platform.mk  compiler, flags and libraries for the Switch (included by SP/Makefile)
  rules.mk     static game modules and Switch-only objects (included at the end of SP/Makefile)
  code/        Switch-only engine code
  assets/      icon.jpg (256x256) for the .nro, when there is one
docs/
```

## Changes inside `SP/`

Each is marked with a "Return to Castle NX" comment:

| File | Change |
|---|---|
| `SP/Makefile` | Two `-include` lines for `nx/platform.mk` and `nx/rules.mk`, which do nothing unless `PLATFORM=switch`; the passive console instead of the terminal one on the Switch. |
| `SP/code/qcommon/q_platform.h` | A `__SWITCH__` platform block (OS string, endianness, path separator). |
| `SP/code/qcommon/qcommon.h` | Declares `Sys_LoadStaticGameModule`. |
| `SP/code/qcommon/vm.c` | `VM_Create` asks for a built-in module first; `VM_Free` does not unload it. |
| `SP/code/qcommon/net_ip.c` | No `<ifaddrs.h>` on the Switch (the engine's portable fallback finds the local address). |
| `SP/code/sys/sys_main.c` | A stale PID file (the last run closed from HOME) is only reported: no "safe" video mode, which cost a second video restart at every start. |
| `SP/code/sys/sys_unix.c` | No `<sys/mman.h>` on the Switch; `Sys_FOpen` gives written files a 64 KB buffer (savegames flushed every 1 KB to the SD card) and fails at once in folders known not to exist (the cache is cleared by `Sys_Mkdir`). |
| `SP/code/qcommon/files.c`, `SP/code/zlib-1.2.11/unzip.c` | A file the game modules open gets its own handle on the pk3 from `unzReOpen`, a copy of the open pak's state, instead of `unzOpen` searching the zip's directory again. |
| `SP/code/zlib-1.2.11/ioapi.c`, `unzip.c` | The pk3s read through a 64 KB buffer of the port's own (seeks are free), inflate reads 128 KB at a time, and a thread on core 2 reads ahead while a file streams (`nx_pakPrefetch`); `unzip.c` tells the reader a file's size before its header is read, so a small file is one small read (`nx_pakSmallRead`). |
| `SP/code/qcommon/common.c` | Calls `NX_Frame()` at the end of every `Com_Frame`. `Com_RealTime` takes the console's local time from `NX_LocalTime` (newlib's `localtime` is UTC here). |
| `SP/code/renderer/tr_cmds.c` | Hands each frame's counters to `NX_RenderStatsFrame()` before they are cleared. |
| `SP/code/renderer/tr_init.c` | `RB_ReadPixels` asks `NX_ReadPixelsWide()` first (whole-frame screenshots in Ryubing, when `nx_readbackWide` is 1). |
| `SP/code/ui/ui_shared.c` | Clicking a text field opens the software keyboard (`NX_TextInput`) instead of waiting for a physical one. |
| `SP/code/renderer/tr_backend.c` | Marks each 3D scene for the GPU timing (`NX_GpuScene`), and each change of the kind of surface for the GPU timeline (`NX_GpuMark`); no `glFinish` at the swap in frames without a 3D view (menus, loading screens) unless `r_finish` is 1. |
| `SP/code/renderer/tr_flares.c` | A flare's visibility from an occlusion query read 2 frames later (`nx_flares.c`) instead of a depth read that waits for the GPU. |
| `SP/code/renderer/tr_shade.c` | `R_DrawElements` gives Mesa the vertex range (`glDrawRangeElements`, `nx_draw.c`), so it does not scan the indices for it. `ProjectDlightTexture_scalar` asks `NX_DlightVerts()` for its vertex loop first (`nx_dlight.c`). |
| `SP/code/splines/splines.cpp`, `splines.h` | A spline's distances are summed once when it is built: `totalDistance()` returns the sum and `idSplinePosition::getPosition` finds its point by bisection (`nx_splineCache`, `nx_spline.c`). |
| `SP/code/ui/ui_main.c` | In the in-game menu: X quick save, Y quick load with a question first, and their hint; the Save page's name field filled with the map, date and time. |
| `SP/code/sdl/sdl_input.c` (2) | No `SDL_StartTextInput` on the Switch: SDL shows the system keyboard for it. |
| `SP/code/sdl/sdl_input.c` | Keeps the open controller when SDL announces another npad slot (it announces all 8 at start). |
| `SP/code/qcommon/net_ip.c` (2) | Reads numeric IPv4 addresses directly (the resolver failed on `0.0.0.0` in Ryubing); `NET_Sleep` sleeps when there is no socket instead of returning at once. |
| `SP/code/sdl/sdl_glimp.c` | Asks SDL for a desktop GL compatibility context: SDL's Switch driver would give OpenGL ES, which the GL1 renderer cannot use. |

## The port's runtime (`nx/code/`)

| File | Does |
|---|---|
| `nx_main.c` | `SDL_GAMECONTROLLERCONFIG` by button label (SDL's own Switch entry is by position: its A is the B button); `userAppInit`/`userAppExit`: nxlink, SD paths, settings, the log, the command line (defaults, then `RTC_ARGS`, then the loader's arguments) |
| `nx_env.c` | Reads `sdmc:/return-to-castle/env.txt` |
| `nx_log.c` | The log file and `svcOutputDebugString`; with `nx_logAsync 1` a thread of its own writes the log to the card |
| `nx_console.c` | The engine's system console (`CON_*`), in place of `con_tty.c`/`con_passive.c` |
| `nx_frame.c` | Per frame: `[RTC-LEVEL]`, `[perf]`, the pad script, the command script, auto exit |
| `nx_applet.c` | Video defaults once (`nx_videoDefaults`: vsync, 60 fps cap, full-size textures); resolution from the operation mode (1280x720 handheld, 1920x1080 docked), a `vid_restart` on docking or undocking and after the game's first-run hardware preset (which sets 640x480) (`nx_autoResolution`), `com_unfocused` when out of focus |
| `nx_crash.c` | libnx's exception handler: registers and frame chain as ELF offsets |
| `nx_error.c` | `--wrap=Sys_ErrorDialog`: fatal errors to the log and the system's error applet |
| `nx_input.c` | The controller layout, applied once (`nx_inputDefaults`) and saved with the player's config |
| `nx_uipad.c` | `--wrap=Com_QueueEvent`: in menus, A clicks, B/+ go back, the d-pad sends arrows, a stick moves the menu cursor (`nx_uiPad`, `nx_uiCursorSpeed`); the focus moves by place on screen (`nx_uiPadSpatial`, `NX_UiMoveFocus` in `ui_shared.c`); in camera cutscenes A, B and + send enter (skip); ZL+ZR+left stick click writes a `[RTC-MARK]` |
| `nx_profiler.c` | A sampling profiler on the console (`RTC_PROFILE`): pauses the main thread every few ms, records where it is, its frame phase and A/B label, into `profile.txt`; `nx/tools/profile_report.py` names it |
| `nx_cores.c` | Core and thread use (`RTC_CORES_LOG`): a thread on each application core reads its idle time; `--wrap=threadCreate` catches every thread created and who created it |
| `nx_fscensus.c` | SD card requests (`RTC_FS_CENSUS`): `--wrap` on libnx's file calls counts every card access from any library, with bytes and time, main thread apart |
| `nx_draw.c` | `glDrawRangeElements` for the renderer's draws (`nx_drawRange`) |
| `nx_dlight.c` | The dynamic lights' vertex loop in NEON, four vertices at a time, the same result as the engine's (`nx_dlightNeon`; `2` computes both and counts the differences) |
| `nx_spline.c` | The switch for the splines' distances summed once (`nx_splineCache`; `2` computes both and counts the differences) |
| `nx_texstage.c` | `--wrap` of Mesa's `nvc0_miptree_transfer_map`/`_unmap`, `nouveau_bo_new`, `nouveau_bo_ref`, `nouveau_fence_unref_bo` and `GLimp_Shutdown`: a texture upload's staging buffer object, once its copy's fence has passed, goes to a cache for the next upload of the same size (`nx_texStage`); Mesa and libdrm_nouveau are not rebuilt |
| `nx_crc.c` | `--wrap=crc32`: zlib's CRC of every file read from a pk3 on the CPU's CRC32 instructions (same polynomial, self-checked against zlib's at the first call) |
| `nx_pgo.c` | Only in the `PGO=gen` build: writes every object's profile counts to the card every 60 s and at exit ([BUILDING.md](BUILDING.md#profile-guided-optimisation-pgo)) |
| `nx_gputime.c` | The GPU timeline (`nx_gpuTimeline`): timestamps the GPU writes into a buffer per frame, at the frame's start and end and at each change of the kind of surface; the `[gpu]` line; the GPU clock's rate against real time, from the frame periods (`NX_GpuClockScale`) |
| `nx_flares.c` | Flares without waiting for the GPU: occlusion queries whose results the GPU writes into a buffer per frame (`nx_flareAsync`) |
| `nx_textinput.c` | The Switch's software keyboard for the menus' text fields (hooked in `ui_shared.c`) |
| `nx_aimassist.c` | Aim assist (`nx_aimAssist`): the cgame picks the enemy near the crosshair (`CG_NX_AimScan`, `cg_view.c`); `CL_AdjustAngles` and `CL_JoystickMove` slow the turning near him and turn toward him while a stick moves |
| `nx_look.c` | The look speed and invert options (`nx_lookSpeed`, `nx_lookInvert`), applied in `CL_AdjustAngles` and `CL_JoystickMove` |
| `nx_rumble.c` | Vibration through `SDL_GameControllerRumble` (`nx_rumble`): the cgame asks for pulses on the player's shots (`CG_FireWeapon`), damage (`CG_DamageFeedback`) and explosions nearby (`CG_MissileHitWall`) |
| `nx_gyro.c` | Gyro aiming from libnx's six-axis sensor (`nx_gyro`, off by default): the wrist motion (Y) and the steering-wheel motion (Z) turn, the tilt (X) pitches, all the samples of a frame are averaged, the pad in the hands is picked (Pro Controller, then handheld, then the right Joy-Con) and the zero-drift mode is set to loose |
| `nx_stats.c` | `--wrap` of `SV_Frame`, `CL_Frame`, `S_Update`, `GLimp_EndFrame`, `Cbuf_Execute`, `CL_CGameRendering`, `RE_RenderScene`, `RB_ExecuteRenderCommands`, `FS_ReadFile`, `FS_Read`: wall and CPU time per piece of a frame, GPU timer queries (whole frame and 3D scenes), percentiles, hitches, the main thread's phase |
| `nx_sys.c` | System, memory, battery, temperature and clock (`[RTC-CLOCK]`) lines; the CPU boost only while loading (`nx_cpuBoost`: the start, `--wrap` of `SV_SpawnServer` and `CL_InitCGame`, the client from connecting to its first frame in game, video restarts); `nx_gpuBoost`, and for tests `nx_perfConfig`, `nx_gpuClockMHz` and `nx_cpuClockMHz` (put back on exit); `nx_abLabel` |
| `nx_watchdog.c` | A thread that reports stalls and hangs (`[RTC-STALL]`) |
| `nx_readback.c` | Whole-frame reads for screenshots in Ryubing (`nx_readbackWide`), from recomp-playbook `gl_readback_wide.c` |
| `nx_modules.c` | The table of built-in game modules |
| `nx_posix.c`, `nx_compat.h` | POSIX and socket gaps in libnx |

What each setting and log line means, and how to test: [TESTING.md](TESTING.md).

## Filling the gaps without editing upstream

- **`nx/code/nx_compat.h`** is force-included in every file (`-include`). It declares `struct ipv6_mreq` and
  `if_nametoindex`, which libnx's socket headers lack.
- **`nx/code/nx_posix.c`** provides the POSIX calls `sys_unix.c` links against and libnx does not have:
  `getuid`, `getpwuid`, `umask`, `mkfifo`, `execl`, `execvp` (all report "not available" in the way the engine
  already handles) and a `dirname` that keeps the `sdmc:/` root.

## Game modules without dlopen

On PC, the engine loads `qagame`, `cgame` and `ui` as shared libraries and calls their `dllEntry` and `vmMain`. The
Switch cannot load shared libraries, so they are linked into the executable:

1. `nx/rules.mk` pre-links each module's objects into one relocatable object (`ld -r`).
2. `objcopy` renames the two entry points (`qagame_vmMain`, `qagame_dllEntry`, ...) and makes every other symbol
   local. The modules and the engine share many function names (`Q_strncpyz`, the `bg_*` code, ...), and this keeps
   them apart without touching the module sources.
3. `nx/code/nx_modules.c` holds the table that `VM_Create` looks in before searching the disk.

Each module still gets its own copy of the shared code and its own globals, as with real shared libraries.

**Reloads start fresh, as with a shared library.** The engine unloads and loads a module again on a map change,
`vid_restart` and similar; a shared library then starts with its data as linked and its bss zeroed. A built-in
module would keep its last globals, so:

1. `nx/module.ld.in` (used by the `ld -r` step) gathers each module's writable data into `.data.nx_<module>` and its
   bss into `.bss.nx_<module>`, with `nx_<module>_data_start/_end` and `_bss_start/_end` symbols. The names match
   `switch.ld`'s `.data.*` and `.bss.*`, so they land in the normal sections.
2. On the first load, `nx_modules.c` copies the data range as linked; on every later load it copies it back and
   zeroes the bss, before calling `dllEntry`. The log says so: `[RTC] module ui: load 2, ..., reset to its first
   state`.

`.data.rel.ro` is left out: it is read-only after relocation.

## Start-up

libnx calls `userAppInit` before `main()` (in `nx/code/nx_main.c`). It first puts the Switch's default settings in
front of the command line (`r_mode -2` for the screen's own resolution, fullscreen, controller on, IPv4 only), so
arguments passed with `nxlink` still win. Then it starts the network (for `nxlink`), makes
`sdmc:/return-to-castle` the current directory (the engine's `fs_basepath`) and `$HOME` (its `fs_homepath`), and
turns on the CPU boost while loading. The engine's own `main()` in `SP/code/sys/sys_main.c` runs unchanged.
