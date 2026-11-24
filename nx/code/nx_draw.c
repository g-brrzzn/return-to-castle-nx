/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_draw.c -- the renderer's draws, cheaper for Mesa.
//
// The renderer draws every batch with glDrawElements from arrays in its own
// memory (tr_shade.c, R_DrawElements). Mesa then reads all the indices once
// more to find the lowest and highest vertex they use, so it knows what to
// copy (vbo_get_minmax_indices: ~12% of the back end's CPU work in the
// emulator benchmark). The renderer knows the range already: its vertex
// arrays hold tess.numVertexes vertices. glDrawRangeElements says so.
//
// nx_drawRange: 1 (default) glDrawRangeElements; 0 the engine's glDrawElements.

#include <switch.h>
#include <SDL.h>
#include <SDL_opengl.h>

#include "../../SP/code/qcommon/q_shared.h"
#include "../../SP/code/qcommon/qcommon.h"

#include "nx_local.h"

typedef void ( APIENTRY *nxDrawRangeElementsFn )( GLenum, GLuint, GLuint, GLsizei, GLenum, const void * );

// qtrue if it drew; qfalse: draw the engine's way.
int NX_DrawRange( int numIndexes, unsigned int indexType, const void *indexes, int numVertexes )
{
	static cvar_t *nx_drawRange;
	static void *context;
	static nxDrawRangeElementsFn drawRange;
	void *current;

	if ( !nx_drawRange ) {
		nx_drawRange = Cvar_Get( "nx_drawRange", "1", CVAR_ARCHIVE );
	}
	if ( !nx_drawRange->integer || numVertexes <= 0 ) {
		return qfalse;
	}
	current = SDL_GL_GetCurrentContext();
	if ( current != context ) {
		context = current;
		drawRange = (nxDrawRangeElementsFn)SDL_GL_GetProcAddress( "glDrawRangeElements" );
	}
	if ( !drawRange ) {
		return qfalse;
	}
	drawRange( GL_TRIANGLES, 0, numVertexes - 1, numIndexes, indexType, indexes );
	return qtrue;
}
