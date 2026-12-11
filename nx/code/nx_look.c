/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_look.c -- the look speed and invert options of the sticks.
//
// Cvars (archived), on the Controls page's Misc tab (ui_shared.c NX_UiReuseItems):
//   nx_lookSpeed   0.25-2, 1 by default: multiplies the turning of the right
//                  stick (j_yaw, j_pitch; analog) and of the turn buttons
//                  (cl_yawspeed, cl_pitchspeed; a stick in digital mode)
//   nx_lookInvert  1: up and down swapped
// CL_JoystickMove and CL_AdjustAngles (cl_input.c) apply them. The gyro has
// its own signs (nx_gyro.c).

#include "../../SP/code/client/client.h"

#include "nx_local.h"

static cvar_t *nx_lookSpeed, *nx_lookInvert;

void NX_LookFrame( void )
{
	if ( !nx_lookSpeed ) {
		nx_lookSpeed = Cvar_Get( "nx_lookSpeed", "1", CVAR_ARCHIVE );
		Cvar_CheckRange( nx_lookSpeed, 0.25f, 2.0f, qfalse );
		nx_lookInvert = Cvar_Get( "nx_lookInvert", "0", CVAR_ARCHIVE );
	}
}

float NX_LookSpeed( void )
{
	NX_LookFrame();
	return nx_lookSpeed->value;
}

float NX_LookPitchSign( void )
{
	NX_LookFrame();
	return nx_lookInvert->integer ? -1.0f : 1.0f;
}
