/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_readback.c -- whole-frame screenshots in the Ryubing emulator.
//
// Ryubing 1.3.3 (OpenGL backend) returns only width/4 pixels of each row on
// glReadPixels: a 1280-wide screenshot has picture up to column 319. With the
// cvar nx_readbackWide 1 (off by default; the emulator tests set it), the
// frame is blitted into the left quarter of a target four times as wide,
// that whole target is read, and the left quarter of each row is kept. On the
// console the result is the same as a direct read.
// From recomp-playbook tools/gl_readback_wide.c (MIT, same author).

#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include <SDL_opengl.h>

#include "../../SP/code/qcommon/q_shared.h"
#include "../../SP/code/qcommon/qcommon.h"

#include "nx_local.h"

#ifndef GL_READ_FRAMEBUFFER
#define GL_READ_FRAMEBUFFER         0x8CA8
#define GL_DRAW_FRAMEBUFFER         0x8CA9
#define GL_FRAMEBUFFER              0x8D40
#define GL_COLOR_ATTACHMENT0        0x8CE0
#define GL_READ_FRAMEBUFFER_BINDING 0x8CAA
#define GL_DRAW_FRAMEBUFFER_BINDING 0x8CA6
#endif

typedef void ( APIENTRY *nxGenFn )( GLsizei, GLuint * );
typedef void ( APIENTRY *nxBindFbFn )( GLenum, GLuint );
typedef void ( APIENTRY *nxFbTexFn )( GLenum, GLenum, GLenum, GLuint, GLint );
typedef void ( APIENTRY *nxBlitFn )( GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum );
typedef void ( APIENTRY *nxBindTexFn )( GLenum, GLuint );
typedef void ( APIENTRY *nxTexImageFn )( GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void * );
typedef void ( APIENTRY *nxTexParamFn )( GLenum, GLenum, GLint );
typedef void ( APIENTRY *nxReadFn )( GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void * );
typedef void ( APIENTRY *nxStoreFn )( GLenum, GLint );
typedef void ( APIENTRY *nxGetIntFn )( GLenum, GLint * );

static struct {
	qboolean loaded;
	nxGenFn genFramebuffers, genTextures;
	nxBindFbFn bindFramebuffer;
	nxFbTexFn framebufferTexture2D;
	nxBlitFn blitFramebuffer;
	nxBindTexFn bindTexture;
	nxTexImageFn texImage2D;
	nxTexParamFn texParameteri;
	nxReadFn readPixels;
	nxStoreFn pixelStorei;
	nxGetIntFn getIntegerv;
} gl;

static qboolean NX_LoadGL( void )
{
	if ( gl.loaded ) {
		return gl.blitFramebuffer != NULL;
	}
	gl.loaded = qtrue;
	gl.genFramebuffers = (nxGenFn)SDL_GL_GetProcAddress( "glGenFramebuffers" );
	gl.genTextures = (nxGenFn)SDL_GL_GetProcAddress( "glGenTextures" );
	gl.bindFramebuffer = (nxBindFbFn)SDL_GL_GetProcAddress( "glBindFramebuffer" );
	gl.framebufferTexture2D = (nxFbTexFn)SDL_GL_GetProcAddress( "glFramebufferTexture2D" );
	gl.blitFramebuffer = (nxBlitFn)SDL_GL_GetProcAddress( "glBlitFramebuffer" );
	gl.bindTexture = (nxBindTexFn)SDL_GL_GetProcAddress( "glBindTexture" );
	gl.texImage2D = (nxTexImageFn)SDL_GL_GetProcAddress( "glTexImage2D" );
	gl.texParameteri = (nxTexParamFn)SDL_GL_GetProcAddress( "glTexParameteri" );
	gl.readPixels = (nxReadFn)SDL_GL_GetProcAddress( "glReadPixels" );
	gl.pixelStorei = (nxStoreFn)SDL_GL_GetProcAddress( "glPixelStorei" );
	gl.getIntegerv = (nxGetIntFn)SDL_GL_GetProcAddress( "glGetIntegerv" );

	if ( !gl.genFramebuffers || !gl.genTextures || !gl.bindFramebuffer || !gl.framebufferTexture2D ||
		 !gl.blitFramebuffer || !gl.bindTexture || !gl.texImage2D || !gl.texParameteri ||
		 !gl.readPixels || !gl.pixelStorei || !gl.getIntegerv ) {
		NX_LogPrintf( "[RTC] nx_readbackWide: GL framebuffer functions missing, using direct reads\n" );
		gl.blitFramebuffer = NULL;
		return qfalse;
	}
	return qtrue;
}

/*
==================
NX_ReadPixelsWide

Fills dst like glReadPixels( x, y, width, height, GL_RGB, GL_UNSIGNED_BYTE )
with rows padded to `rowBytes`. Returns qfalse when nx_readbackWide is off or
not possible, and the caller reads directly. Leaves the texture and
framebuffer bindings as they were (the renderer caches its texture binding).
==================
*/
qboolean NX_ReadPixelsWide( int x, int y, int width, int height, int rowBytes, byte *dst )
{
	static GLuint fbo, tex;
	static int wideW, wideH;
	static byte *wide;
	GLint oldTex, oldRead, oldDraw, oldPack;
	int row, col;

	if ( !Cvar_VariableIntegerValue( "nx_readbackWide" ) || !NX_LoadGL() ) {
		return qfalse;
	}

	gl.getIntegerv( GL_TEXTURE_BINDING_2D, &oldTex );
	gl.getIntegerv( GL_READ_FRAMEBUFFER_BINDING, &oldRead );
	gl.getIntegerv( GL_DRAW_FRAMEBUFFER_BINDING, &oldDraw );
	gl.getIntegerv( GL_PACK_ALIGNMENT, &oldPack );

	if ( wideW != 4 * width || wideH != height ) {
		if ( !fbo ) {
			gl.genFramebuffers( 1, &fbo );
			gl.genTextures( 1, &tex );
		}
		wideW = 4 * width;
		wideH = height;
		gl.bindTexture( GL_TEXTURE_2D, tex );
		gl.texImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, wideW, wideH, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL );
		gl.texParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST );
		gl.texParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST );
		gl.bindFramebuffer( GL_FRAMEBUFFER, fbo );
		gl.framebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0 );
		free( wide );
		wide = malloc( (size_t)wideW * wideH * 4 );
	}
	if ( !wide ) {
		wideW = wideH = 0;
		return qfalse;
	}

	gl.bindFramebuffer( GL_READ_FRAMEBUFFER, oldRead );
	gl.bindFramebuffer( GL_DRAW_FRAMEBUFFER, fbo );
	gl.blitFramebuffer( x, y, x + width, y + height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST );
	gl.bindFramebuffer( GL_READ_FRAMEBUFFER, fbo );
	gl.pixelStorei( GL_PACK_ALIGNMENT, 1 );
	gl.readPixels( 0, 0, wideW, wideH, GL_RGBA, GL_UNSIGNED_BYTE, wide );

	// Left quarter of each wide RGBA row -> RGB rows of the caller's pitch.
	for ( row = 0; row < height; row++ ) {
		const byte *src = wide + (size_t)row * wideW * 4;
		byte *out = dst + (size_t)row * rowBytes;

		for ( col = 0; col < width; col++ ) {
			out[col * 3 + 0] = src[col * 4 + 0];
			out[col * 3 + 1] = src[col * 4 + 1];
			out[col * 3 + 2] = src[col * 4 + 2];
		}
	}

	gl.pixelStorei( GL_PACK_ALIGNMENT, oldPack );
	gl.bindFramebuffer( GL_READ_FRAMEBUFFER, oldRead );
	gl.bindFramebuffer( GL_DRAW_FRAMEBUFFER, oldDraw );
	gl.bindTexture( GL_TEXTURE_2D, oldTex );
	return qtrue;
}
