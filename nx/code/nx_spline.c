/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_spline.c -- the switch for the splines' distances summed once.
//
// A light or a camera that follows a spline (dam's searchlights: cgame asks
// for each one's position every frame through getCameraInfo) summed the
// whole spline twice per call: its length (idSplineList::totalDistance) and
// the distance to the point it is at (idSplinePosition::getPosition). In dam
// at its start that was ~3.5 % of the main thread's time (kit15, handheld,
// with sin and cos). SP/code/splines now sums them when the spline is built
// and finds the point by bisection; the sums keep their order and types.
//
// nx_splineCache: 1 (default) the sums kept; 0 summed on every call, as
// before; 2 both, the old result used, and every call where they differ
// counted ([RTC-SPLINE] every 10 s).

#include "../../SP/code/qcommon/q_shared.h"
#include "../../SP/code/qcommon/qcommon.h"

#include "nx_local.h"

static cvar_t *nx_splineCache;
static unsigned int checkCalls, checkDiff;
static int checkLast;

int NX_SplineCache( void )
{
	if ( !nx_splineCache ) {
		nx_splineCache = Cvar_Get( "nx_splineCache", "1", CVAR_ARCHIVE );
	}
	return nx_splineCache->integer;
}

void NX_SplineCheck( int same )
{
	int now = Sys_Milliseconds();

	checkCalls++;
	if ( !same ) {
		checkDiff++;
	}
	if ( now - checkLast >= 10000 ) {
		checkLast = now;
		NX_LogPrintf( "[RTC-SPLINE] check: %u calls, %u differ\n", checkCalls, checkDiff );
	}
}
