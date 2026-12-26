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
//     that never acts on its own: with the sticks still nothing moves);
//   - above 0.5, when a new enemy comes into the cone while a stick moves, a
//     short quick pull onto him (the snap: up to ~90 % of the way in 150 ms
//     at 1), again only while a stick moves.
// Up to 0.5 the strength scales friction and pull as in v1.2.0; above it both
// grow faster (friction to 75 %, the pull to 12 a second and a wider reach at
// 1), so the top of the slider is clearly stronger.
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

#define NX_AIM_STALE_MS 150     // a target older than this is ignored (no cgame frame: menus, loads)
#define NX_AIM_SNAP_MS  150     // how long the snap lasts after a new enemy comes into the cone

// How far above 0.5 the slider is, 0 to 1.
static float NX_AimHigh( void )
{
	float high = ( nx_aimAssistStrength - 0.5f ) * 2.0f;

	return high > 0.0f ? ( high < 1.0f ? high : 1.0f ) : 0.0f;
}

// The most the turning slows, on the target: 0.6 x strength up to 0.5 (0.3
// there, as v1.2.0), then on to 0.75 at 1.
static float NX_AimFriction( void )
{
	float low = nx_aimAssistStrength < 0.5f ? nx_aimAssistStrength : 0.5f;

	return 0.6f * low + 0.45f * NX_AimHigh();
}

// The share of the error turned per second while a stick moves: 5 x strength
// up to 0.5 (2.5 there, as v1.2.0), then on to 12 at 1.
static float NX_AimPullRate( void )
{
	float low = nx_aimAssistStrength < 0.5f ? nx_aimAssistStrength : 0.5f;

	return 5.0f * low + 9.5f * NX_AimHigh();
}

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
	scale = 1.0f - NX_AimFriction() * ( 1.0f - err / cone );
	*yaw *= scale;
	*pitch *= scale;
	NX_AimLog( "friction", yawErr, pitchErr, cone, scale );
}

// Pull: while a stick moves, turns viewangles toward the target. msec: this frame.
void NX_AimAssistPull( float *viewangles, int msec, qboolean sticksMoving )
{
	static int lastEntity = -1, snapUntil;
	float yawErr, pitchErr, cone, err, share, reach, snap;
	int now = Sys_Milliseconds();

	if ( !NX_AimError( &yawErr, &pitchErr, &cone ) ) {
		lastEntity = -1;
		return;
	}
	err = sqrt( yawErr * yawErr + pitchErr * pitchErr );

	// A new enemy in the cone while the player aims: the snap starts.
	if ( nx_aimTarget.entity != lastEntity && sticksMoving && err < cone ) {
		lastEntity = nx_aimTarget.entity;
		snapUntil = NX_AimHigh() > 0.0f ? now + NX_AIM_SNAP_MS : 0;
	}
	if ( !sticksMoving || msec <= 0 ) {
		return;
	}
	reach = cone * ( 1.5f + 0.5f * NX_AimHigh() );
	if ( err >= reach || err < 0.05f ) {
		return;
	}
	share = NX_AimPullRate() * msec * 0.001f;
	if ( now < snapUntil ) {
		// 25 % of what is left per 60 Hz frame at 1, 12.5 % at 0.75.
		snap = 0.25f * NX_AimHigh() * msec / 16.67f;
		if ( snap > share ) {
			share = snap;
		}
	}
	if ( share > 0.3f ) {
		share = 0.3f;
	}
	viewangles[YAW] += yawErr * share;
	viewangles[PITCH] += pitchErr * share * 0.5f;   // less up and down: the head is a small target
	NX_AimLog( "pull", yawErr, pitchErr, cone, share );
}
