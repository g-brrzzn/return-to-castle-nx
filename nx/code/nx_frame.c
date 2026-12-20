/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_frame.c -- once per engine frame: markers, perf report, pad script,
// auto exit. All of it is driven by env.txt and costs nothing when off.
//
// Log lines the test tools look for (docs/TESTING.md):
//   [RTC-LEVEL] <map>          a map finished loading
//   [perf] ...                 every RTC_PERF_LOG seconds
//   [RTC-PAD] ...              the pad script started, finished or failed
//   [RTC-EXIT] auto exit ...   RTC_AUTO_EXIT_SECS reached

#include <stdlib.h>
#include <string.h>
#include <switch.h>

#include "../../SP/code/client/client.h"

#include "nx_local.h"


//===================================================================
// Render stats, fed by R_PerformanceCounters once per rendered frame
//===================================================================

static struct {
	int frames;
	int batches, verts, tris;
} nxRender;

void NX_RenderStatsFrame( int batches, int verts, int tris )
{
	nxRender.frames++;
	nxRender.batches += batches;
	nxRender.verts += verts;
	nxRender.tris += tris;
}

//===================================================================
// Pad script
//===================================================================

#define NX_MAX_PAD_STEPS 512
#define NX_MAX_STEP_KEYS 4

typedef struct {
	int delay;                      // ms after the previous step started
	int hold;                       // ms the keys stay down
	int keys[NX_MAX_STEP_KEYS];
	int numKeys;                    // 0: a pause ("wait")
} nxPadStep_t;

static nxPadStep_t nxPadSteps[NX_MAX_PAD_STEPS];
static int nxNumPadSteps;
static int nxPadStep;               // next step to press
static int nxPadNextTime;           // when it is pressed
static int nxPadReleaseTime;        // when the held step is released, 0 if none
static int nxPadHeld = -1;          // step whose keys are down

// Switch button names for the pad, as the port's tools write them.
static const struct { const char *alias, *key; } nxPadAliases[] = {
	{ "a", "PAD0_A" }, { "b", "PAD0_B" }, { "x", "PAD0_X" }, { "y", "PAD0_Y" },
	{ "plus", "PAD0_START" }, { "minus", "PAD0_BACK" },
	{ "l", "PAD0_LEFTSHOULDER" }, { "r", "PAD0_RIGHTSHOULDER" },
	{ "zl", "PAD0_LEFTTRIGGER" }, { "zr", "PAD0_RIGHTTRIGGER" },
	{ "lstick", "PAD0_LEFTSTICK_CLICK" }, { "rstick", "PAD0_RIGHTSTICK_CLICK" },
	{ "dup", "PAD0_DPAD_UP" }, { "ddown", "PAD0_DPAD_DOWN" },
	{ "dleft", "PAD0_DPAD_LEFT" }, { "dright", "PAD0_DPAD_RIGHT" },
	{ "lup", "PAD0_LEFTSTICK_UP" }, { "ldown", "PAD0_LEFTSTICK_DOWN" },
	{ "lleft", "PAD0_LEFTSTICK_LEFT" }, { "lright", "PAD0_LEFTSTICK_RIGHT" },
	{ "rup", "PAD0_RIGHTSTICK_UP" }, { "rdown", "PAD0_RIGHTSTICK_DOWN" },
	{ "rleft", "PAD0_RIGHTSTICK_LEFT" }, { "rright", "PAD0_RIGHTSTICK_RIGHT" },
};

static int NX_PadKey( const char *name )
{
	char buf[64];
	int i;

	for ( i = 0; i < ARRAY_LEN( nxPadAliases ); i++ ) {
		if ( !Q_stricmp( name, nxPadAliases[i].alias ) ) {
			name = nxPadAliases[i].key;
			break;
		}
	}
	// Anything else is an engine key name: enter, escape, space, w, f1, ...
	Q_strncpyz( buf, name, sizeof( buf ) );
	return Key_StringToKeynum( buf );
}

// "<ms>:<key>[+<key>][:<hold_ms>],..." -- also accepts ';' or newlines.
static qboolean NX_ParsePadScript( const char *script )
{
	char copy[4096];
	char *step, *save = NULL;

	Q_strncpyz( copy, script, sizeof( copy ) );

	for ( step = strtok_r( copy, ",;\n", &save ); step; step = strtok_r( NULL, ",;\n", &save ) ) {
		nxPadStep_t *s;
		char *keys, *hold, *key, *keySave = NULL;

		while ( *step == ' ' ) {
			step++;
		}
		if ( !*step ) {
			continue;
		}
		if ( nxNumPadSteps == NX_MAX_PAD_STEPS ) {
			NX_LogPrintf( "[RTC-PAD] error: more than %d steps\n", NX_MAX_PAD_STEPS );
			return qfalse;
		}

		s = &nxPadSteps[nxNumPadSteps];
		memset( s, 0, sizeof( *s ) );

		keys = strchr( step, ':' );
		if ( !keys ) {
			NX_LogPrintf( "[RTC-PAD] error: step %d \"%s\" has no ':'\n", nxNumPadSteps + 1, step );
			return qfalse;
		}
		*keys++ = '\0';
		s->delay = atoi( step );

		hold = strchr( keys, ':' );
		if ( hold ) {
			*hold++ = '\0';
			s->hold = atoi( hold );
		}
		if ( s->hold <= 0 ) {
			s->hold = 100;
		}

		if ( Q_stricmp( keys, "wait" ) ) {
			for ( key = strtok_r( keys, "+", &keySave ); key; key = strtok_r( NULL, "+", &keySave ) ) {
				int k = NX_PadKey( key );

				if ( k < 0 ) {
					NX_LogPrintf( "[RTC-PAD] error: step %d: unknown key \"%s\"\n", nxNumPadSteps + 1, key );
					return qfalse;
				}
				if ( s->numKeys < NX_MAX_STEP_KEYS ) {
					s->keys[s->numKeys++] = k;
				}
			}
		}
		nxNumPadSteps++;
	}

	return qtrue;
}

static void NX_PadKeys( const nxPadStep_t *s, int time, qboolean down )
{
	int i;

	for ( i = 0; i < s->numKeys; i++ ) {
		Com_QueueEvent( time, SE_KEY, s->keys[i], down, 0, NULL );
	}
}

static void NX_PadFrame( int now )
{
	if ( nxPadHeld >= 0 && now >= nxPadReleaseTime ) {
		NX_PadKeys( &nxPadSteps[nxPadHeld], now, qfalse );
		nxPadHeld = -1;
	}

	if ( nxPadHeld < 0 && nxPadStep < nxNumPadSteps && now >= nxPadNextTime ) {
		nxPadStep_t *s = &nxPadSteps[nxPadStep];

		NX_PadKeys( s, now, qtrue );
		nxPadHeld = nxPadStep;
		nxPadReleaseTime = now + s->hold;

		nxPadStep++;
		if ( nxPadStep < nxNumPadSteps ) {
			nxPadNextTime = now + nxPadSteps[nxPadStep].delay;
		} else {
			NX_LogPrintf( "[RTC-PAD] done, %d steps\n", nxNumPadSteps );
		}
	}
}

//===================================================================
// Command script: console commands and test actions, in order
//
// "<ms>:<step>|<ms>:<step>|..." -- each <ms> counts from the end of the
// previous step. A step is a console command, or one of these actions,
// some of which wait for the game, so a script follows the console's real
// loading times instead of guessing them:
//   @waitlevel [s]   until a map has loaded since the last console command
//                    (spmap, loadgame...) and a menu has the input (its pregame
//                    screen); logs the time since that command; gives up after s (180)
//   @waitgame [s]    until no menu, console or camera cutscene has the input (60)
//   @skipcam [s]     while a camera cutscene runs, press enter every 0.7 s; ends
//                    1.5 s after the last cutscene, or after s (30)
//   @cursor dx dy    move the menu cursor (menu units, 640x480; it clamps)
//   @key k           press and release key k (pad names as in pad scripts)
//   @hold k ms       hold key k for ms
//   @mark text       a [RTC-MARK] line
//   @say text        the text on screen as a yellow "TEST:" line (in play;
//                    not over the menus) and a [RTC-MARK] line
//   @mem             a [RTC-MEM] line
//   @waitmode docked|handheld [s]
//                    until the console is in that mode (60); while it waits, a
//                    line on screen every 5 s says what to do; logs the result
//===================================================================

static char *nxCmdNext;      // rest of the script, inside nx_settings.cmdScript
static int   nxCmdTime;      // when the next step starts
static char *nxCmdStep;      // the step running, NULL if none
static int   nxCmdStepStart;
static int   nxCmdLastAction;
static int   nxCmdHoldKey = -1;
static int   nxLevelCount;   // maps loaded so far ([RTC-LEVEL] lines)
static int   nxCmdLevelAtCommand;   // nxLevelCount when the last console command was given
static int   nxCmdCommandTime;      // and when

// Reads the next "<ms>:<step>" and schedules it after `now`.
static void NX_CmdSchedule( int now )
{
	char *bar, *colon;

	while ( nxCmdNext && *nxCmdNext ) {
		bar = strchr( nxCmdNext, '|' );
		colon = strchr( nxCmdNext, ':' );
		if ( colon && ( !bar || colon < bar ) ) {
			nxCmdTime = now + atoi( nxCmdNext );
			return;
		}
		NX_LogPrintf( "[RTC-CMD] error: step without ':' skipped\n" );
		nxCmdNext = bar ? bar + 1 : NULL;
	}
	nxCmdNext = NULL;
}

static void NX_CmdKey( int key, qboolean down, int now )
{
	if ( key >= 0 ) {
		Com_QueueEvent( now, SE_KEY, key, down, 0, NULL );
	}
}

// Runs one frame of an @action. Returns qtrue when it is finished.
static qboolean NX_CmdAction( const char *step, int now )
{
	char name[32], a1[64], a2[64];
	int elapsed = now - nxCmdStepStart;
	int n;

	name[0] = a1[0] = a2[0] = '\0';
	n = sscanf( step, "@%31s %63s %63s", name, a1, a2 );
	(void)n;

	if ( !Q_stricmp( name, "waitlevel" ) ) {
		int timeout = a1[0] ? atoi( a1 ) * 1000 : 180000;
		if ( nxLevelCount > nxCmdLevelAtCommand && ( Key_GetCatcher() & KEYCATCH_UI ) ) {
			char fs[128];

			NX_StatsFsText( fs, sizeof( fs ) );
			NX_LogPrintf( "[RTC-LOAD] %s: %d ms from the command to its pregame screen; %s\n",
				Cvar_VariableString( "mapname" ), now - nxCmdCommandTime, fs );
			return qtrue;
		}
		if ( elapsed >= timeout ) {
			NX_LogPrintf( "[RTC-CMD] error: @waitlevel gave up after %d ms\n", elapsed );
			return qtrue;
		}
		return qfalse;
	}

	if ( !Q_stricmp( name, "waitgame" ) ) {
		int timeout = a1[0] ? atoi( a1 ) * 1000 : 60000;
		if ( !Key_GetCatcher() && !cl.cameraMode && clc.state == CA_ACTIVE ) {
			NX_LogPrintf( "[RTC-CMD] @waitgame: in play after %d ms\n", elapsed );
			return qtrue;
		}
		if ( elapsed >= timeout ) {
			NX_LogPrintf( "[RTC-CMD] error: @waitgame gave up after %d ms (catcher 0x%x, camera %d)\n",
				elapsed, Key_GetCatcher(), cl.cameraMode );
			return qtrue;
		}
		return qfalse;
	}

	if ( !Q_stricmp( name, "skipcam" ) ) {
		int timeout = a1[0] ? atoi( a1 ) * 1000 : 30000;
		if ( cl.cameraMode ) {
			if ( now - nxCmdLastAction >= 700 ) {
				nxCmdLastAction = now;
				NX_CmdKey( K_ENTER, qtrue, now );
				NX_CmdKey( K_ENTER, qfalse, now );
				NX_LogPrintf( "[RTC-CMD] @skipcam: enter (cutscene running)\n" );
			}
			return elapsed >= timeout;
		}
		// No cutscene now: finished 1.5 s after the last one, or after 3 s if
		// none started (a map may begin with a short fade first).
		if ( ( nxCmdLastAction ? now - nxCmdLastAction >= 1500 : elapsed >= 3000 ) || elapsed >= timeout ) {
			return qtrue;
		}
		return qfalse;
	}

	if ( !Q_stricmp( name, "cursor" ) ) {
		Com_QueueEvent( now, SE_MOUSE, atoi( a1 ), atoi( a2 ), 0, NULL );
		return qtrue;
	}

	if ( !Q_stricmp( name, "key" ) ) {
		int key = NX_PadKey( a1 );
		NX_CmdKey( key, qtrue, now );
		NX_CmdKey( key, qfalse, now );
		if ( key < 0 ) {
			NX_LogPrintf( "[RTC-CMD] error: unknown key \"%s\"\n", a1 );
		}
		return qtrue;
	}

	if ( !Q_stricmp( name, "hold" ) ) {
		if ( nxCmdHoldKey < 0 ) {
			nxCmdHoldKey = NX_PadKey( a1 );
			if ( nxCmdHoldKey < 0 ) {
				NX_LogPrintf( "[RTC-CMD] error: unknown key \"%s\"\n", a1 );
				return qtrue;
			}
			NX_CmdKey( nxCmdHoldKey, qtrue, now );
		}
		if ( elapsed >= atoi( a2 ) ) {
			NX_CmdKey( nxCmdHoldKey, qfalse, now );
			nxCmdHoldKey = -1;
			return qtrue;
		}
		return qfalse;
	}

	if ( !Q_stricmp( name, "mark" ) ) {
		NX_LogPrintf( "[RTC-MARK] script: %s\n", step + 6 );
		NX_LogFlush();
		return qtrue;
	}

	if ( !Q_stricmp( name, "waitmode" ) ) {
		qboolean docked = !Q_stricmp( a1, "docked" );
		int timeout = a2[0] ? atoi( a2 ) * 1000 : 60000;
		qboolean now_docked = appletGetOperationMode() == AppletOperationMode_Console;
		if ( now_docked == docked ) {
			NX_LogPrintf( "[RTC-CMD] @waitmode: %s after %d ms\n", docked ? "docked" : "handheld", elapsed );
			return qtrue;
		}
		if ( elapsed >= timeout ) {
			NX_LogPrintf( "[RTC-CMD] error: @waitmode gave up after %d ms, still %s\n", elapsed,
				now_docked ? "docked" : "handheld" );
			return qtrue;
		}
		if ( now - nxCmdLastAction >= 5000 || elapsed < 50 ) {
			nxCmdLastAction = now;
			Com_Printf( "^3TEST: %s\n", docked ? "put the console in the dock now (TV)"
				: "take the console out of the dock now (handheld)" );
		}
		return qfalse;
	}

	if ( !Q_stricmp( name, "say" ) ) {
		Com_Printf( "^3TEST: %s\n", step + 5 );
		NX_LogPrintf( "[RTC-MARK] said: %s\n", step + 5 );
		return qtrue;
	}

	if ( !Q_stricmp( name, "mem" ) ) {
		NX_SysLogMemory( "script" );
		return qtrue;
	}

	NX_LogPrintf( "[RTC-CMD] error: unknown action \"%s\"\n", step );
	return qtrue;
}

static void NX_CmdFrame( int now )
{
	char *bar, *cmd;

	if ( !nxCmdStep ) {
		if ( !nxCmdNext || now < nxCmdTime ) {
			return;
		}

		cmd = strchr( nxCmdNext, ':' ) + 1;
		bar = strchr( cmd, '|' );
		if ( bar ) {
			*bar = '\0';
		}
		nxCmdNext = bar ? bar + 1 : NULL;

		while ( *cmd == ' ' ) {
			cmd++;
		}
		NX_LogPrintf( "[RTC-CMD] %s\n", cmd );

		if ( cmd[0] != '@' ) {
			Cbuf_AddText( cmd );
			Cbuf_AddText( "\n" );
			if ( !Q_stricmpn( cmd, "spmap", 5 ) || !Q_stricmpn( cmd, "spdevmap", 8 ) || !Q_stricmpn( cmd, "loadgame", 8 ) ) {
				char fs[128];
				NX_StatsFsText( fs, sizeof( fs ) );   // start the load's count from zero
			}
			nxCmdLevelAtCommand = nxLevelCount;
			nxCmdCommandTime = now;
		} else {
			nxCmdStep = cmd;
			nxCmdStepStart = now;
			nxCmdLastAction = 0;
		}
	}

	if ( nxCmdStep ) {
		if ( !NX_CmdAction( nxCmdStep, now ) ) {
			return;
		}
		nxCmdStep = NULL;
	}

	if ( nxCmdNext ) {
		NX_CmdSchedule( now );
	} else {
		NX_LogPrintf( "[RTC-CMD] done\n" );
	}
}

//===================================================================
// NX_Frame
//===================================================================

void NX_Frame( void )
{
	static qboolean started, exiting;
	static int startTime, lastFlush, lastPerf, perfFrames, perfMaxMsec, lastFrame;
	static char lastMap[MAX_QPATH];
	static int lastServerId;   // sv_serverid changes with every load, the same map's too
	static u64 lastTick;
	int now = Sys_Milliseconds();
	u64 tick = armGetSystemTick();
	float frameMs = lastTick ? armTicksToNs( tick - lastTick ) / 1000000.0f : 0.0f;
	int msec;

	lastTick = tick;

	if ( !started ) {
		started = qtrue;
		startTime = lastFlush = lastPerf = lastFrame = now;

		NX_InputDefaults();

		if ( nx_settings.padScript[0] ) {
			if ( NX_ParsePadScript( nx_settings.padScript ) ) {
				NX_LogPrintf( "[RTC-PAD] start, %d steps\n", nxNumPadSteps );
				if ( nxNumPadSteps ) {
					nxPadNextTime = now + nxPadSteps[0].delay;
				}
			} else {
				nxNumPadSteps = 0;
			}
		}

		if ( nx_settings.cmdScript[0] ) {
			nxCmdNext = nx_settings.cmdScript;
			NX_CmdSchedule( now );
		}
	}

	msec = now - lastFrame;
	lastFrame = now;
	perfFrames++;
	if ( msec > perfMaxMsec ) {
		perfMaxMsec = msec;
	}

	// A map finished loading.
	if ( Cvar_VariableIntegerValue( "sv_running" ) ) {
		const char *map = Cvar_VariableString( "mapname" );
		int serverId = Cvar_VariableIntegerValue( "sv_serverid" );

		if ( map[0] && ( Q_stricmp( map, lastMap ) || serverId != lastServerId ) ) {
			Q_strncpyz( lastMap, map, sizeof( lastMap ) );
			lastServerId = serverId;
			// The map was loaded inside this frame, so its length is the load time.
			nxLevelCount++;
			NX_LogPrintf( "[RTC-LEVEL] %s (load frame %.0f ms)\n", lastMap, frameMs );
			NX_SysLogMemory( va( "map %s loaded", lastMap ) );
			NX_LogFlush();
		}
	} else {
		lastMap[0] = '\0';
	}

	NX_StatsFrame( frameMs, lastMap[0] ? lastMap : "-" );
	NX_CoresFrame();
	NX_SysFrame();
	NX_AppletFrame();
	NX_UiPadFrame( msec );
	NX_GyroFrame( msec );
	NX_AimAssistFrame();
	NX_LookFrame();
	NX_RumbleFrame();

	if ( nxNumPadSteps ) {
		NX_PadFrame( now );
	}
	NX_CmdFrame( now );

	if ( nx_settings.perfSecs > 0 && now - lastPerf >= nx_settings.perfSecs * 1000 ) {
		int span = now - lastPerf;
		int frames = nxRender.frames ? nxRender.frames : 1;
		char stats[768], gpu[384];

		NX_StatsPerfText( stats, sizeof( stats ) );
		NX_GpuTimeText( gpu, sizeof( gpu ) );
		NX_LogPrintf( "[perf] %.1fs fps %.1f frame_ms %.2f max_ms %d batches %d verts %d tris %d map %s ab %s | %s\n",
			( now - startTime ) / 1000.0f, perfFrames * 1000.0f / span, span / (float)perfFrames,
			perfMaxMsec, nxRender.batches / frames, nxRender.verts / frames, nxRender.tris / frames,
			lastMap[0] ? lastMap : "-", Cvar_VariableString( "nx_abLabel" ), stats );
		NX_LogPrintf( "[gpu] map %s ab %s | %s\n", lastMap[0] ? lastMap : "-", Cvar_VariableString( "nx_abLabel" ), gpu );

		memset( &nxRender, 0, sizeof( nxRender ) );
		perfFrames = 0;
		perfMaxMsec = 0;
		lastPerf = now;
	}

	if ( !exiting && nx_settings.autoExitSecs > 0 && now - startTime >= nx_settings.autoExitSecs * 1000 ) {
		exiting = qtrue;
		NX_LogPrintf( "[RTC-EXIT] auto exit after %d s\n", nx_settings.autoExitSecs );
		NX_LogFlush();
		Cbuf_AddText( "quit\n" );
	}

	{
		static cvar_t *nx_logAsync;

		if ( !nx_logAsync ) {
			nx_logAsync = Cvar_Get( "nx_logAsync", "0", 0 );
		}
		NX_LogSetAsync( nx_logAsync->integer );
	}
	NX_FsCensusFrame();

	// With nx_logAsync 1 the log's own thread writes it.
	if ( now - lastFlush >= 1000 ) {
		if ( !NX_LogIsAsync() ) {
			NX_LogFlush();
		}
		lastFlush = now;
	}
}

// Whether the client is between connecting and its first frame in game: the
// map load, the UI's restart and cgame's load (nx_sys.c keeps the CPU boost on).
int NX_ClientLoading( void )
{
	return clc.state > CA_DISCONNECTED && clc.state < CA_ACTIVE;
}
