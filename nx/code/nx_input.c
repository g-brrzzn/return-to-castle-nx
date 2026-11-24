/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_input.c -- the default controls for a Switch controller.
//
// The game's own default.cfg binds only keyboard and mouse. On the first run
// (cvar nx_inputDefaults below NX_INPUT_DEFAULTS_VERSION) this binds the
// controller and turns on analog sticks; the cvar and the binds are saved in
// wolfconfig.cfg, so anything the player changes afterwards stays.
// Raise NX_INPUT_DEFAULTS_VERSION to apply a new layout once more.

#include "../../SP/code/qcommon/q_shared.h"
#include "../../SP/code/qcommon/qcommon.h"

#include "nx_local.h"

// 2: look speed and menu cursor much slower (console test kit1: far too fast).
#define NX_INPUT_DEFAULTS_VERSION 2

static const char *nxDefaultBinds[][2] = {
	// Triggers and shoulders
	{ "PAD0_RIGHTTRIGGER",     "+attack" },     // ZR
	{ "PAD0_LEFTTRIGGER",      "+zoom" },       // ZL: binoculars, scopes
	{ "PAD0_RIGHTSHOULDER",    "weapnext" },    // R
	{ "PAD0_LEFTSHOULDER",     "weapalt" },     // L: alternate fire mode
	// Face buttons (SDL names them by label: Nintendo A is on the right)
	{ "PAD0_B",                "+moveup" },     // jump
	{ "PAD0_A",                "+activate" },   // use
	{ "PAD0_Y",                "+reload" },
	{ "PAD0_X",                "+kick" },
	// Sticks. With in_joystickUseAnalog 1, sdl_input.c turns a stick into an
	// axis only when its direction keys are bound to these movement commands.
	{ "PAD0_LEFTSTICK_UP",     "+forward" },
	{ "PAD0_LEFTSTICK_DOWN",   "+back" },
	{ "PAD0_LEFTSTICK_LEFT",   "+moveleft" },
	{ "PAD0_LEFTSTICK_RIGHT",  "+moveright" },
	{ "PAD0_RIGHTSTICK_UP",    "+lookup" },
	{ "PAD0_RIGHTSTICK_DOWN",  "+lookdown" },
	{ "PAD0_RIGHTSTICK_LEFT",  "+left" },
	{ "PAD0_RIGHTSTICK_RIGHT", "+right" },
	{ "PAD0_LEFTSTICK_CLICK",  "+sprint" },
	{ "PAD0_RIGHTSTICK_CLICK", "+movedown" },   // crouch
	// D-pad
	{ "PAD0_DPAD_UP",          "weapprev" },
	{ "PAD0_DPAD_DOWN",        "+useitem" },
	{ "PAD0_DPAD_LEFT",        "+leanleft" },
	{ "PAD0_DPAD_RIGHT",       "+leanright" },
	// + and -
	{ "PAD0_START",            "togglemenu" },
	{ "PAD0_BACK",             "notebook" },
};

void NX_InputDefaults( void )
{
	cvar_t *version = Cvar_Get( "nx_inputDefaults", "0", CVAR_ARCHIVE );
	int i;

	if ( version->integer >= NX_INPUT_DEFAULTS_VERSION ) {
		return;
	}

	for ( i = 0; i < ARRAY_LEN( nxDefaultBinds ); i++ ) {
		Cbuf_AddText( va( "bind %s \"%s\"\n", nxDefaultBinds[i][0], nxDefaultBinds[i][1] ) );
	}

	// Sticks as axes: left moves, right looks (the binds above, j_*_axis).
	// The look speed at full tilt is j_yaw * 32767 degrees a second: the
	// engine's 0.022 is ~720/s. ~200/s across and ~140/s up and down, with the
	// response curve in nx_uipad.c (nx_stickCurve) for fine aim near the centre.
	Cbuf_AddText( "seta in_joystickUseAnalog 1\n" );
	Cbuf_AddText( "seta j_yaw -0.006\n" );
	Cbuf_AddText( "seta j_pitch 0.0042\n" );
	Cbuf_AddText( "seta nx_stickCurve 2\n" );
	Cbuf_AddText( "seta nx_uiCursorSpeed 250\n" );
	Cbuf_AddText( "in_restart\n" );

	Cvar_Set( "nx_inputDefaults", va( "%d", NX_INPUT_DEFAULTS_VERSION ) );
	NX_LogPrintf( "[RTC] controller defaults applied (version %d)\n", NX_INPUT_DEFAULTS_VERSION );
}
