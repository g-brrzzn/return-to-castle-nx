/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_rumble.c -- controller vibration (HD Rumble through SDL's Switch driver,
// SDL_GameControllerRumble -> hidSendVibrationValues).
//
// The cgame asks for a pulse (NX_Rumble: low and high motor 0-1, duration):
//   - the player's own shots, by weapon (cg_weapons.c CG_FireWeapon; the
//     mounted MG42 too);
//   - damage taken, by how much (cg_playerstate.c CG_DamageFeedback);
//   - explosions near the player, fading out by 1024 units (cg_weapons.c
//     CG_MissileHitWall).
// A pulse asked while one runs keeps the stronger of the two. Nothing while
// a menu is open; one that opens stops the motors.
//
// Cvars: nx_rumble 0 off to 1, 0.5 by default (archived; the Controls page's
// Misc tab, "Vibration"): 0.5 plays the pulses as written, 1 twice as strong.
// nx_rumbleLog 1: a [RTC-RUMBLE] line per pulse asked.
// UNVERIFIED: the strengths have only run in the emulator, which shows the
// calls, not how they feel.

#include <SDL.h>

#include "../../SP/code/client/client.h"

#include "nx_local.h"

static cvar_t *nx_rumble, *nx_rumbleLog;
static SDL_GameController *nxRumblePad;
static int nxRumbleUntil;
static float nxRumbleLow, nxRumbleHigh;

static SDL_GameController *NX_RumblePad( void )
{
	// SDL counts references: this handle is independent of sdl_input.c's.
	if ( nxRumblePad && !SDL_GameControllerGetAttached( nxRumblePad ) ) {
		SDL_GameControllerClose( nxRumblePad );
		nxRumblePad = NULL;
	}
	if ( !nxRumblePad && SDL_WasInit( SDL_INIT_GAMECONTROLLER ) && SDL_NumJoysticks() > 0 && SDL_IsGameController( 0 ) ) {
		nxRumblePad = SDL_GameControllerOpen( 0 );
	}
	return nxRumblePad;
}

static Uint16 NX_RumbleAmp( float v )
{
	if ( v <= 0.0f ) {
		return 0;
	}
	return v >= 1.0f ? 0xFFFF : (Uint16)( v * 65535.0f );
}

void NX_RumbleFrame( void )
{
	if ( !nx_rumble ) {
		nx_rumble = Cvar_Get( "nx_rumble", "0.5", CVAR_ARCHIVE );
		Cvar_CheckRange( nx_rumble, 0, 1, qfalse );
		nx_rumbleLog = Cvar_Get( "nx_rumbleLog", "0", 0 );
	}
	// A menu opened while the motors run: stop them.
	if ( nxRumbleUntil && ( Key_GetCatcher() & KEYCATCH_UI ) ) {
		if ( NX_RumblePad() ) {
			SDL_GameControllerRumble( nxRumblePad, 0, 0, 0 );
		}
		nxRumbleUntil = 0;
	}
	if ( nxRumbleUntil && Sys_Milliseconds() >= nxRumbleUntil ) {
		nxRumbleUntil = 0;
	}
}

// A pulse: low and high motor 0-1 (before nx_rumble), for ms.
void NX_Rumble( float low, float high, int ms )
{
	float scale;
	int now, left, rc;

	NX_RumbleFrame();
	scale = nx_rumble->value * 2.0f;
	if ( scale <= 0.0f || ms <= 0 || ( Key_GetCatcher() & KEYCATCH_UI ) ) {
		return;
	}
	low *= scale;
	high *= scale;
	now = Sys_Milliseconds();
	left = nxRumbleUntil - now;
	if ( nxRumbleUntil && left > 0 ) {
		// One still running: keep the stronger of the two, the longer end.
		if ( low < nxRumbleLow && high < nxRumbleHigh ) {
			if ( nx_rumbleLog->integer ) {
				NX_LogPrintf( "[RTC-RUMBLE] low %.2f high %.2f %d ms: weaker than the one running\n", low, high, ms );
			}
			return;
		}
		if ( low < nxRumbleLow ) {
			low = nxRumbleLow;
		}
		if ( high < nxRumbleHigh ) {
			high = nxRumbleHigh;
		}
		if ( ms < left ) {
			ms = left;
		}
	}
	nxRumbleLow = low;
	nxRumbleHigh = high;
	nxRumbleUntil = now + ms;
	rc = NX_RumblePad() ? SDL_GameControllerRumble( nxRumblePad, NX_RumbleAmp( low ), NX_RumbleAmp( high ), ms ) : -2;
	if ( nx_rumbleLog->integer ) {
		NX_LogPrintf( "[RTC-RUMBLE] low %.2f high %.2f %d ms (nx_rumble %.2f) -> %d%s%s\n", low, high, ms,
			nx_rumble->value, rc, rc == -1 ? ": " : "", rc == -1 ? SDL_GetError() : "" );
	}
}
