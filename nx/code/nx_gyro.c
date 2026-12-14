/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_gyro.c -- aiming by turning the controller.
//
// SDL's Switch driver does not expose motion sensors, so this reads libnx's
// six-axis sensor: a Pro Controller, the console in handheld mode, or the
// right Joy-Con of a pair, as player 1. The turn is added to the view angles
// while playing (not in menus or camera cutscenes).
//
// Axes (sensor angular velocity, in turns per second), settled by measurement:
//   X  tilt the screen forward or back (nodding)            -> look up/down
//   Y  bring one wrist in while the other goes out          -> turn left/right
//   Z  rotate the screen in its own plane (steering wheel)  -> added to the turn
// Both turning gestures work, so it does not matter how the controller is held.
//
// All the samples the sensor produced since the last frame are averaged,
// instead of reading one per frame; one sample per frame smears the motion.
//
// Cvars (all archived):
//   nx_gyro             0 off (default), 1 on
//   nx_gyroSensitivity  overall sensitivity, on the Misc page (1)
//   nx_gyroRoll         weight of the steering-wheel axis against the wrist
//                       axis; 0 uses the wrist gesture only (1.25)
//   nx_gyroPitch        weight of up/down against turning (1)
//   nx_gyroSign         -1 reverses the turn, nx_gyroPitchSign the pitch (1)
//   nx_gyroDrift        zero-drift mode: 0 loose (default), 1 standard, 2 tight
//   nx_gyroLog          1: a [RTC-GYRO] line with the averaged axes every 0.5 s

#include <switch.h>

#include "../../SP/code/client/client.h"

#include "nx_local.h"

static HidSixAxisSensorHandle nxFullKey, nxHandheld, nxJoyDual[2];
static qboolean nxGyroStarted;
static u64 nxGyroSeen;

static cvar_t *nx_gyro, *nx_gyroSensitivity, *nx_gyroRoll, *nx_gyroPitch;
static cvar_t *nx_gyroSign, *nx_gyroPitchSign, *nx_gyroDrift, *nx_gyroLog;

static void NX_GyroStart( void )
{
	int want, i;
	HidSixAxisSensorHandle *all[4] = { &nxFullKey, &nxHandheld, &nxJoyDual[0], &nxJoyDual[1] };

	nxGyroStarted = qtrue;

	hidGetSixAxisSensorHandles( &nxFullKey, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey );
	hidGetSixAxisSensorHandles( &nxHandheld, 1, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld );
	hidGetSixAxisSensorHandles( nxJoyDual, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual );

	// The console subtracts its own estimate of the gyro's zero point and
	// refreshes it whenever it thinks the controller is at rest. In the default
	// mode a slow, deliberate turn is absorbed into that estimate and cancelled.
	want = nx_gyroDrift->integer;
	if ( want < 0 ) want = 0;
	if ( want > 2 ) want = 2;

	for ( i = 0; i < 4; i++ ) {
		hidStartSixAxisSensor( *all[i] );
		hidSetGyroscopeZeroDriftMode( *all[i], (HidGyroscopeZeroDriftMode)want );
	}
	NX_LogPrintf( "[RTC-GYRO] six-axis sensors started, zero-drift mode %d\n", want );
}

// The sensor of the controller player 1 is using. A paired Pro Controller wins
// over the console's own sensor: with a Pro Controller on an undocked console
// both are present, and reading the console's would follow the wrong hands.
static HidSixAxisSensorHandle *NX_GyroPick( const char **name )
{
	const u32 pad = hidGetNpadStyleSet( HidNpadIdType_No1 );
	const u32 hh = hidGetNpadStyleSet( HidNpadIdType_Handheld );

	if ( pad & HidNpadStyleTag_NpadFullKey ) {
		*name = "pro";
		return &nxFullKey;
	}
	if ( hh & HidNpadStyleTag_NpadHandheld ) {
		*name = "handheld";
		return &nxHandheld;
	}
	if ( pad & HidNpadStyleTag_NpadJoyDual ) {
		*name = "joycon-right";
		return &nxJoyDual[1];
	}
	return NULL;
}

void NX_GyroFrame( int msec )
{
	static int logTime;
	HidSixAxisSensorState st[17];
	HidSixAxisSensorHandle *h;
	const char *source = "";
	float ax = 0, ay = 0, az = 0, turn, pitch, scale;
	u64 newest;
	size_t n, i;
	int fresh = 0;

	if ( !nx_gyro ) {
		nx_gyro = Cvar_Get( "nx_gyro", "0", CVAR_ARCHIVE );
		nx_gyroSensitivity = Cvar_Get( "nx_gyroSensitivity", "1", CVAR_ARCHIVE );
		nx_gyroRoll = Cvar_Get( "nx_gyroRoll", "1.25", CVAR_ARCHIVE );
		nx_gyroPitch = Cvar_Get( "nx_gyroPitch", "1", CVAR_ARCHIVE );
		nx_gyroSign = Cvar_Get( "nx_gyroSign", "1", CVAR_ARCHIVE );
		nx_gyroPitchSign = Cvar_Get( "nx_gyroPitchSign", "1", CVAR_ARCHIVE );
		nx_gyroDrift = Cvar_Get( "nx_gyroDrift", "0", CVAR_ARCHIVE );
		nx_gyroLog = Cvar_Get( "nx_gyroLog", "0", 0 );
	}

	if ( !nx_gyro->integer && !nx_gyroLog->integer ) {
		return;
	}
	if ( !nxGyroStarted ) {
		NX_GyroStart();
	}

	h = NX_GyroPick( &source );
	if ( !h ) {
		return;
	}
	n = hidGetSixAxisSensorStates( *h, st, 17 );
	if ( !n ) {
		return;
	}

	// Newest first. Only the samples not yet used count; with none, no turn.
	newest = nxGyroSeen;
	for ( i = 0; i < n; i++ ) {
		if ( st[i].sampling_number <= nxGyroSeen ) {
			continue;
		}
		if ( st[i].sampling_number > newest ) {
			newest = st[i].sampling_number;
		}
		ax += st[i].angular_velocity.x;
		ay += st[i].angular_velocity.y;
		az += st[i].angular_velocity.z;
		fresh++;
	}
	nxGyroSeen = newest;
	if ( !fresh ) {
		return;
	}
	ax /= fresh;
	ay /= fresh;
	az /= fresh;

	if ( nx_gyroLog->integer && Sys_Milliseconds() - logTime >= 500 ) {
		logTime = Sys_Milliseconds();
		NX_LogPrintf( "[RTC-GYRO] %s fresh %d av %.3f %.3f %.3f\n", source, fresh, ax, ay, az );
	}

	if ( !nx_gyro->integer || clc.state != CA_ACTIVE || cl.cameraMode || Key_GetCatcher() ) {
		return;
	}
	if ( msec > 100 ) {
		msec = 100;   // a hitch (loading, saving) must not become a spin
	}

	// Mean rate times the frame time is the rotation, in turns; 360 makes degrees.
	scale = 360.0f * nx_gyroSensitivity->value * msec / 1000.0f;
	turn = ( ay + az * nx_gyroRoll->value ) * nx_gyroSign->value * scale;
	pitch = ax * nx_gyroPitch->value * nx_gyroPitchSign->value * scale;

	cl.viewangles[YAW] += turn;
	cl.viewangles[PITCH] -= pitch;
}
