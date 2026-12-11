/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_aimassist.c -- aim assist for the sticks.
//
// Every frame the cgame (CG_NX_AimScan, cg_view.c) picks the living enemy
// nearest the crosshair (the point of his body nearest its line), in sight
// and inside a small cone around it (wider when the enemy is close), and
// writes it to nx_aimTarget. CL_JoystickMove
// (cl_input.c) then:
//   - slows the right stick's turning while the crosshair is in that cone,
//     the more the closer to the enemy (friction: easier to stop on him);
//   - while either stick moves, turns the view a little toward him (a pull
//     that never acts on its own: with the sticks still nothing moves).
// Enemies: AI characters not on the player's team and not neutral (the
// entity's teamNum is the AI's team). The gyro and the menus are untouched.
//
// Cvar (archived): nx_aimAssist 0 off to 1 the most, 0.5 by default. The
// Controls page's Misc tab has it as a slider (in place of the mouse's
// sensitivity, ui_shared.c NX_UiReuseItems). nx_aimAssistLog 1: [RTC-AIM]
// lines, every 0.5 s at most, with what the scan saw and what was applied.
// For tests, "aicast spawn ai_soldier" (a game command, with cheats) puts a
// soldier 96 units ahead, on the crosshair (nx/test/aimassist).

#include "../../SP/code/client/client.h"

#include "nx_local.h"
#include "nx_aimassist.h"

nxAimTarget_t nx_aimTarget;
float nx_aimAssistStrength;

static cvar_t *nx_aimAssist, *nx_aimAssistLog;

#define NX_AIM_FRICTION 0.6f    // the most the turning slows, at full strength on the target
#define NX_AIM_PULL     5.0f    // the share of the error turned per second, at full strength
#define NX_AIM_STALE_MS 150     // a target older than this is ignored (no cgame frame: menus, loads)

void NX_AimAssistFrame( void )
{
	if ( !nx_aimAssist ) {
		nx_aimAssist = Cvar_Get( "nx_aimAssist", "0.5", CVAR_ARCHIVE );
		Cvar_CheckRange( nx_aimAssist, 0, 1, qfalse );
		nx_aimAssistLog = Cvar_Get( "nx_aimAssistLog", "0", 0 );
	}
	nx_aimAssistStrength = nx_aimAssist->value;

	// What the cgame sees, every 0.5 s while it runs (nx_aimAssistLog 1).
	if ( nx_aimAssistLog->integer && Sys_Milliseconds() - nx_aimTarget.time < NX_AIM_STALE_MS ) {
		static int next;
		int now = Sys_Milliseconds();
		if ( now >= next ) {
			next = now + 500;
			NX_LogPrintf( "[RTC-AIM] scan: %d characters, %d enemies, nearest %.1f deg, %d near the crosshair, target %d\n",
				nx_aimTarget.players, nx_aimTarget.enemies, nx_aimTarget.nearest, nx_aimTarget.inCone,
				nx_aimTarget.valid ? nx_aimTarget.entity : -1 );
		}
	}
}

// The angles (yaw, pitch) from the view to the target, in degrees, and its cone.
static qboolean NX_AimError( float *yawErr, float *pitchErr, float *cone )
{
	vec3_t dir, want;
	float yaw, pitch;

	if ( nx_aimAssistStrength <= 0.0f || !nx_aimTarget.valid ||
		 Sys_Milliseconds() - nx_aimTarget.time > NX_AIM_STALE_MS ||
		 Key_GetCatcher() || cl.cameraMode || clc.state != CA_ACTIVE ) {
		return qfalse;
	}
	VectorSubtract( nx_aimTarget.aim, nx_aimTarget.eye, dir );
	vectoangles( dir, want );
	// What the game will look at: the client's angles plus the server's delta.
	yaw = cl.viewangles[YAW] + SHORT2ANGLE( cl.snap.ps.delta_angles[YAW] );
	pitch = cl.viewangles[PITCH] + SHORT2ANGLE( cl.snap.ps.delta_angles[PITCH] );
	*yawErr = AngleSubtract( want[YAW], yaw );
	*pitchErr = AngleSubtract( want[PITCH], pitch );
	*cone = nx_aimTarget.cone;
	return qtrue;
}

static void NX_AimLog( const char *what, float yawErr, float pitchErr, float cone, float applied )
{
	static int next[2];   // friction, pull
	int now, kind = what[0] == 'p';

	if ( !nx_aimAssistLog || !nx_aimAssistLog->integer ) {
		return;
	}
	now = Sys_Milliseconds();
	if ( now < next[kind] ) {
		return;
	}
	next[kind] = now + 500;
	NX_LogPrintf( "[RTC-AIM] %s entity %d err %.2f %.2f cone %.2f %s %.3f strength %.2f\n", what,
		nx_aimTarget.entity, yawErr, pitchErr, cone, what[0] == 'f' ? "scale" : "turn", applied,
		nx_aimAssistStrength );
}

// Friction: scales the right stick's turning speeds (yaw, pitch) near a target.
void NX_AimAssistLook( float *yaw, float *pitch )
{
	float yawErr, pitchErr, cone, err, scale;

	if ( ( *yaw == 0.0f && *pitch == 0.0f ) || !NX_AimError( &yawErr, &pitchErr, &cone ) ) {
		return;
	}
	err = sqrt( yawErr * yawErr + pitchErr * pitchErr );
	if ( err >= cone ) {
		return;
	}
	scale = 1.0f - nx_aimAssistStrength * NX_AIM_FRICTION * ( 1.0f - err / cone );
	*yaw *= scale;
	*pitch *= scale;
	NX_AimLog( "friction", yawErr, pitchErr, cone, scale );
}

// Pull: while a stick moves, turns viewangles toward the target. msec: this frame.
void NX_AimAssistPull( float *viewangles, int msec, qboolean sticksMoving )
{
	float yawErr, pitchErr, cone, err, share;

	if ( !sticksMoving || msec <= 0 || !NX_AimError( &yawErr, &pitchErr, &cone ) ) {
		return;
	}
	err = sqrt( yawErr * yawErr + pitchErr * pitchErr );
	if ( err >= cone * 1.5f || err < 0.05f ) {
		return;
	}
	share = nx_aimAssistStrength * NX_AIM_PULL * msec * 0.001f;
	if ( share > 0.3f ) {
		share = 0.3f;
	}
	viewangles[YAW] += yawErr * share;
	viewangles[PITCH] += pitchErr * share * 0.5f;   // less up and down: the head is a small target
	NX_AimLog( "pull", yawErr, pitchErr, cone, share );
}
