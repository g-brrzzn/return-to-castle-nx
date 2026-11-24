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
// six-axis sensor: the console in handheld mode, a Pro Controller, or the
// right Joy-Con of a pair, as player 1. The angular velocity is added to the
// view angles while playing (not in menus or camera cutscenes).
//
// Cvars (all archived):
//   nx_gyro             0 off (default), 1 on
//   nx_gyroSensitivity  degrees turned per degree the controller turns (1)
//   nx_gyroYawAxis, nx_gyroPitchAxis   sensor axis 0 x, 1 y, 2 z (2, 0)
//   nx_gyroYawSign, nx_gyroPitchSign   1 or -1 (1, 1)
//   nx_gyroLog          1: a [RTC-GYRO] line with raw values every 0.5 s,
//                       to work out the axes on a console
// UNVERIFIED: axes, signs and units (1.0 = one turn per second is assumed)
// have not been checked on a console yet.

#include <switch.h>

#include "../../SP/code/client/client.h"

#include "nx_local.h"

static HidSixAxisSensorHandle nxHandheld, nxFullKey, nxJoyDual[2];
static qboolean nxGyroStarted;

static cvar_t *nx_gyro, *nx_gyroSensitivity, *nx_gyroYawAxis, *nx_gyroPitchAxis;
static cvar_t *nx_gyroYawSign, *nx_gyroPitchSign, *nx_gyroLog;

static void NX_GyroStart( void )
{
	nxGyroStarted = qtrue;

	hidGetSixAxisSensorHandles( &nxHandheld, 1, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld );
	hidGetSixAxisSensorHandles( &nxFullKey, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey );
	hidGetSixAxisSensorHandles( nxJoyDual, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual );
	hidStartSixAxisSensor( nxHandheld );
	hidStartSixAxisSensor( nxFullKey );
	hidStartSixAxisSensor( nxJoyDual[0] );
	hidStartSixAxisSensor( nxJoyDual[1] );
	NX_LogPrintf( "[RTC-GYRO] six-axis sensors started\n" );
}

// The sensor of the controller player 1 is using; returns its name or NULL.
static const char *NX_GyroRead( HidSixAxisSensorState *state )
{
	u32 style;

	if ( hidGetNpadStyleSet( HidNpadIdType_Handheld ) & HidNpadStyleTag_NpadHandheld ) {
		if ( hidGetSixAxisSensorStates( nxHandheld, state, 1 ) ) {
			return "handheld";
		}
	}
	style = hidGetNpadStyleSet( HidNpadIdType_No1 );
	if ( style & HidNpadStyleTag_NpadFullKey ) {
		if ( hidGetSixAxisSensorStates( nxFullKey, state, 1 ) ) {
			return "pro";
		}
	}
	if ( style & HidNpadStyleTag_NpadJoyDual ) {
		if ( hidGetSixAxisSensorStates( nxJoyDual[1], state, 1 ) ) {   // the right Joy-Con
			return "joycon-right";
		}
	}
	return NULL;
}

static float NX_GyroAxis( const HidVector *v, int axis )
{
	switch ( axis ) {
	case 0:  return v->x;
	case 1:  return v->y;
	default: return v->z;
	}
}

void NX_GyroFrame( int msec )
{
	static int logTime;
	HidSixAxisSensorState state;
	const char *source;
	float yaw, pitch, scale;

	if ( !nx_gyro ) {
		nx_gyro = Cvar_Get( "nx_gyro", "0", CVAR_ARCHIVE );
		nx_gyroSensitivity = Cvar_Get( "nx_gyroSensitivity", "1", CVAR_ARCHIVE );
		nx_gyroYawAxis = Cvar_Get( "nx_gyroYawAxis", "2", CVAR_ARCHIVE );
		nx_gyroPitchAxis = Cvar_Get( "nx_gyroPitchAxis", "0", CVAR_ARCHIVE );
		nx_gyroYawSign = Cvar_Get( "nx_gyroYawSign", "1", CVAR_ARCHIVE );
		nx_gyroPitchSign = Cvar_Get( "nx_gyroPitchSign", "1", CVAR_ARCHIVE );
		nx_gyroLog = Cvar_Get( "nx_gyroLog", "0", 0 );
	}

	if ( !nx_gyro->integer && !nx_gyroLog->integer ) {
		return;
	}
	if ( !nxGyroStarted ) {
		NX_GyroStart();
	}

	source = NX_GyroRead( &state );
	if ( !source ) {
		return;
	}

	if ( nx_gyroLog->integer && Sys_Milliseconds() - logTime >= 500 ) {
		logTime = Sys_Milliseconds();
		NX_LogPrintf( "[RTC-GYRO] %s av %.3f %.3f %.3f acc %.3f %.3f %.3f angle %.3f %.3f %.3f attr 0x%x\n", source,
			state.angular_velocity.x, state.angular_velocity.y, state.angular_velocity.z,
			state.acceleration.x, state.acceleration.y, state.acceleration.z,
			state.angle.x, state.angle.y, state.angle.z, state.attributes );
	}

	if ( !nx_gyro->integer || clc.state != CA_ACTIVE || cl.cameraMode || Key_GetCatcher() ) {
		return;
	}

	// Turns per second -> degrees this frame.
	scale = 360.0f * nx_gyroSensitivity->value * msec / 1000.0f;
	yaw = NX_GyroAxis( &state.angular_velocity, nx_gyroYawAxis->integer ) * nx_gyroYawSign->value * scale;
	pitch = NX_GyroAxis( &state.angular_velocity, nx_gyroPitchAxis->integer ) * nx_gyroPitchSign->value * scale;

	cl.viewangles[YAW] += yaw;
	cl.viewangles[PITCH] -= pitch;
}
