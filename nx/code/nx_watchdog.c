/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_watchdog.c -- notices when the game stops making frames.
//
// A thread wakes every second. While the app is in focus, if no frame has
// ended for RTC_HANG_SECS (5 by default) it logs [RTC-STALL] with what the main
// thread was doing (nx_stats.c sets the phase) and flushes the log, so a hang
// on the console (the old port froze after sleep) leaves a trace on the SD
// card. A long map load is a stall too: when frames come back it logs
// "[RTC-STALL] over" with how long they stopped. A stall with no "over"
// after it is a hang. Out of focus (HOME, sleep) stops are expected and not
// counted. Nothing is reported before the first frame (start-up).

#include <switch.h>

#include "nx_local.h"

extern volatile const char *NX_StatsPhase;
extern volatile u32 NX_StatsFrameCount;

static Thread nxWatchdogThread;
static volatile bool nxWatchdogRun;

static void NX_WatchdogMain( void *arg )
{
	u32 lastFrame = NX_StatsFrameCount;
	u64 lastChange = armGetSystemTick();
	int hangSecs = nx_settings.hangSecs > 0 ? nx_settings.hangSecs : 5;
	bool reported = false;
	AppletFocusState lastFocus = appletGetFocusState();

	(void)arg;

	while ( nxWatchdogRun ) {
		u32 frame = NX_StatsFrameCount;
		u64 now = armGetSystemTick();
		AppletFocusState focus = appletGetFocusState();
		u64 stoppedMs = armTicksToNs( now - lastChange ) / 1000000;

		if ( frame != lastFrame ) {
			if ( reported ) {
				NX_LogPrintf( "[RTC-STALL] over: frames again after %lu ms\n", stoppedMs );
				NX_LogFlush();
				reported = false;
			}
			lastFrame = frame;
			lastChange = now;
		} else if ( frame > 0 && focus == AppletFocusState_InFocus && lastFocus == AppletFocusState_InFocus &&
					stoppedMs >= (u64)hangSecs * 1000 && !reported ) {
			NX_LogPrintf( "[RTC-STALL] no frame for %lu ms, in focus; main thread phase: %s, frame %u\n",
				stoppedMs, (const char *)NX_StatsPhase, frame );
			NX_SysLogMemory( "at stall" );
			NX_LogFlush();
			reported = true;
		}

		if ( focus != AppletFocusState_InFocus ) {
			// Out of focus the game may be suspended; restart the count.
			lastChange = now;
		}
		lastFocus = focus;

		svcSleepThread( 1000000000ULL );
	}
}

void NX_WatchdogStart( void )
{
	Result rc;

	nxWatchdogRun = true;
	// Priority 0x3B (the lowest a homebrew thread may have, recomp-playbook
	// pitfalls), core -2: any core the process may use.
	rc = threadCreate( &nxWatchdogThread, NX_WatchdogMain, NULL, NULL, 0x4000, 0x3B, -2 );
	if ( R_SUCCEEDED( rc ) ) {
		rc = threadStart( &nxWatchdogThread );
	}
	NX_LogPrintf( "[RTC] hang watchdog %s (0x%x)\n", R_SUCCEEDED( rc ) ? "started" : "failed", rc );
}

void NX_WatchdogStop( void )
{
	if ( !nxWatchdogRun ) {
		return;
	}
	nxWatchdogRun = false;
	threadWaitForExit( &nxWatchdogThread );
	threadClose( &nxWatchdogThread );
}
