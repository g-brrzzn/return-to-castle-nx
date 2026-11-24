/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_stats.c -- where each frame's time goes, for the [perf] log line.
//
// nx/platform.mk links with --wrap for the big pieces of a frame, so they are
// timed in microseconds without touching their sources:
//   SV_Frame        server and game logic (AI, scripts, physics)
//   CL_Frame        client: cgame, renderer front and back end, sound, swap
//   S_Update        sound mixing (inside CL_Frame)
//   GLimp_EndFrame  the buffer swap (inside CL_Frame); with vsync on, time
//                   spent here is mostly waiting for the screen
// and the GPU's own time per frame is read from GL timer queries.
// Frame times are kept per interval for percentiles, and frames over
// RTC_HITCH_MS (50 ms by default) are logged one by one as [RTC-HITCH].
//
// NX_StatsPhase is what the main thread is doing, for the hang watchdog.

#include <string.h>
#include <stdlib.h>
#include <switch.h>
#include <SDL.h>
#include <SDL_opengl.h>

#include "../../SP/code/qcommon/q_shared.h"
#include "../../SP/code/qcommon/qcommon.h"

#include "nx_local.h"

volatile const char *NX_StatsPhase = "start";
volatile u32 NX_StatsFrameCount;
volatile int NX_StatsAbIndex;

void __real_SV_Frame( int msec );
void __real_CL_Frame( int msec );
void __real_S_Update( void );
void __real_GLimp_EndFrame( void );
void __real_Cbuf_Execute( void );
long __real_FS_ReadFile( const char *qpath, void **buffer );
int __real_FS_Read( void *buffer, int len, fileHandle_t f );
void __real_CL_CGameRendering( int stereo );
void __real_RE_RenderScene( const void *fd );
void __real_RB_ExecuteRenderCommands( const void *data );

typedef struct {
	u64 total, max;   // ticks
	int count;
} nxTimer_t;

static nxTimer_t nxSv, nxCl, nxSnd, nxSwap, nxClCpu, nxFrameCpu;
static u64 nxFrameCpuStart;

// This frame's pieces, for the hitch line.
static u64 nxFrameSv, nxFrameCl, nxFrameSnd, nxFrameSwap;

static inline u64 NX_Ticks( void )
{
	return armGetSystemTick();
}

static inline float NX_TicksToMs( u64 ticks )
{
	return armTicksToNs( ticks ) / 1000000.0f;
}

// CPU time the main thread has run (system ticks), 0 where the kernel does
// not say (some emulators). Wall time minus this is time spent waiting: on
// the GPU, vsync, a lock or sleep.
static qboolean nxCpuOk = qtrue;
static inline u64 NX_ThreadCpuTicks( void )
{
	u64 ticks = 0;

	if ( nxCpuOk && R_FAILED( svcGetInfo( &ticks, InfoType_ThreadTickCount, CUR_THREAD_HANDLE, (u64)-1 ) ) ) {
		nxCpuOk = qfalse;
		ticks = 0;
	}
	return ticks;
}

static void NX_TimerAdd( nxTimer_t *t, u64 ticks )
{
	t->total += ticks;
	if ( ticks > t->max ) {
		t->max = ticks;
	}
	t->count++;
}

void __wrap_SV_Frame( int msec )
{
	u64 start = NX_Ticks();

	NX_StatsPhase = "server";
	__real_SV_Frame( msec );
	nxFrameSv = NX_Ticks() - start;
	NX_TimerAdd( &nxSv, nxFrameSv );
	NX_StatsPhase = "between";
}

void __wrap_CL_Frame( int msec )
{
	u64 start = NX_Ticks();
	u64 cpuStart = NX_ThreadCpuTicks();

	NX_StatsPhase = "client";
	__real_CL_Frame( msec );
	nxFrameCl = NX_Ticks() - start;
	NX_TimerAdd( &nxCl, nxFrameCl );
	NX_TimerAdd( &nxClCpu, NX_ThreadCpuTicks() - cpuStart );
	NX_StatsPhase = "between";
}

void __wrap_S_Update( void )
{
	const char *phase = (const char *)NX_StatsPhase;
	u64 start = NX_Ticks();

	NX_StatsPhase = "sound";
	__real_S_Update();
	nxFrameSnd += NX_Ticks() - start;
	NX_StatsPhase = phase;
}

// nx_swapWait: whether the frame waits for the GPU before it goes to the screen.
//   0  no (the engine's default with r_finish 0)
//   1  glFinish (on the Switch's Mesa a busy wait: the CPU spins)
//   2  a fence, polled with short sleeps: the same wait without spinning
// kit3 found a frame queued while the GPU still draws it shown at 30 fps even
// when CPU and GPU fit in 16.7 ms, and 60 fps when the GPU was done first.
#ifndef GL_SYNC_GPU_COMMANDS_COMPLETE
#define GL_SYNC_GPU_COMMANDS_COMPLETE 0x9117
#define GL_ALREADY_SIGNALED 0x911A
#define GL_CONDITION_SATISFIED 0x911C
#endif
typedef struct __GLsync *nxGLsync;
typedef nxGLsync ( APIENTRY *nxFenceSyncFn )( GLenum, GLbitfield );
typedef GLenum ( APIENTRY *nxClientWaitSyncFn )( nxGLsync, GLbitfield, GLuint64 );
typedef void ( APIENTRY *nxDeleteSyncFn )( nxGLsync );
typedef void ( APIENTRY *nxFinishFn )( void );

static void NX_SwapWait( void )
{
	static cvar_t *nx_swapWait;
	static void *context;
	static nxFenceSyncFn fenceSync;
	static nxClientWaitSyncFn clientWaitSync;
	static nxDeleteSyncFn deleteSync;
	static nxFinishFn finish;
	void *current;

	if ( !nx_swapWait ) {
		nx_swapWait = Cvar_Get( "nx_swapWait", "0", 0 );   // not saved: a test setting for now
	}
	if ( !nx_swapWait->integer ) {
		return;
	}
	current = SDL_GL_GetCurrentContext();
	if ( !current ) {
		return;
	}
	if ( current != context ) {
		context = current;
		fenceSync = (nxFenceSyncFn)SDL_GL_GetProcAddress( "glFenceSync" );
		clientWaitSync = (nxClientWaitSyncFn)SDL_GL_GetProcAddress( "glClientWaitSync" );
		deleteSync = (nxDeleteSyncFn)SDL_GL_GetProcAddress( "glDeleteSync" );
		finish = (nxFinishFn)SDL_GL_GetProcAddress( "glFinish" );
	}
	if ( nx_swapWait->integer == 1 || !fenceSync || !clientWaitSync || !deleteSync ) {
		if ( finish ) {
			finish();
		}
		return;
	}
	{
		nxGLsync sync = fenceSync( GL_SYNC_GPU_COMMANDS_COMPLETE, 0 );
		u64 until = NX_Ticks() + armNsToTicks( 50000000 );   // 50 ms at most
		int first = 1;

		if ( !sync ) {
			return;
		}
		for ( ;; ) {
			// The first check flushes the commands to the GPU (SYNC_FLUSH_COMMANDS_BIT).
			GLenum r = clientWaitSync( sync, first ? 0x00000001 : 0, 0 );

			first = 0;
			if ( r == GL_ALREADY_SIGNALED || r == GL_CONDITION_SATISFIED || NX_Ticks() > until ) {
				break;
			}
			svcSleepThread( 250000 );   // 0.25 ms
		}
		deleteSync( sync );
	}
}

void __wrap_GLimp_EndFrame( void )
{
	const char *phase = (const char *)NX_StatsPhase;
	u64 start = NX_Ticks();

	NX_StatsPhase = "swap";
	NX_GpuTimeBeforeSwap();
	NX_SwapWait();
	__real_GLimp_EndFrame();
	NX_GpuTimeFrameEnd();
	nxFrameSwap += NX_Ticks() - start;
	NX_StatsPhase = phase;

	// The swap interval SDL really has, logged when it changes (r_swapInterval
	// is only a request, applied at a vid_restart).
	{
		static int logged = -100;
		int interval = SDL_GL_GetSwapInterval();

		if ( interval != logged ) {
			logged = interval;
			NX_LogPrintf( "[RTC] swap interval now %d (r_swapInterval %d)\n", interval,
				Cvar_VariableIntegerValue( "r_swapInterval" ) );
		}
	}
}

// The client's frame in pieces, wall and CPU time of each (the CPU time is the
// main thread's own, from the kernel: the rest is waiting). cgame includes the
// renderer's front end for its scenes (RE_RenderScene: culling, sorting,
// building the surface list); the back end (the GL calls, vertex work, and the
// swap) runs from the end of the frame.
static nxTimer_t nxCg, nxCgCpu, nxFront, nxFrontCpu, nxBack, nxBackCpu;

void __wrap_CL_CGameRendering( int stereo )
{
	const char *phase = (const char *)NX_StatsPhase;
	u64 start = NX_Ticks(), cpu = NX_ThreadCpuTicks();

	NX_StatsPhase = "cgame";
	__real_CL_CGameRendering( stereo );
	NX_TimerAdd( &nxCg, NX_Ticks() - start );
	NX_TimerAdd( &nxCgCpu, NX_ThreadCpuTicks() - cpu );
	NX_StatsPhase = phase;
}

void __wrap_RE_RenderScene( const void *fd )
{
	const char *phase = (const char *)NX_StatsPhase;
	u64 start = NX_Ticks(), cpu = NX_ThreadCpuTicks();

	NX_StatsPhase = "renderer front end";
	__real_RE_RenderScene( fd );
	nxFront.total += NX_Ticks() - start;           // summed over the frame's scenes,
	nxFrontCpu.total += NX_ThreadCpuTicks() - cpu;  // counted per frame in NX_StatsFrame
	NX_StatsPhase = phase;
}

void __wrap_RB_ExecuteRenderCommands( const void *data )
{
	const char *phase = (const char *)NX_StatsPhase;
	u64 start = NX_Ticks(), cpu = NX_ThreadCpuTicks();

	NX_StatsPhase = "renderer back end";
	NX_GpuTimeFrameStart();
	__real_RB_ExecuteRenderCommands( data );
	NX_TimerAdd( &nxBack, NX_Ticks() - start );
	NX_TimerAdd( &nxBackCpu, NX_ThreadCpuTicks() - cpu );
	NX_StatsPhase = phase;
}

// Console commands, where maps load (spmap, loadgame, ...): only the phase.
void __wrap_Cbuf_Execute( void )
{
	const char *phase = (const char *)NX_StatsPhase;

	NX_StatsPhase = "commands (map loads run here)";
	__real_Cbuf_Execute();
	NX_StatsPhase = phase;
}

// File reads (pk3 inflate included), counted from other objects: the
// renderer's and sound's loads, cgame and the game through the engine.
// Calls inside files.c itself are not seen.
static u64 nxFsTicks, nxFsBytes, nxFsFiles;

long __wrap_FS_ReadFile( const char *qpath, void **buffer )
{
	u64 start = NX_Ticks();
	long len = __real_FS_ReadFile( qpath, buffer );

	nxFsTicks += NX_Ticks() - start;
	if ( buffer && len > 0 ) {
		nxFsBytes += len;
		nxFsFiles++;
	}
	return len;
}

int __wrap_FS_Read( void *buffer, int len, fileHandle_t f )
{
	u64 start = NX_Ticks();
	int read = __real_FS_Read( buffer, len, f );

	nxFsTicks += NX_Ticks() - start;
	if ( read > 0 ) {
		nxFsBytes += read;
	}
	return read;
}

// File reading since the last call, for [RTC-LOAD]; resets the counters.
void NX_StatsFsText( char *out, int size )
{
	Com_sprintf( out, size, "files read: %lu whole files + streams, %.1f MB in %.0f ms",
		(unsigned long)nxFsFiles, nxFsBytes / 1048576.0f, NX_TicksToMs( nxFsTicks ) );
	nxFsTicks = nxFsBytes = nxFsFiles = 0;
}

//===================================================================
// GPU time: GL_TIME_ELAPSED queries, one per frame, read a few frames later
//===================================================================

#ifndef GL_TIME_ELAPSED
#define GL_TIME_ELAPSED 0x88BF
#endif
#ifndef GL_QUERY_RESULT_AVAILABLE
#define GL_QUERY_RESULT_AVAILABLE 0x8867
#define GL_QUERY_RESULT 0x8866
#endif

#define NX_GPU_QUERIES 4

typedef void ( APIENTRY *nxGenQueriesFn )( GLsizei, GLuint * );
typedef void ( APIENTRY *nxBeginQueryFn )( GLenum, GLuint );
typedef void ( APIENTRY *nxEndQueryFn )( GLenum );
typedef void ( APIENTRY *nxGetQueryObjectivFn )( GLuint, GLenum, GLint * );
typedef void ( APIENTRY *nxGetQueryObjectui64vFn )( GLuint, GLenum, GLuint64 * );

static struct {
	qboolean tried, ok;
	nxGenQueriesFn gen;
	nxBeginQueryFn begin;
	nxEndQueryFn end;
	nxGetQueryObjectivFn getiv;
	nxGetQueryObjectui64vFn getui64;
	GLuint ids[NX_GPU_QUERIES];
	qboolean pending[NX_GPU_QUERIES];
	int current;          // -1: none running
	void *context;        // the GL context the queries belong to
} nxGpu = { .current = -1 };

static u64 nxGpuTotalNs, nxGpuMaxNs;
static int nxGpuCount;

// The 3D scenes' share of it: GL_TIMESTAMP before and after each RC_DRAW_SURFS
// (the view, and the 3D models some menus and the HUD draw); the rest of the
// frame is 2D (HUD, menus, console) and clears.
#ifndef GL_TIMESTAMP
#define GL_TIMESTAMP 0x8E28
#endif
#define NX_GPU_SCENES 128
typedef void ( APIENTRY *nxQueryCounterFn )( GLuint, GLenum );
static struct {
	qboolean ok;
	nxQueryCounterFn counter;
	GLuint ids[NX_GPU_SCENES][2];
	qboolean pending[NX_GPU_SCENES];
	int next, open;   // open: the pair started and not ended, -1 none
} nxScene = { .open = -1 };
static u64 nxGpuSceneNs;
static int nxGpuSceneCount;
static void NX_GpuSceneCollect( void );

static void NX_GpuFrame( void )
{
	void *context = SDL_GL_GetCurrentContext();
	int i, next;

	if ( !context ) {
		return;
	}

	// vid_restart makes a new context: the old query names are gone.
	if ( context != nxGpu.context ) {
		nxGpu.context = context;
		nxGpu.tried = qfalse;
		nxScene.ok = qfalse;
		nxGpu.current = -1;
		memset( nxGpu.pending, 0, sizeof( nxGpu.pending ) );
	}

	if ( !nxGpu.tried ) {
		nxGpu.tried = qtrue;
		nxGpu.gen = (nxGenQueriesFn)SDL_GL_GetProcAddress( "glGenQueries" );
		nxGpu.begin = (nxBeginQueryFn)SDL_GL_GetProcAddress( "glBeginQuery" );
		nxGpu.end = (nxEndQueryFn)SDL_GL_GetProcAddress( "glEndQuery" );
		nxGpu.getiv = (nxGetQueryObjectivFn)SDL_GL_GetProcAddress( "glGetQueryObjectiv" );
		nxGpu.getui64 = (nxGetQueryObjectui64vFn)SDL_GL_GetProcAddress( "glGetQueryObjectui64v" );
		nxGpu.ok = nxGpu.gen && nxGpu.begin && nxGpu.end && nxGpu.getiv && nxGpu.getui64;
		if ( nxGpu.ok ) {
			nxGpu.gen( NX_GPU_QUERIES, nxGpu.ids );
		}
		nxScene.counter = (nxQueryCounterFn)SDL_GL_GetProcAddress( "glQueryCounter" );
		nxScene.ok = nxGpu.ok && nxScene.counter;
		nxScene.next = 0;
		nxScene.open = -1;
		memset( nxScene.pending, 0, sizeof( nxScene.pending ) );
		if ( nxScene.ok ) {
			nxGpu.gen( NX_GPU_SCENES * 2, &nxScene.ids[0][0] );
		}
		NX_LogPrintf( "[RTC] GPU timer queries %s\n", nxGpu.ok ? "on" : "not available" );
	}
	if ( !nxGpu.ok ) {
		return;
	}

	// Close the query that covered the frame just finished.
	if ( nxGpu.current >= 0 ) {
		nxGpu.end( GL_TIME_ELAPSED );
		nxGpu.pending[nxGpu.current] = qtrue;
	}

	NX_GpuSceneCollect();

	// Collect any finished results.
	for ( i = 0; i < NX_GPU_QUERIES; i++ ) {
		GLint available = 0;
		GLuint64 ns = 0;

		if ( !nxGpu.pending[i] ) {
			continue;
		}
		nxGpu.getiv( nxGpu.ids[i], GL_QUERY_RESULT_AVAILABLE, &available );
		if ( !available ) {
			continue;
		}
		nxGpu.getui64( nxGpu.ids[i], GL_QUERY_RESULT, &ns );
		nxGpu.pending[i] = qfalse;
		nxGpuTotalNs += ns;
		if ( ns > nxGpuMaxNs ) {
			nxGpuMaxNs = ns;
		}
		nxGpuCount++;
	}

	// Start the next one on a free slot (skip a frame if all are in flight).
	next = ( nxGpu.current + 1 ) % NX_GPU_QUERIES;
	if ( nxGpu.pending[next] ) {
		nxGpu.current = -1;
		return;
	}
	nxGpu.begin( GL_TIME_ELAPSED, nxGpu.ids[next] );
	nxGpu.current = next;
}

//===================================================================
// Per frame, per interval
//===================================================================

#define NX_MAX_FRAMES 2048

static float nxFrameMs[NX_MAX_FRAMES];
static int nxNumFrames;

// Called by the renderer's back end around each 3D scene (tr_backend.c).
void NX_GpuScene( int start )
{
	if ( !nxScene.ok || SDL_GL_GetCurrentContext() != nxGpu.context ) {
		return;
	}
	if ( start ) {
		if ( nxScene.open >= 0 || nxScene.pending[nxScene.next] ) {
			return;   // all in flight: this scene is not counted
		}
		nxScene.open = nxScene.next;
		nxScene.counter( nxScene.ids[nxScene.open][0], GL_TIMESTAMP );
	} else if ( nxScene.open >= 0 ) {
		nxScene.counter( nxScene.ids[nxScene.open][1], GL_TIMESTAMP );
		nxScene.pending[nxScene.open] = qtrue;
		nxScene.next = ( nxScene.open + 1 ) % NX_GPU_SCENES;
		nxScene.open = -1;
	}
}

static void NX_GpuSceneCollect( void )
{
	int i;

	if ( !nxScene.ok ) {
		return;
	}
	for ( i = 0; i < NX_GPU_SCENES; i++ ) {
		GLint available = 0;
		GLuint64 t0 = 0, t1 = 0;

		if ( !nxScene.pending[i] ) {
			continue;
		}
		nxGpu.getiv( nxScene.ids[i][1], GL_QUERY_RESULT_AVAILABLE, &available );
		if ( !available ) {
			continue;
		}
		nxGpu.getui64( nxScene.ids[i][0], GL_QUERY_RESULT, &t0 );
		nxGpu.getui64( nxScene.ids[i][1], GL_QUERY_RESULT, &t1 );
		nxScene.pending[i] = qfalse;
		if ( t1 > t0 ) {
			nxGpuSceneNs += t1 - t0;
			nxGpuSceneCount++;
		}
	}
}

// nx_abLabel by small index, for the profiler's samples.
static char nxAbLabels[NX_STATS_MAX_AB][32];

static void NX_StatsTrackLabel( void )
{
	static char last[32] = "\1";
	const char *label = Cvar_VariableString( "nx_abLabel" );
	int i;

	if ( !strcmp( label, last ) ) {
		return;
	}
	Q_strncpyz( last, label, sizeof( last ) );
	for ( i = 0; i < NX_STATS_MAX_AB; i++ ) {
		if ( !nxAbLabels[i][0] ) {
			Q_strncpyz( nxAbLabels[i], label, sizeof( nxAbLabels[i] ) );
			break;
		}
		if ( !strcmp( nxAbLabels[i], label ) ) {
			break;
		}
	}
	NX_StatsAbIndex = i < NX_STATS_MAX_AB ? i : NX_STATS_MAX_AB - 1;
}

void NX_StatsAbLabels( char labels[NX_STATS_MAX_AB][32] )
{
	memcpy( labels, nxAbLabels, sizeof( nxAbLabels ) );
}

static int NX_CompareFloat( const void *a, const void *b )
{
	float fa = *(const float *)a, fb = *(const float *)b;
	return fa < fb ? -1 : fa > fb;
}

// Called at the end of every engine frame with its length in ms.
void NX_StatsFrame( float frameMs, const char *map )
{
	static int hitchMs = -1, hitchesThisSecond, hitchSecond;

	NX_StatsFrameCount++;

	if ( nxNumFrames < NX_MAX_FRAMES ) {
		nxFrameMs[nxNumFrames++] = frameMs;
	}

	if ( hitchMs < 0 ) {
		hitchMs = nx_settings.hitchMs > 0 ? nx_settings.hitchMs : 50;
	}
	if ( frameMs >= hitchMs ) {
		int second = Sys_Milliseconds() / 1000;

		if ( second != hitchSecond ) {
			hitchSecond = second;
			hitchesThisSecond = 0;
		}
		if ( hitchesThisSecond++ < 5 ) {   // at most 5 lines a second
			NX_LogPrintf( "[RTC-HITCH] %.1f ms: server %.1f client %.1f (sound %.1f swap %.1f) map %s\n",
				frameMs, NX_TicksToMs( nxFrameSv ), NX_TicksToMs( nxFrameCl ), NX_TicksToMs( nxFrameSnd ),
				NX_TicksToMs( nxFrameSwap ), map );
		}
	}

	NX_TimerAdd( &nxSnd, nxFrameSnd );
	NX_TimerAdd( &nxSwap, nxFrameSwap );
	nxFront.count++;
	nxFrontCpu.count++;
	NX_StatsTrackLabel();
	{
		u64 cpu = NX_ThreadCpuTicks();
		if ( nxFrameCpuStart ) {
			NX_TimerAdd( &nxFrameCpu, cpu - nxFrameCpuStart );
		}
		nxFrameCpuStart = cpu;
	}
	nxFrameSv = nxFrameCl = nxFrameSnd = nxFrameSwap = 0;

	NX_StatsPhase = "gpu-query";
	NX_GpuFrame();
	// Next comes the start of the following frame: the event loop, where the
	// client parses the server's game state and loads cgame, models and sounds.
	NX_StatsPhase = "events (client loading runs here)";
}

static float NX_Avg( const nxTimer_t *t )
{
	return t->count ? NX_TicksToMs( t->total ) / t->count : 0.0f;
}

// The interval's numbers for the [perf] line; resets them.
void NX_StatsPerfText( char *out, int size )
{
	float p50 = 0, p95 = 0, p99 = 0;
	float gpuScale = NX_GpuClockScale();   // the GPU clock's units to real time (nx_gputime.c)
	unsigned int flareProbes, flareResults, flareLate, flareMissing;

	NX_FlareStats( &flareProbes, &flareResults, &flareLate, &flareMissing );

	if ( nxNumFrames ) {
		qsort( nxFrameMs, nxNumFrames, sizeof( float ), NX_CompareFloat );
		p50 = nxFrameMs[nxNumFrames / 2];
		p95 = nxFrameMs[( nxNumFrames * 95 ) / 100];
		p99 = nxFrameMs[( nxNumFrames * 99 ) / 100];
	}

	Com_sprintf( out, size,
		"p50 %.1f p95 %.1f p99 %.1f | sv %.2f/%.1f cl %.2f/%.1f snd %.2f swap %.2f/%.1f | gpu %.2f/%.1f (%d)"
		" | cpu frame %.2f cl %.2f | cg %.2f/%.2f front %.2f/%.2f back %.2f/%.2f (wall/cpu) | gpu3d %.2f (%d scenes)"
		" | flares probed %u used %u late %u unmatched %u",
		p50, p95, p99,
		NX_Avg( &nxSv ), NX_TicksToMs( nxSv.max ), NX_Avg( &nxCl ), NX_TicksToMs( nxCl.max ),
		NX_Avg( &nxSnd ), NX_Avg( &nxSwap ), NX_TicksToMs( nxSwap.max ),
		nxGpuCount ? nxGpuTotalNs * gpuScale / 1e6f / nxGpuCount : 0.0f, nxGpuMaxNs * gpuScale / 1e6f, nxGpuCount,
		NX_Avg( &nxFrameCpu ), NX_Avg( &nxClCpu ),
		NX_Avg( &nxCg ), NX_Avg( &nxCgCpu ), NX_Avg( &nxFront ), NX_Avg( &nxFrontCpu ),
		NX_Avg( &nxBack ), NX_Avg( &nxBackCpu ),
		nxGpuCount ? nxGpuSceneNs * gpuScale / 1e6f / nxGpuCount : 0.0f, nxGpuSceneCount,
		flareProbes, flareResults, flareLate, flareMissing );
	memset( &nxCg, 0, sizeof( nxCg ) );
	memset( &nxCgCpu, 0, sizeof( nxCgCpu ) );
	memset( &nxFront, 0, sizeof( nxFront ) );
	memset( &nxFrontCpu, 0, sizeof( nxFrontCpu ) );
	memset( &nxBack, 0, sizeof( nxBack ) );
	memset( &nxBackCpu, 0, sizeof( nxBackCpu ) );
	nxGpuSceneNs = 0;
	nxGpuSceneCount = 0;
	memset( &nxClCpu, 0, sizeof( nxClCpu ) );
	memset( &nxFrameCpu, 0, sizeof( nxFrameCpu ) );

	nxNumFrames = 0;
	memset( &nxSv, 0, sizeof( nxSv ) );
	memset( &nxCl, 0, sizeof( nxCl ) );
	memset( &nxSnd, 0, sizeof( nxSnd ) );
	memset( &nxSwap, 0, sizeof( nxSwap ) );
	nxGpuTotalNs = nxGpuMaxNs = 0;
	nxGpuCount = 0;
}
