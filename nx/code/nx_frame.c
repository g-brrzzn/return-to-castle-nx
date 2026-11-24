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

#include "../../SP/code/qcommon/q_shared.h"
#include "../../SP/code/qcommon/qcommon.h"

#include "nx_local.h"

int Key_StringToKeynum( char *str );   // client/cl_keys.c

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
// Command script: console commands at given times
//===================================================================

static char *nxCmdNext;      // rest of the script, inside nx_settings.cmdScript
static int   nxCmdTime;      // when the next command runs

// Reads the next "<ms>:<command>" and schedules it after `now`.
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

static void NX_CmdFrame( int now )
{
	char *bar, *cmd;

	if ( !nxCmdNext || now < nxCmdTime ) {
		return;
	}

	cmd = strchr( nxCmdNext, ':' ) + 1;
	bar = strchr( cmd, '|' );
	if ( bar ) {
		*bar = '\0';
	}

	NX_LogPrintf( "[RTC-CMD] %s\n", cmd );
	Cbuf_AddText( cmd );
	Cbuf_AddText( "\n" );

	nxCmdNext = bar ? bar + 1 : NULL;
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
	int now = Sys_Milliseconds();
	int msec;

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

		if ( map[0] && Q_stricmp( map, lastMap ) ) {
			Q_strncpyz( lastMap, map, sizeof( lastMap ) );
			NX_LogPrintf( "[RTC-LEVEL] %s\n", lastMap );
			NX_LogFlush();
		}
	} else {
		lastMap[0] = '\0';
	}

	NX_AppletFrame();
	NX_UiPadFrame( msec );

	if ( nxNumPadSteps ) {
		NX_PadFrame( now );
	}
	NX_CmdFrame( now );

	if ( nx_settings.perfSecs > 0 && now - lastPerf >= nx_settings.perfSecs * 1000 ) {
		int span = now - lastPerf;
		int frames = nxRender.frames ? nxRender.frames : 1;

		NX_LogPrintf( "[perf] %.1fs fps %.1f frame_ms %.2f max_ms %d batches %d verts %d tris %d map %s\n",
			( now - startTime ) / 1000.0f, perfFrames * 1000.0f / span, span / (float)perfFrames,
			perfMaxMsec, nxRender.batches / frames, nxRender.verts / frames, nxRender.tris / frames,
			lastMap[0] ? lastMap : "-" );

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

	if ( now - lastFlush >= 1000 ) {
		NX_LogFlush();
		lastFlush = now;
	}
}
