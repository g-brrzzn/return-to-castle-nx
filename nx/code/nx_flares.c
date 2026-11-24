/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_flares.c -- light flares (coronas) without stopping for the GPU.
//
// To know whether a flare is hidden, the renderer reads one depth value under
// it with glReadPixels (tr_flares.c, RB_TestFlare). That read waits for the
// GPU to finish everything sent so far, so the CPU and the GPU take turns
// instead of working at the same time: the frame costs CPU + GPU. The profiler
// found the main thread waiting there (nvFenceWait under RB_TestFlare), and
// found too what does not help on the Switch's Mesa 20.1:
//   - a pixel buffer for the depth read: Mesa reads depth as float through the
//     CPU (st_MapRenderbuffer), which waits all the same;
//   - reading an occlusion query's result: nvc0 keeps all queries in one
//     buffer, so waiting for an old one waits for the newest, and its
//     "available" check never says yes.
//
// What is left, chosen by nx_flareAsync:
//   0  the engine's own depth read (waits for the GPU)
//   1  (default) an occlusion query whose result the GPU itself writes into a
//      buffer of its own (GL_ARB_query_buffer_object), one buffer per frame of
//      a ring of 3; the CPU reads the buffer of 2 frames ago, which the GPU is
//      long done with. tr_flares.c draws the query's point: one invisible
//      point where the flare is, 24 units nearer the eye (the engine's own
//      tolerance), which passes the depth test where the engine's test would
//      find the flare visible. A flare appears or hides 2 frames (33 ms) late,
//      under its fade.
//   2  the same query, its result read directly (to compare: waits on nvc0)
//   3  no depth test at all: a corona's visibility is the line of sight cgame
//      already traces for it (the flare's flags); other flares always pass
//
// The [perf] line counts probes, results used, results late and flares with
// no result of 2 frames ago (new ones).

#include <string.h>
#include <switch.h>
#include <SDL.h>
#include <SDL_opengl.h>

#include "../../SP/code/qcommon/q_shared.h"
#include "../../SP/code/qcommon/qcommon.h"

#include "nx_local.h"

#define NX_FLARES   256   // MAX_FLARES in tr_flares.c
#define NX_RING     3

#ifndef GL_SAMPLES_PASSED
#define GL_SAMPLES_PASSED 0x8914
#endif
#ifndef GL_QUERY_RESULT_AVAILABLE
#define GL_QUERY_RESULT_AVAILABLE 0x8867
#define GL_QUERY_RESULT 0x8866
#endif
#ifndef GL_QUERY_BUFFER
#define GL_QUERY_BUFFER 0x9192
#endif
#ifndef GL_STREAM_READ
#define GL_STREAM_READ 0x88E1
#endif

typedef void ( APIENTRY *nxGenQueriesFn )( GLsizei, GLuint * );
typedef void ( APIENTRY *nxBeginQueryFn )( GLenum, GLuint );
typedef void ( APIENTRY *nxEndQueryFn )( GLenum );
typedef void ( APIENTRY *nxGetQueryObjectuivFn )( GLuint, GLenum, GLuint * );
typedef void ( APIENTRY *nxGenBuffersFn )( GLsizei, GLuint * );
typedef void ( APIENTRY *nxBindBufferFn )( GLenum, GLuint );
typedef void ( APIENTRY *nxBufferDataFn )( GLenum, ptrdiff_t, const void *, GLenum );
typedef void ( APIENTRY *nxGetBufferSubDataFn )( GLenum, ptrdiff_t, ptrdiff_t, void * );

static struct {
	void *context;
	qboolean ok, bufferOk;
	nxGenQueriesFn gen;
	nxBeginQueryFn begin;
	nxEndQueryFn end;
	nxGetQueryObjectuivFn get;
	nxGenBuffersFn genBuffers;
	nxBindBufferFn bindBuffer;
	nxBufferDataFn bufferData;
	nxGetBufferSubDataFn getBufferSubData;
	GLuint ids[NX_RING][NX_FLARES];
	int frame[NX_RING][NX_FLARES];   // when each query was issued, -1 never
	GLuint buffers[NX_RING];         // mode 1: the results, written by the GPU
	GLuint samples[NX_FLARES];       // mode 1: the buffer of 2 frames ago, on the CPU
	int samplesFrame;                // the frame those are from
	int lastFrame;                   // the frame NX_FlareResult last saw
	unsigned int results, notReady, probes, missing;   // since the last [perf] line
} nxFl;

static cvar_t *nx_flareAsync;

static qboolean NX_FlareInit( void )
{
	void *context = SDL_GL_GetCurrentContext();
	int i;

	if ( !context ) {
		return qfalse;
	}
	if ( context == nxFl.context ) {
		return nxFl.ok;
	}

	// A new GL context (start, vid_restart): the old names are gone.
	memset( &nxFl, 0, sizeof( nxFl ) );
	nxFl.context = context;
	nxFl.samplesFrame = nxFl.lastFrame = -100;
	nxFl.gen = (nxGenQueriesFn)SDL_GL_GetProcAddress( "glGenQueries" );
	nxFl.begin = (nxBeginQueryFn)SDL_GL_GetProcAddress( "glBeginQuery" );
	nxFl.end = (nxEndQueryFn)SDL_GL_GetProcAddress( "glEndQuery" );
	nxFl.get = (nxGetQueryObjectuivFn)SDL_GL_GetProcAddress( "glGetQueryObjectuiv" );
	nxFl.genBuffers = (nxGenBuffersFn)SDL_GL_GetProcAddress( "glGenBuffers" );
	nxFl.bindBuffer = (nxBindBufferFn)SDL_GL_GetProcAddress( "glBindBuffer" );
	nxFl.bufferData = (nxBufferDataFn)SDL_GL_GetProcAddress( "glBufferData" );
	nxFl.getBufferSubData = (nxGetBufferSubDataFn)SDL_GL_GetProcAddress( "glGetBufferSubData" );
	nxFl.ok = nxFl.gen && nxFl.begin && nxFl.end && nxFl.get;
	nxFl.bufferOk = nxFl.ok && nxFl.genBuffers && nxFl.bindBuffer && nxFl.bufferData && nxFl.getBufferSubData &&
		SDL_GL_ExtensionSupported( "GL_ARB_query_buffer_object" );
	if ( nxFl.ok ) {
		nxFl.gen( NX_RING * NX_FLARES, &nxFl.ids[0][0] );
		memset( nxFl.frame, 0xff, sizeof( nxFl.frame ) );
	}
	if ( nxFl.bufferOk ) {
		nxFl.genBuffers( NX_RING, nxFl.buffers );
		for ( i = 0; i < NX_RING; i++ ) {
			nxFl.bindBuffer( GL_QUERY_BUFFER, nxFl.buffers[i] );
			nxFl.bufferData( GL_QUERY_BUFFER, sizeof( nxFl.samples ), NULL, GL_STREAM_READ );
		}
		nxFl.bindBuffer( GL_QUERY_BUFFER, 0 );
	}
	NX_LogPrintf( "[RTC] flares: occlusion queries %s, query buffers %s (nx_flareAsync %d)\n",
		nxFl.ok ? "yes" : "no", nxFl.bufferOk ? "yes" : "no", nx_flareAsync ? nx_flareAsync->integer : -1 );
	return nxFl.ok;
}

/*
NX_FlareResult, from RB_TestFlare. Returns
  -1  not handled here: do the engine's read
   0  no result: keep the flare's last state
   1  *visible is the test of 2 frames ago (mode 3: the flare's own flags)
and sets *probe when tr_flares.c should draw this frame's query point.
*/
int NX_FlareResult( int index, int frame, int flags, int *visible, int *probe )
{
	GLuint available = 0, samples = 0;
	int mode, b;

	*probe = 0;
	if ( !nx_flareAsync ) {
		nx_flareAsync = Cvar_Get( "nx_flareAsync", "1", CVAR_ARCHIVE );
	}
	mode = nx_flareAsync->integer;
	if ( mode == 3 ) {
		*visible = flags & 1;
		nxFl.results++;
		return 1;
	}
	if ( mode < 1 || mode > 2 || index < 0 || index >= NX_FLARES || !NX_FlareInit() ) {
		return -1;
	}
	if ( mode == 1 && !nxFl.bufferOk ) {
		mode = 2;
	}
	*probe = 1;

	b = ( frame + 1 ) % NX_RING;   // the slot of frame - 2
	if ( mode == 1 && frame != nxFl.lastFrame ) {
		// First flare of a frame: bring the buffer of 2 frames ago to the CPU.
		// Its last GPU write was then, long done: no wait.
		nxFl.bindBuffer( GL_QUERY_BUFFER, nxFl.buffers[b] );
		nxFl.getBufferSubData( GL_QUERY_BUFFER, 0, sizeof( nxFl.samples ), nxFl.samples );
		nxFl.bindBuffer( GL_QUERY_BUFFER, 0 );
		nxFl.samplesFrame = frame - 2;
	}
	nxFl.lastFrame = frame;

	if ( nxFl.frame[b][index] != frame - 2 ) {
		nxFl.missing++;   // not tested 2 frames ago (new, or not every frame)
		return 0;
	}
	nxFl.frame[b][index] = -1;
	if ( mode == 1 ) {
		if ( nxFl.samplesFrame != frame - 2 ) {
			nxFl.notReady++;
			return 0;
		}
		samples = nxFl.samples[index];
	} else {
		nxFl.get( nxFl.ids[b][index], GL_QUERY_RESULT, &samples );
	}
	(void)available;
	nxFl.results++;
	*visible = samples > 0;
	return 1;
}

// Around the query point that tr_flares.c draws for this frame's test.
void NX_FlareProbeBegin( int index, int frame )
{
	int b = frame % NX_RING;

	nxFl.probes++;
	nxFl.begin( GL_SAMPLES_PASSED, nxFl.ids[b][index] );
	nxFl.frame[b][index] = frame;
}

void NX_FlareProbeEnd( int index, int frame )
{
	int b = frame % NX_RING;

	nxFl.end( GL_SAMPLES_PASSED );
	if ( nx_flareAsync->integer == 1 && nxFl.bufferOk ) {
		// The GPU writes the result into this frame's buffer when it has it.
		nxFl.bindBuffer( GL_QUERY_BUFFER, nxFl.buffers[b] );
		nxFl.get( nxFl.ids[b][index], GL_QUERY_RESULT, (GLuint *)(uintptr_t)( index * sizeof( GLuint ) ) );
		nxFl.bindBuffer( GL_QUERY_BUFFER, 0 );
	}
}

// For the [perf] line, since the last call.
void NX_FlareStats( unsigned int *probes, unsigned int *results, unsigned int *notReady, unsigned int *missing )
{
	*probes = nxFl.probes;
	*results = nxFl.results;
	*notReady = nxFl.notReady;
	*missing = nxFl.missing;
	nxFl.probes = nxFl.results = nxFl.notReady = nxFl.missing = 0;
}
