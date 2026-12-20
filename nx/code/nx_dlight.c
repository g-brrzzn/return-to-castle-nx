/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_dlight.c -- the dynamic lights' vertex loop, four vertices at a time.
//
// Each dynamic light touching a batch is drawn as one more pass, and for it
// the renderer works out every vertex of the batch on the CPU
// (tr_shade.c, ProjectDlightTexture_scalar): the light texture's coordinates,
// which edges of it the vertex is past (to drop unlit triangles) and the
// colour from the height. In dam at its start that loop was 4.3 % of the main
// thread's time and its lrintf calls 0.5 % more (kit15, handheld), with the
// frame 1.5 ms short of 60 fps docked. This is the same loop in NEON:
// the same operations in the same order, with multiplies and adds kept apart
// as the engine's are (-ffast-math lets GCC fuse them here, and fused the
// texture coordinates differed in the last bit in a third of the vertices), lrintf as vcvtnq (round to nearest, ties
// to even, as lrintf in the default mode), the byte cast as a narrow that
// keeps the low bits. Escape1 and dam in the emulator, 47 million vertices
// checked with nx_dlightNeon 2: no difference.
//
// Escape1 at its start in kit15 spent 2.1-4.4 % there too. A fresh home's
// first-run preset turns dynamic lights off (r_dynamiclight 0); the console
// sessions ran with them on.
//
// Only for r_dlightBacks 1 (the default): with 0 the engine's loop runs, as
// back-facing vertices carry the previous vertex's colour there.
//
// nx_dlightNeon: 1 (default) this loop; 0 the engine's; 2 both, the engine's
// result kept, and the differences counted ([RTC-DLIGHT] every 10 s).

#include <arm_neon.h>
#include <math.h>
#include <string.h>

#include "../../SP/code/qcommon/q_shared.h"
#include "../../SP/code/qcommon/qcommon.h"

#include "nx_local.h"

#define NX_DLIGHT_MAX 4000   // SHADER_MAX_VERTEXES in tr_local.h

static cvar_t *nx_dlightNeon;

// Mode 2: this loop's output, compared with the engine's afterwards.
static float         checkTc[NX_DLIGHT_MAX][2];
static unsigned char checkColors[NX_DLIGHT_MAX][4];
static unsigned char checkClip[NX_DLIGHT_MAX];
static int           checkCount;
static int           checkLast;
static unsigned int  checkVerts, checkTcDiff, checkColorDiff, checkClipDiff;
static float         checkTcMax;

__attribute__(( optimize( "fp-contract=off" ) ))
static void NX_DlightNeon( int n, const float ( *xyz )[4], const float origin[3], float radius, float scale,
	const float floatColor[3], float *texCoords, unsigned char *colors, unsigned char *clipBits )
{
	const float32x4_t ox = vdupq_n_f32( origin[0] );
	const float32x4_t oy = vdupq_n_f32( origin[1] );
	const float32x4_t oz = vdupq_n_f32( origin[2] );
	const float32x4_t sc = vdupq_n_f32( scale );
	const float32x4_t rad = vdupq_n_f32( radius );
	const float32x4_t nrad = vdupq_n_f32( -radius );
	const float32x4_t halfRad = vdupq_n_f32( radius * 0.5f );
	const float32x4_t half = vdupq_n_f32( 0.5f );
	const float32x4_t zero = vdupq_n_f32( 0.0f );
	const float32x4_t one = vdupq_n_f32( 1.0f );
	const float32x4_t two = vdupq_n_f32( 2.0f );
	const float32x4_t cr = vdupq_n_f32( floatColor[0] );
	const float32x4_t cg = vdupq_n_f32( floatColor[1] );
	const float32x4_t cb = vdupq_n_f32( floatColor[2] );
	const uint32x4_t bit1 = vdupq_n_u32( 1 ), bit2 = vdupq_n_u32( 2 ), bit4 = vdupq_n_u32( 4 );
	const uint32x4_t bit8 = vdupq_n_u32( 8 ), bit16 = vdupq_n_u32( 16 ), bit32 = vdupq_n_u32( 32 );
	const uint32x4_t byteMask = vdupq_n_u32( 0xff );
	const uint32x4_t alpha = vdupq_n_u32( 0xff000000u );
	int i;

	for ( i = 0; i + 4 <= n; i += 4 ) {
		float32x4x4_t v = vld4q_f32( xyz[i] );
		float32x4_t dx = vsubq_f32( ox, v.val[0] );
		float32x4_t dy = vsubq_f32( oy, v.val[1] );
		float32x4_t dz = vsubq_f32( oz, v.val[2] );
		float32x4x2_t tc;
		float32x4_t adz, mod, ramp;
		uint32x4_t clip, above, below, out, near;
		uint32x4_t r, g, b, rgba;
		uint16x4_t clip16;
		uint8x8_t clip8;

		tc.val[0] = vaddq_f32( half, vmulq_f32( dx, sc ) );
		tc.val[1] = vaddq_f32( half, vmulq_f32( dy, sc ) );
		vst2q_f32( texCoords + i * 2, tc );

		clip = vandq_u32( vcltq_f32( tc.val[0], zero ), bit1 );
		clip = vorrq_u32( clip, vandq_u32( vcgtq_f32( tc.val[0], one ), bit2 ) );
		clip = vorrq_u32( clip, vandq_u32( vcltq_f32( tc.val[1], zero ), bit4 ) );
		clip = vorrq_u32( clip, vandq_u32( vcgtq_f32( tc.val[1], one ), bit8 ) );
		above = vcgtq_f32( dz, rad );
		below = vcltq_f32( dz, nrad );
		clip = vorrq_u32( clip, vandq_u32( above, bit16 ) );
		clip = vorrq_u32( clip, vandq_u32( below, bit32 ) );
		clip16 = vmovn_u32( clip );
		clip8 = vmovn_u16( vcombine_u16( clip16, clip16 ) );
		vst1_lane_u32( (uint32_t *)( clipBits + i ), vreinterpret_u32_u8( clip8 ), 0 );

		// modulate: 0 above or below the light's reach, 1 within half of it,
		// 2 * (radius - |dz|) * scale between.
		adz = vabsq_f32( dz );
		ramp = vmulq_f32( vmulq_f32( two, vsubq_f32( rad, adz ) ), sc );
		near = vcltq_f32( adz, halfRad );
		mod = vbslq_f32( near, one, ramp );
		out = vorrq_u32( above, below );
		mod = vbslq_f32( out, zero, mod );

		r = vandq_u32( vreinterpretq_u32_s32( vcvtnq_s32_f32( vmulq_f32( cr, mod ) ) ), byteMask );
		g = vandq_u32( vreinterpretq_u32_s32( vcvtnq_s32_f32( vmulq_f32( cg, mod ) ) ), byteMask );
		b = vandq_u32( vreinterpretq_u32_s32( vcvtnq_s32_f32( vmulq_f32( cb, mod ) ) ), byteMask );
		rgba = vorrq_u32( vorrq_u32( r, vshlq_n_u32( g, 8 ) ), vorrq_u32( vshlq_n_u32( b, 16 ), alpha ) );
		vst1q_u8( colors + i * 4, vreinterpretq_u8_u32( rgba ) );
	}

	for ( ; i < n; i++ ) {
		float dist[3], modulate;
		int clip = 0;

		dist[0] = origin[0] - xyz[i][0];
		dist[1] = origin[1] - xyz[i][1];
		dist[2] = origin[2] - xyz[i][2];
		texCoords[i * 2] = 0.5f + dist[0] * scale;
		texCoords[i * 2 + 1] = 0.5f + dist[1] * scale;
		if ( texCoords[i * 2] < 0.0f ) {
			clip |= 1;
		} else if ( texCoords[i * 2] > 1.0f ) {
			clip |= 2;
		}
		if ( texCoords[i * 2 + 1] < 0.0f ) {
			clip |= 4;
		} else if ( texCoords[i * 2 + 1] > 1.0f ) {
			clip |= 8;
		}
		if ( dist[2] > radius ) {
			clip |= 16;
			modulate = 0.0f;
		} else if ( dist[2] < -radius ) {
			clip |= 32;
			modulate = 0.0f;
		} else {
			float adz = fabsf( dist[2] );
			modulate = adz < radius * 0.5f ? 1.0f : 2.0f * ( radius - adz ) * scale;
		}
		clipBits[i] = clip;
		colors[i * 4] = lrintf( floatColor[0] * modulate );
		colors[i * 4 + 1] = lrintf( floatColor[1] * modulate );
		colors[i * 4 + 2] = lrintf( floatColor[2] * modulate );
		colors[i * 4 + 3] = 255;
	}
}

// qtrue if it filled the arrays (the engine's loop is skipped).
int NX_DlightVerts( int numVertexes, const float ( *xyz )[4], const float origin[3], float radius, float scale,
	const float floatColor[3], int dlightBacks, float *texCoords, unsigned char *colors, unsigned char *clipBits )
{
	if ( !nx_dlightNeon ) {
		nx_dlightNeon = Cvar_Get( "nx_dlightNeon", "1", CVAR_ARCHIVE );
	}
	checkCount = 0;
	if ( !nx_dlightNeon->integer || !dlightBacks || numVertexes <= 0 || numVertexes > NX_DLIGHT_MAX ) {
		return qfalse;
	}
	if ( nx_dlightNeon->integer == 2 ) {
		NX_DlightNeon( numVertexes, xyz, origin, radius, scale, floatColor, checkTc[0], checkColors[0], checkClip );
		checkCount = numVertexes;
		return qfalse;
	}
	NX_DlightNeon( numVertexes, xyz, origin, radius, scale, floatColor, texCoords, colors, clipBits );
	return qtrue;
}

// Mode 2, after the engine's loop: counts where the two differ.
void NX_DlightCheck( const float *texCoords, const unsigned char *colors, const unsigned char *clipBits )
{
	int i, now, k;

	if ( !checkCount ) {
		return;
	}
	for ( i = 0; i < checkCount; i++ ) {
		for ( k = 0; k < 2; k++ ) {
			float d = fabsf( texCoords[i * 2 + k] - checkTc[i][k] );
			if ( d != 0.0f ) {
				checkTcDiff++;
				if ( d > checkTcMax ) {
					checkTcMax = d;
				}
			}
		}
		if ( memcmp( colors + i * 4, checkColors[i], 4 ) ) {
			checkColorDiff++;
		}
		if ( clipBits[i] != checkClip[i] ) {
			checkClipDiff++;
		}
	}
	checkVerts += checkCount;
	checkCount = 0;

	now = Sys_Milliseconds();
	if ( now - checkLast >= 10000 ) {
		checkLast = now;
		NX_LogPrintf( "[RTC-DLIGHT] check: %u vertices, texture coordinates differ in %u (largest %g), "
			"colours in %u, clip bits in %u\n", checkVerts, checkTcDiff, checkTcMax, checkColorDiff, checkClipDiff );
	}
}
