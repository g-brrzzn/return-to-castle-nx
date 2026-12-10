/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_uipad.c -- playing the game's menus with a controller.
//
// RTCW's menus are made for a mouse: buttons react to the cursor and a click
// (the pregame screen before every map is one big example). While a menu has
// the input (KEYCATCH_UI):
//   - the d-pad and the left stick move the focus from item to item (arrow
//     keys, repeated while held), by the items' place on the screen
//     (nx_uiPadSpatial); the cursor is hidden and follows the focused
//     item (nx_uiPadFocus, SP/code/ui/ui_shared.c), left and right change a
//     slider or a choice;
//   - the right stick moves the cursor, which shows again;
//   - A clicks (mouse1) where the focus or the cursor is, B and + go back
//     (escape).
// During an in-game camera cutscene the engine ignores every key except
// escape, space and enter (cl_keys.c), so A, B and + send enter there: it
// skips the cutscene, as on PC.
// nx/platform.mk links with --wrap=Com_QueueEvent, so every input event the
// engine queues passes through here first. Outside menus nothing changes.
// The cvar nx_uiPad (1 by default) turns this off.

#include <SDL.h>

#include "../../SP/code/qcommon/q_shared.h"
#include "../../SP/code/qcommon/qcommon.h"
#include "../../SP/code/client/client.h"

#include "nx_local.h"

void __real_Com_QueueEvent( int time, sysEventType_t type, int value, int value2, int ptrLength, void *ptr );

static cvar_t *nx_uiPad;
static cvar_t *nx_uiCursorSpeed;

// 1 while the controller moves the menu focus (read by the UI module).
int nx_uiPadFocus = 1;

// 1 while the Controls page waits for the button to bind (set by the UI
// module): buttons then reach it as themselves, + cancels.
int nx_uiBindPending;

// The arrow a held d-pad direction or left stick repeats, and when.
static int nxRepeatKey, nxRepeatSource, nxRepeatNext;
#define NX_REPEAT_FIRST 380   // ms before the first repeat
#define NX_REPEAT_EVERY 120

static void NX_SendKey( int key )
{
	int t = Sys_Milliseconds();
	__real_Com_QueueEvent( t, SE_KEY, key, qtrue, 0, NULL );
	__real_Com_QueueEvent( t, SE_KEY, key, qfalse, 0, NULL );
}

// What a pad key turned into when it went down, so the key-up matches it
// even if the menu closed in between (a stuck mouse1 would mean +attack).
static int nxMappedDown[MAX_KEYS];

// Stick directions held as keys (pad scripts send these; a stick only does
// in digital mode). They move the cursor like a real stick at full tilt.
static qboolean nxStickKeyHeld[MAX_KEYS];
static qboolean nxTriggerHeld[2];   // ZL, ZR

static qboolean NX_UiActive( void )
{
	return nx_uiPad && nx_uiPad->integer && ( Key_GetCatcher() & KEYCATCH_UI );
}

// Keys for a camera cutscene: anything that skips it.
static int NX_CameraKeyFor( int key )
{
	switch ( key ) {
	case K_PAD0_A:
	case K_PAD0_B:
	case K_PAD0_START:
		return K_ENTER;
	default:
		return 0;
	}
}

static int NX_UiKeyFor( int key )
{
	switch ( key ) {
	case K_PAD0_A:          return K_MOUSE1;
	case K_PAD0_B:          return K_ESCAPE;
	case K_PAD0_START:      return K_ESCAPE;
	case K_PAD0_DPAD_UP:    return K_UPARROW;
	case K_PAD0_DPAD_DOWN:  return K_DOWNARROW;
	case K_PAD0_DPAD_LEFT:  return K_LEFTARROW;
	case K_PAD0_DPAD_RIGHT: return K_RIGHTARROW;
	default:                return 0;
	}
}

static qboolean NX_IsStickKey( int key )
{
	return key >= K_PAD0_LEFTSTICK_LEFT && key <= K_PAD0_RIGHTSTICK_DOWN;
}

// Look axes through a power curve (nx_stickCurve, 2 by default): half tilt
// turns at a quarter of the speed, for fine aim; full tilt is unchanged.
static int NX_StickCurve( int axis, int v )
{
	static cvar_t *curve, *yawAxis, *pitchAxis;
	float f;

	if ( !curve ) {
		curve = Cvar_Get( "nx_stickCurve", "2", CVAR_ARCHIVE );
		yawAxis = Cvar_Get( "j_yaw_axis", "2", CVAR_ARCHIVE );
		pitchAxis = Cvar_Get( "j_pitch_axis", "3", CVAR_ARCHIVE );
	}
	if ( curve->value <= 1.0f || ( axis != yawAxis->integer && axis != pitchAxis->integer ) ) {
		return v;
	}
	f = powf( fabs( v ) / 32767.0f, curve->value ) * 32767.0f;
	return v < 0 ? -(int)f : (int)f;
}

void __wrap_Com_QueueEvent( int time, sysEventType_t type, int value, int value2, int ptrLength, void *ptr )
{
	if ( type == SE_JOYSTICK_AXIS ) {
		value2 = NX_StickCurve( value, value2 );
	}
	if ( type == SE_MOUSE ) {
		nx_uiPadFocus = 0;   // the cursor moved (right stick, a test script): show it
	}

	if ( type == SE_KEY && value > 0 && value < MAX_KEYS ) {
		int key = value;

		if ( NX_IsStickKey( key ) ) {
			nxStickKeyHeld[key] = value2 ? qtrue : qfalse;
		}
		if ( key == K_PAD0_LEFTTRIGGER || key == K_PAD0_RIGHTTRIGGER ) {
			nxTriggerHeld[key == K_PAD0_RIGHTTRIGGER] = value2 ? qtrue : qfalse;
		}

		// A tester's mark in the log: hold ZL + ZR and click the left stick
		// (recomp-playbook guide 05). The click itself still reaches the game.
		if ( value2 && key == K_PAD0_LEFTSTICK_CLICK && nxTriggerHeld[0] && nxTriggerHeld[1] ) {
			static int marks;
			NX_LogPrintf( "[RTC-MARK] %d at %d ms, map %s\n", ++marks, Sys_Milliseconds(),
				Cvar_VariableString( "mapname" ) );
			NX_SysLogMemory( "mark" );
			NX_LogFlush();
		}

		if ( value2 ) {
			int mapped = 0;

			if ( NX_UiActive() && nx_uiBindPending ) {
				mapped = key == K_PAD0_START ? K_ESCAPE : 0;
			} else if ( NX_UiActive() ) {
				mapped = NX_UiKeyFor( key );
			} else if ( cl.cameraMode && !( Key_GetCatcher() & KEYCATCH_CONSOLE ) && nx_uiPad && nx_uiPad->integer ) {
				mapped = NX_CameraKeyFor( key );
			}

			nxMappedDown[key] = mapped;
			Com_DPrintf( "[RTC-UIPAD] key %d down, catcher 0x%x, %s\n", key, Key_GetCatcher(),
				mapped ? va( "menu key %d", mapped ) : "not mapped" );
			if ( mapped ) {
				if ( mapped == K_UPARROW || mapped == K_DOWNARROW || mapped == K_LEFTARROW || mapped == K_RIGHTARROW ) {
					// The d-pad moves the focus: the cursor hides, the arrow repeats while held.
					nx_uiPadFocus = 1;
					nxRepeatKey = mapped;
					nxRepeatSource = key;
					nxRepeatNext = Sys_Milliseconds() + NX_REPEAT_FIRST;
				}
				__real_Com_QueueEvent( time, SE_KEY, mapped, qtrue, 0, NULL );
				return;
			}
		} else if ( nxMappedDown[key] ) {
			int mapped = nxMappedDown[key];

			if ( nxRepeatSource == key ) {
				nxRepeatKey = 0;
				nxRepeatSource = 0;
			}
			nxMappedDown[key] = 0;
			__real_Com_QueueEvent( time, SE_KEY, mapped, qfalse, 0, NULL );
			return;
		}
	}

	__real_Com_QueueEvent( time, type, value, value2, ptrLength, ptr );
}

// -1..1 with a dead zone, from a real stick or held direction keys.
static float NX_StickAxis( SDL_GameController *pad, SDL_GameControllerAxis axis, int negKey, int posKey )
{
	float v = 0.0f;

	if ( pad ) {
		v = SDL_GameControllerGetAxis( pad, axis ) / 32767.0f;
		if ( fabs( v ) < 0.2f ) {
			v = 0.0f;
		} else {
			v = ( v > 0 ? v - 0.2f : v + 0.2f ) / 0.8f;
		}
	}
	if ( nxStickKeyHeld[negKey] ) {
		v = -1.0f;
	}
	if ( nxStickKeyHeld[posKey] ) {
		v = 1.0f;
	}
	return v;
}

// Called once per frame (nx_frame.c): moves the menu cursor.
void NX_UiPadFrame( int msec )
{
	static SDL_GameController *pad;
	static float carryX, carryY;
	float x, y, speed;
	int dx, dy;

	if ( !nx_uiPad ) {
		nx_uiPad = Cvar_Get( "nx_uiPad", "1", CVAR_ARCHIVE );
		nx_uiCursorSpeed = Cvar_Get( "nx_uiCursorSpeed", "250", CVAR_ARCHIVE );   // menu units (640 wide) per second
		Cvar_Get( "nx_uiPadSpatial", "1", CVAR_ARCHIVE );   // the d-pad by place on screen (ui_shared.c)
		Cvar_Get( "nx_readbackWide", "0", 0 );   // nx_readback.c
	}

	if ( !NX_UiActive() ) {
		carryX = carryY = 0.0f;
		nxRepeatKey = 0;
		nxRepeatSource = 0;
		return;
	}

	// SDL counts references, so this handle is independent of sdl_input.c's.
	if ( pad && !SDL_GameControllerGetAttached( pad ) ) {
		SDL_GameControllerClose( pad );
		pad = NULL;
	}
	if ( !pad && SDL_WasInit( SDL_INIT_GAMECONTROLLER ) && SDL_NumJoysticks() > 0 && SDL_IsGameController( 0 ) ) {
		pad = SDL_GameControllerOpen( 0 );
		if ( pad ) {
			static qboolean logged;
			if ( !logged ) {
				char *mapping = SDL_GameControllerMapping( pad );
				logged = qtrue;
				NX_LogPrintf( "[RTC] controller mapping: %s\n", mapping ? mapping : "(none)" );
				SDL_free( mapping );
			}
		}
	}

	// The left stick moves the focus like the d-pad: an arrow when it leaves
	// the centre, repeated while it is held over.
	{
		float lx = NX_StickAxis( pad, SDL_CONTROLLER_AXIS_LEFTX, K_PAD0_LEFTSTICK_LEFT, K_PAD0_LEFTSTICK_RIGHT );
		float ly = NX_StickAxis( pad, SDL_CONTROLLER_AXIS_LEFTY, K_PAD0_LEFTSTICK_UP, K_PAD0_LEFTSTICK_DOWN );
		int stickKey = 0;
		int now = Sys_Milliseconds();

		if ( fabs( ly ) >= 0.6f && fabs( ly ) >= fabs( lx ) ) {
			stickKey = ly < 0 ? K_UPARROW : K_DOWNARROW;
		} else if ( fabs( lx ) >= 0.6f ) {
			stickKey = lx < 0 ? K_LEFTARROW : K_RIGHTARROW;
		}
		if ( stickKey && !( nxRepeatSource == -1 && nxRepeatKey == stickKey ) && nxRepeatSource <= 0 ) {
			nx_uiPadFocus = 1;
			NX_SendKey( stickKey );
			nxRepeatKey = stickKey;
			nxRepeatSource = -1;   // the left stick
			nxRepeatNext = now + NX_REPEAT_FIRST;
		} else if ( !stickKey && nxRepeatSource == -1 ) {
			nxRepeatKey = 0;
			nxRepeatSource = 0;
		}
		if ( nxRepeatKey && now >= nxRepeatNext ) {
			NX_SendKey( nxRepeatKey );
			nxRepeatNext = now + NX_REPEAT_EVERY;
		}
	}

	x = NX_StickAxis( pad, SDL_CONTROLLER_AXIS_RIGHTX, K_PAD0_RIGHTSTICK_LEFT, K_PAD0_RIGHTSTICK_RIGHT );
	y = NX_StickAxis( pad, SDL_CONTROLLER_AXIS_RIGHTY, K_PAD0_RIGHTSTICK_UP, K_PAD0_RIGHTSTICK_DOWN );
	if ( x == 0.0f && y == 0.0f ) {
		carryX = carryY = 0.0f;
		return;
	}

	speed = nx_uiCursorSpeed->value * msec / 1000.0f;
	carryX += x * fabs( x ) * speed;    // squared: fine control near the centre
	carryY += y * fabs( y ) * speed;
	dx = (int)carryX;
	dy = (int)carryY;
	carryX -= dx;
	carryY -= dy;

	if ( dx || dy ) {
		Com_DPrintf( "[RTC-UIPAD] cursor %+d %+d\n", dx, dy );
		Com_QueueEvent( Sys_Milliseconds(), SE_MOUSE, dx, dy, 0, NULL );
	}
}
