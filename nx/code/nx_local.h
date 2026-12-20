/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_local.h -- the port's own runtime: settings, log, per-frame hooks.
//
// This header must not include engine headers: nx_main.c and nx_crash.c
// run before or outside the engine and only see libnx.

#ifndef NX_LOCAL_H
#define NX_LOCAL_H

#include <stddef.h>

#define NX_MAX_ARGS 64

// Settings from sdmc:/return-to-castle/env.txt (see docs/TESTING.md).
typedef struct {
	int  log;                 // RTC_LOG: 0 off, 1 on (default)
	char logFile[256];        // RTC_LOG_FILE, "{nro}" replaced by the NRO's name
	int  debugOut;            // RTC_DEBUG_OUT: mirror the log to svcOutputDebugString (default 1)
	int  errorDialog;         // RTC_ERROR_DIALOG: show fatal errors in the system applet (default 1)
	int  autoExitSecs;        // RTC_AUTO_EXIT_SECS: quit after N seconds, 0 off
	int  perfSecs;            // RTC_PERF_LOG: a [perf] line every N seconds, 0 off
	char padScript[4096];     // RTC_PAD_SCRIPT: "<ms>:<key>[+<key>][:<hold_ms>],..."
	char cmdScript[8192];     // RTC_CMD_SCRIPT: "<ms>:<console command>|<ms>:<command>|..."
	char swkbdText[256];      // RTC_SWKBD_TEXT: answer the software keyboard with this (tests)
	int  hitchMs;             // RTC_HITCH_MS: log frames at least this long (50)
	int  hangSecs;            // RTC_HANG_SECS: no frame for this long in focus = [RTC-HANG] (5)
	int  sysLogSecs;          // RTC_SYS_LOG: battery, temperatures, memory every N s (0 off)
	int  mesaCache;           // RTC_MESA_CACHE: Mesa's shader disk cache on the SD card (1)
	int  profileMs;           // RTC_PROFILE: sample the main thread every N ms into profile.txt (0 off)
	int  coresLogSecs;        // RTC_CORES_LOG: core and thread use every N s (0 off)
	int  fsCensusSecs;        // RTC_FS_CENSUS: SD card requests every N s and per load (0 off)
	char args[1024];          // RTC_ARGS: extra command line, e.g. "+devmap escape1 +set timescale 4"
} nxSettings_t;

extern nxSettings_t nx_settings;

// nx_env.c
void NX_LoadSettings( const char *nroPath );

// nx_log.c: the log file and the debug output; safe before the engine starts.
void NX_LogOpen( void );
void NX_LogWrite( const char *text );
void NX_LogPrintf( const char *fmt, ... ) __attribute__(( format( printf, 1, 2 ) ));
void NX_LogFlush( void );
void NX_LogClose( void );
void NX_LogSetAsync( int on );   // nx_logAsync
int NX_LogIsAsync( void );

// nx_fscensus.c: SD card requests (RTC_FS_CENSUS)
void NX_FsCensusStart( void );
void NX_FsCensusReport( const char *why );
// nx_texstage.c: Mesa's texture staging buffers kept for the next upload (nx_texStage).
extern int nx_texStage;
void NX_TexStageTrim( const char *why );

// nx_pgo.c: profile counts of the PGO=gen build (empty in every other build)
void NX_PgoStart( void );
void NX_PgoSnapshot( const char *why );
void NX_FsCensusFrame( void );

// nx_applet.c
void NX_ScreenSize( int *width, int *height );   // 1280x720 handheld, 1920x1080 docked
void NX_AppletFrame( void );

// nx_input.c
void NX_InputDefaults( void );   // once: controller binds and analog sticks

// nx_uipad.c
void NX_UiPadFrame( int msec );   // menu cursor from the sticks

// nx_gyro.c
void NX_GyroFrame( int msec );   // gyro aiming (nx_gyro)
void NX_AimAssistFrame( void );   // aim assist strength (nx_aimAssist, nx_aimassist.c)
void NX_LookFrame( void );        // look speed and invert (nx_look.c)
void NX_RumbleFrame( void );      // vibration (nx_rumble.c)

// nx_stats.c
void NX_StatsFrame( float frameMs, const char *map );
void NX_StatsPerfText( char *out, int size );
#define NX_STATS_MAX_AB 32
extern volatile const char *NX_StatsPhase;
extern volatile int NX_StatsAbIndex;      // nx_abLabel as a small index, for the profiler
void NX_StatsAbLabels( char labels[NX_STATS_MAX_AB][32] );

// nx_profiler.c
void NX_ProfilerStart( int periodMs );

// nx_gputime.c: the GPU's frame, by kind of surface (regions)
#define NX_GPU_PRE      0
#define NX_GPU_CLEAR    1
#define NX_GPU_SKY      2
#define NX_GPU_OPAQUE   3
#define NX_GPU_ALPHA    4
#define NX_GPU_FOG      5
#define NX_GPU_BLEND    6
#define NX_GPU_POST     7
#define NX_GPU_2D       8
#define NX_GPU_REGIONS  9
#define NX_GPU_END      255
void NX_GpuMark( int region );
void NX_GpuTimeFrameStart( void );
void NX_GpuTimeBeforeSwap( void );
void NX_GpuTimeFrameEnd( void );
void NX_GpuTimeText( char *out, int size );
int NX_GpuRegionForSort( float sort );

// nx_cores.c
void NX_CoresStart( int seconds );
void NX_CoresFrame( void );

// nx_flares.c
void NX_FlareStats( unsigned int *probes, unsigned int *results, unsigned int *notReady, unsigned int *missing );
void NX_StatsFsText( char *out, int size );

// nx_sys.c
void NX_SysLogStart( void );
void NX_SysLogMemory( const char *why );
void NX_SysFrame( void );
void NX_SysExit( void );
void NX_SysLoadBegin( const char *why );
void NX_SysLoadEnd( const char *why );
int NX_ClientLoading( void );
float NX_GpuClockScale( void );

// nx_watchdog.c
void NX_WatchdogStart( void );
void NX_WatchdogStop( void );

// nx_crash.c
void NX_CrashLogImageBase( void );

// Called by the engine (hooks marked "Return to Castle NX" in SP/).
void NX_Frame( void );                                          // end of Com_Frame
void NX_RenderStatsFrame( int batches, int verts, int tris );   // R_PerformanceCounters

#endif
