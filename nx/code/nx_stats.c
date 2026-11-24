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

void __real_SV_Frame( int msec );
void __real_CL_Frame( int msec );
void __real_S_Update( void );
void __real_GLimp_EndFrame( void );
void __real_Cbuf_Execute( void );
long __real_FS_ReadFile( const char *qpath, void **buffer );
int __real_FS_Read( void *buffer, int len, fileHandle_t f );

typedef struct {
	u64 total, max;   // ticks
	int count;
} nxTimer_t;

static nxTimer_t nxSv, nxCl, nxSnd, nxSwap;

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

	NX_StatsPhase = "client";
	__real_CL_Frame( msec );
	nxFrameCl = NX_Ticks() - start;
	NX_TimerAdd( &nxCl, nxFrameCl );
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

void __wrap_GLimp_EndFrame( void )
{
	const char *phase = (const char *)NX_StatsPhase;
	u64 start = NX_Ticks();

	NX_StatsPhase = "swap";
	__real_GLimp_EndFrame();
	nxFrameSwap += NX_Ticks() - start;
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

	if ( nxNumFrames ) {
		qsort( nxFrameMs, nxNumFrames, sizeof( float ), NX_CompareFloat );
		p50 = nxFrameMs[nxNumFrames / 2];
		p95 = nxFrameMs[( nxNumFrames * 95 ) / 100];
		p99 = nxFrameMs[( nxNumFrames * 99 ) / 100];
	}

	Com_sprintf( out, size,
		"p50 %.1f p95 %.1f p99 %.1f | sv %.2f/%.1f cl %.2f/%.1f snd %.2f swap %.2f/%.1f | gpu %.2f/%.1f (%d)",
		p50, p95, p99,
		NX_Avg( &nxSv ), NX_TicksToMs( nxSv.max ), NX_Avg( &nxCl ), NX_TicksToMs( nxCl.max ),
		NX_Avg( &nxSnd ), NX_Avg( &nxSwap ), NX_TicksToMs( nxSwap.max ),
		nxGpuCount ? nxGpuTotalNs / 1e6f / nxGpuCount : 0.0f, nxGpuMaxNs / 1e6f, nxGpuCount );

	nxNumFrames = 0;
	memset( &nxSv, 0, sizeof( nxSv ) );
	memset( &nxCl, 0, sizeof( nxCl ) );
	memset( &nxSnd, 0, sizeof( nxSnd ) );
	memset( &nxSwap, 0, sizeof( nxSwap ) );
	nxGpuTotalNs = nxGpuMaxNs = 0;
	nxGpuCount = 0;
}
