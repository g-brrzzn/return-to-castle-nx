/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_gputime.c -- a timeline of the GPU's frame.
//
// kit4 showed the frame's GL_TIME_ELAPSED (nx_stats.c) does not tell the
// whole story: frames came every 33 ms with the GPU timed at 8.8 ms, and a
// fence placed at the end of a frame signalled 15-27 ms after the commands
// were sent. This takes the frame apart on the GPU's own clock:
//
//   - a GL_TIMESTAMP at the start of the frame, at every change of the kind
//     of surface being drawn (sky, opaque, alpha-tested, fog, blended), after
//     each 3D scene's list (sun, shadows, flares), for the 2D after it, and at
//     the end of the frame (before the swap);
//   - the GPU writes each into a buffer of its own (GL_ARB_query_buffer_object,
//     one per frame of a ring of 6, as the flares do in nx_flares.c), read
//     just before the slot is reused. Read only one frame back, right after
//     the swap, it waited for the GPU: in the emulator it tripled the back
//     end's CPU time;
//   - glGetInteger64v(GL_TIMESTAMP) right after the swap gives the GPU clock
//     as the CPU sees it, so the CPU's marks can be put on the GPU's clock.
//
// For each frame: span (the frame's first to last GPU timestamp), the gap
// since the previous frame's end (the GPU with nothing of ours to do), the
// latency (from the CPU sending a mark to the GPU reaching it), and the time
// per kind of surface. NX_GpuTimeText gives the averages for the [perf] line.
//
// The GPU's clock runs at its own rate (0.614 of real time on the console,
// kit5): every time printed is scaled to real ms by the rate measured from the
// frame periods (NX_GpuClockScale, "clock" on the line), and so are the [perf]
// line's GL_TIME_ELAPSED values (nx_stats.c).
//
// nx_gpuTimeline 0 turns it off.

#include <string.h>
#include <switch.h>
#include <SDL.h>
#include <SDL_opengl.h>

#include "../../SP/code/qcommon/q_shared.h"
#include "../../SP/code/qcommon/qcommon.h"

#include "nx_local.h"

#define NX_TL_RING   6   // a slot is read just before its reuse: six frames later, long done
#define NX_TL_MARKS  48

#ifndef GL_TIMESTAMP
#define GL_TIMESTAMP 0x8E28
#endif
#ifndef GL_QUERY_RESULT
#define GL_QUERY_RESULT 0x8866
#endif
#ifndef GL_QUERY_BUFFER
#define GL_QUERY_BUFFER 0x9192
#endif
#ifndef GL_STREAM_READ
#define GL_STREAM_READ 0x88E1
#endif

typedef void ( APIENTRY *nxGenQueriesFn )( GLsizei, GLuint * );
typedef void ( APIENTRY *nxQueryCounterFn )( GLuint, GLenum );
typedef void ( APIENTRY *nxGetQueryObjectui64vFn )( GLuint, GLenum, GLuint64 * );
typedef void ( APIENTRY *nxGenBuffersFn )( GLsizei, GLuint * );
typedef void ( APIENTRY *nxBindBufferFn )( GLenum, GLuint );
typedef void ( APIENTRY *nxBufferDataFn )( GLenum, ptrdiff_t, const void *, GLenum );
typedef void ( APIENTRY *nxGetBufferSubDataFn )( GLenum, ptrdiff_t, ptrdiff_t, void * );
typedef void ( APIENTRY *nxGetInteger64vFn )( GLenum, GLint64 * );

static const char *nxRegionNames[NX_GPU_REGIONS] = {
	"pre", "clear", "sky", "opaque", "alpha", "fog", "blend", "post", "2d"
};

typedef struct {
	int  count;
	u8   region[NX_TL_MARKS];
	u64  cpuNs[NX_TL_MARKS];     // when the CPU sent each mark (its own clock)
	int  frame;
	u64  cpuAtSwap;              // after the swap: the CPU clock, and
	s64  gpuAtSwap;              // the GPU's (glGetInteger64v GL_TIMESTAMP); 0 unknown
} nxTlFrame_t;

// The GPU clock's rate against the CPU's, kept across GL contexts. kit5: on the
// console the GPU's timestamps (and GL_TIME_ELAPSED) run at 0.614 of real time,
// so a frame's 33.3 ms showed as 20.5 (span and gap) and the GPU's time looked
// 1.6 times shorter than it was. Over many frames the GPU starts frames exactly
// as often as the CPU does, so their frame periods give the rate.
static struct {
	int    frame;                // the last frame counted, its first mark on
	u64    gpu0, cpu0;           // both clocks
	double gpu, cpu;             // sums of frame periods, ns on each clock
} nxTlRate = { -100 };

static struct {
	void *context;
	qboolean ok;
	nxGenQueriesFn gen;
	nxQueryCounterFn counter;
	nxGetQueryObjectui64vFn getui64;
	nxGenBuffersFn genBuffers;
	nxBindBufferFn bindBuffer;
	nxBufferDataFn bufferData;
	nxGetBufferSubDataFn getBufferSubData;
	nxGetInteger64vFn getInteger64v;
	GLuint ids[NX_TL_RING][NX_TL_MARKS];
	GLuint buffers[NX_TL_RING];
	nxTlFrame_t frames[NX_TL_RING];
	int frame;               // frame counter of our own
	int current;             // ring slot being filled, -1 none
	int region;              // the region the last mark opened
	u64 lastEnd;             // GPU time of the last collected frame's end
	// sums since the last [perf] line, in ns
	double span, gap, latency, regions[NX_GPU_REGIONS];
	int counted, gaps, latencies;
	int clockKnown;
} nxTl = { .current = -1 };

static cvar_t *nx_gpuTimeline;

static u64 NX_CpuNs( void )
{
	return armTicksToNs( armGetSystemTick() );
}

static qboolean NX_TlInit( void )
{
	void *context = SDL_GL_GetCurrentContext();
	int i;

	if ( !nx_gpuTimeline ) {
		nx_gpuTimeline = Cvar_Get( "nx_gpuTimeline", "1", 0 );
	}
	if ( !nx_gpuTimeline->integer || !context ) {
		return qfalse;
	}
	if ( context == nxTl.context ) {
		return nxTl.ok;
	}
	memset( &nxTl, 0, sizeof( nxTl ) );
	nxTl.context = context;
	nxTl.current = -1;
	nxTl.gen = (nxGenQueriesFn)SDL_GL_GetProcAddress( "glGenQueries" );
	nxTl.counter = (nxQueryCounterFn)SDL_GL_GetProcAddress( "glQueryCounter" );
	nxTl.getui64 = (nxGetQueryObjectui64vFn)SDL_GL_GetProcAddress( "glGetQueryObjectui64v" );
	nxTl.genBuffers = (nxGenBuffersFn)SDL_GL_GetProcAddress( "glGenBuffers" );
	nxTl.bindBuffer = (nxBindBufferFn)SDL_GL_GetProcAddress( "glBindBuffer" );
	nxTl.bufferData = (nxBufferDataFn)SDL_GL_GetProcAddress( "glBufferData" );
	nxTl.getBufferSubData = (nxGetBufferSubDataFn)SDL_GL_GetProcAddress( "glGetBufferSubData" );
	nxTl.getInteger64v = (nxGetInteger64vFn)SDL_GL_GetProcAddress( "glGetInteger64v" );
	nxTl.ok = nxTl.gen && nxTl.counter && nxTl.getui64 && nxTl.genBuffers && nxTl.bindBuffer &&
		nxTl.bufferData && nxTl.getBufferSubData && SDL_GL_ExtensionSupported( "GL_ARB_query_buffer_object" );
	if ( nxTl.ok ) {
		nxTl.gen( NX_TL_RING * NX_TL_MARKS, &nxTl.ids[0][0] );
		nxTl.genBuffers( NX_TL_RING, nxTl.buffers );
		for ( i = 0; i < NX_TL_RING; i++ ) {
			nxTl.bindBuffer( GL_QUERY_BUFFER, nxTl.buffers[i] );
			nxTl.bufferData( GL_QUERY_BUFFER, NX_TL_MARKS * sizeof( GLuint64 ), NULL, GL_STREAM_READ );
			nxTl.frames[i].frame = -100;
		}
		nxTl.bindBuffer( GL_QUERY_BUFFER, 0 );
	}
	NX_LogPrintf( "[RTC] GPU timeline %s\n", nxTl.ok ? "on (timestamps through query buffers)" : "not available" );
	return nxTl.ok;
}

// A timestamp when the GPU gets here; what follows belongs to `region`.
void NX_GpuMark( int region )
{
	nxTlFrame_t *f;
	int k;

	if ( nxTl.current < 0 || !nxTl.ok || SDL_GL_GetCurrentContext() != nxTl.context ) {
		return;
	}
	if ( region == nxTl.region && region != NX_GPU_END ) {
		return;
	}
	f = &nxTl.frames[nxTl.current];
	if ( f->count >= NX_TL_MARKS - 1 && region != NX_GPU_END ) {
		return;   // keep the last slot for the end
	}
	k = f->count++;
	nxTl.counter( nxTl.ids[nxTl.current][k], GL_TIMESTAMP );
	nxTl.bindBuffer( GL_QUERY_BUFFER, nxTl.buffers[nxTl.current] );
	nxTl.getui64( nxTl.ids[nxTl.current][k], GL_QUERY_RESULT, (GLuint64 *)(uintptr_t)( k * sizeof( GLuint64 ) ) );
	nxTl.bindBuffer( GL_QUERY_BUFFER, 0 );
	f->region[k] = (u8)region;
	f->cpuNs[k] = NX_CpuNs();
	nxTl.region = region;
}

// A slot about to be reused: the frame NX_TL_RING frames ago, whose timestamps
// are long written. Reading a newer one waits for the GPU (Mesa copies the
// buffer behind everything queued): a frame or two back was not enough.
static void NX_TlCollect( int slot )
{
	nxTlFrame_t *f = &nxTl.frames[slot];
	GLuint64 t[NX_TL_MARKS];
	int k;

	if ( f->count < 2 || f->frame != nxTl.frame - NX_TL_RING ) {
		return;
	}
	nxTl.bindBuffer( GL_QUERY_BUFFER, nxTl.buffers[slot] );
	nxTl.getBufferSubData( GL_QUERY_BUFFER, 0, f->count * sizeof( GLuint64 ), t );
	nxTl.bindBuffer( GL_QUERY_BUFFER, 0 );
	if ( !t[0] || t[f->count - 1] < t[0] ) {
		return;   // no timestamps here (the emulator gives 0)
	}
	if ( f->frame == nxTlRate.frame + 1 && t[0] > nxTlRate.gpu0 && f->cpuNs[0] > nxTlRate.cpu0 &&
		 f->cpuNs[0] - nxTlRate.cpu0 < 200000000ULL ) {
		nxTlRate.gpu += (double)( t[0] - nxTlRate.gpu0 );
		nxTlRate.cpu += (double)( f->cpuNs[0] - nxTlRate.cpu0 );
	}
	nxTlRate.frame = f->frame;
	nxTlRate.gpu0 = t[0];
	nxTlRate.cpu0 = f->cpuNs[0];
	nxTl.span += (double)( t[f->count - 1] - t[0] );
	for ( k = 0; k + 1 < f->count; k++ ) {
		if ( f->region[k] < NX_GPU_REGIONS && t[k + 1] >= t[k] ) {
			nxTl.regions[f->region[k]] += (double)( t[k + 1] - t[k] );
		}
	}
	if ( nxTl.lastEnd && t[0] > nxTl.lastEnd ) {
		nxTl.gap += (double)( t[0] - nxTl.lastEnd );
		nxTl.gaps++;
	}
	nxTl.lastEnd = t[f->count - 1];
	if ( f->gpuAtSwap > 0 && nxTlRate.cpu > 2e9 ) {
		// From the CPU sending the frame's first mark to the GPU reaching it:
		// how long before the swap the GPU got there, on the CPU's clock.
		double lat = (double)( f->cpuAtSwap - f->cpuNs[0] ) -
			( (double)f->gpuAtSwap - (double)t[0] ) * NX_GpuClockScale();
		if ( lat > 0 && lat < 1e9 ) {
			nxTl.latency += lat;
			nxTl.latencies++;
		}
	}
	nxTl.counted++;
	f->count = 0;
}

// The start of a frame's GPU work (the first render commands).
void NX_GpuTimeFrameStart( void )
{
	nxTlFrame_t *f;

	if ( nxTl.current >= 0 || !NX_TlInit() ) {
		return;
	}
	nxTl.current = nxTl.frame % NX_TL_RING;
	NX_TlCollect( nxTl.current );
	f = &nxTl.frames[nxTl.current];
	f->count = 0;
	f->frame = nxTl.frame;
	f->cpuAtSwap = 0;
	f->gpuAtSwap = 0;
	nxTl.region = -1;
	NX_GpuMark( NX_GPU_PRE );
}

// Before the swap: the end mark. After it (NX_GpuTimeFrameEnd): the clocks.
void NX_GpuTimeBeforeSwap( void )
{
	if ( nxTl.current >= 0 ) {
		NX_GpuMark( NX_GPU_END );
	}
}

void NX_GpuTimeFrameEnd( void )
{
	nxTlFrame_t *f;
	GLint64 gpuNow = 0;
	u64 cpuNow;

	if ( nxTl.current < 0 ) {
		return;
	}
	f = &nxTl.frames[nxTl.current];
	if ( nxTl.getInteger64v ) {
		cpuNow = NX_CpuNs();
		nxTl.getInteger64v( GL_TIMESTAMP, &gpuNow );
		if ( gpuNow > 0 ) {
			f->cpuAtSwap = cpuNow;
			f->gpuAtSwap = gpuNow;
			nxTl.clockKnown = 1;
		}
	}
	nxTl.current = -1;
	nxTl.frame++;
}

// Real time per GPU clock unit: 1 until two seconds of frames have been seen.
float NX_GpuClockScale( void )
{
	return nxTlRate.cpu > 2e9 && nxTlRate.gpu > 0 ? (float)( nxTlRate.cpu / nxTlRate.gpu ) : 1.0f;
}

// Averages per frame since the last call, for the [perf] line; resets them.
// In real ms: the GPU's times are scaled by NX_GpuClockScale ("clock").
void NX_GpuTimeText( char *out, int size )
{
	double ms = NX_GpuClockScale() / 1e6;
	int i, len;

	if ( !nxTl.counted ) {
		Com_sprintf( out, size, "gpu timeline -" );
		return;
	}
	len = Com_sprintf( out, size, "gpu span %.2f gap %.2f latency %s clock %s |",
		nxTl.span / nxTl.counted * ms, nxTl.gaps ? nxTl.gap / nxTl.gaps * ms : 0.0,
		nxTl.latencies ? va( "%.2f", nxTl.latency / nxTl.latencies / 1e6 ) : "?",
		nxTlRate.cpu > 2e9 ? va( "x%.3f", NX_GpuClockScale() ) : "?" );
	for ( i = 0; i < NX_GPU_REGIONS && len < size - 16; i++ ) {
		len += Com_sprintf( out + len, size - len, " %s %.2f", nxRegionNames[i], nxTl.regions[i] / nxTl.counted * ms );
	}
	nxTl.span = nxTl.gap = nxTl.latency = 0;
	memset( nxTl.regions, 0, sizeof( nxTl.regions ) );
	nxTl.counted = nxTl.gaps = nxTl.latencies = 0;
}

// The region for a shader's sort (tr_local.h's shaderSort_t), for tr_backend.c.
int NX_GpuRegionForSort( float sort )
{
	if ( sort <= 2 ) {          // SS_PORTAL, SS_ENVIRONMENT
		return NX_GPU_SKY;
	}
	if ( sort <= 3 ) {          // SS_OPAQUE
		return NX_GPU_OPAQUE;
	}
	if ( sort <= 6 ) {          // SS_DECAL, SS_SEE_THROUGH, SS_BANNER
		return NX_GPU_ALPHA;
	}
	if ( sort <= 8 ) {          // SS_FOG, SS_UNDERWATER
		return NX_GPU_FOG;
	}
	return NX_GPU_BLEND;        // SS_BLEND0 and after
}
