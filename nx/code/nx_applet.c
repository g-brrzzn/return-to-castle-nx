/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_applet.c -- reacting to the console: docked or handheld, in focus or not.
//
// Resolution follows the operation mode: 1280x720 handheld, 1920x1080 docked,
// switched with a vid_restart when the console is docked or undocked
// (cvar nx_autoResolution, 1 by default; 0 keeps r_mode as the player set it).
// nx_resolutionScale (1 by default) renders at a fraction of that size, which
// the system scales up to the screen: 0.75 is 960x540 handheld, about half the
// pixels for the GPU. A change takes effect at the next vid_restart.
// Out of focus (HOME menu, an applet, sleep) the engine is told it is
// unfocused, which mutes the sound (s_muteWhenUnfocused) and lowers the frame
// rate (com_maxfpsUnfocused), as on PC.

#include <switch.h>

#include "../../SP/code/qcommon/q_shared.h"
#include "../../SP/code/qcommon/qcommon.h"

#include "nx_local.h"

void NX_ScreenSize( int *width, int *height )
{
	float scale = Cvar_VariableValue( "nx_resolutionScale" );   // 0 before the cvar exists

	if ( appletGetOperationMode() == AppletOperationMode_Console ) {
		*width = 1920;
		*height = 1080;
	} else {
		*width = 1280;
		*height = 720;
	}
	if ( scale >= 0.25f && scale < 1.0f ) {
		*width = ( (int)( *width * scale ) + 3 ) & ~3;   // multiples of 4
		*height = ( (int)( *height * scale ) + 3 ) & ~3;
	}
}

// A vid_restart queued with Cbuf_AddText runs in the next frame's commands: the
// CPU boost stays on until the end of that frame (nx_sys.c).
static int nxRestartFrames;

static void NX_RestartBoost( void )
{
	if ( !nxRestartFrames ) {
		NX_SysLoadBegin( "video restart" );
	}
	nxRestartFrames = 1;
}

// vid_restart through here keeps the Switch's resolution (and its scale).
static void NX_VidRestart_f( void )
{
	int w, h;

	NX_ScreenSize( &w, &h );
	if ( Cvar_VariableIntegerValue( "nx_autoResolution" ) ) {
		Cvar_Set( "r_mode", "-1" );
		Cvar_Set( "r_customwidth", va( "%d", w ) );
		Cvar_Set( "r_customheight", va( "%d", h ) );
	}
	NX_LogPrintf( "[RTC-APPLET] video %dx%d (nx_vidRestart)\n", w, h );
	NX_SysLoadBegin( "nx_vidRestart" );
	Cbuf_ExecuteText( EXEC_NOW, "vid_restart\n" );
	NX_SysLoadEnd( "nx_vidRestart done" );
}

// Sets r_mode -1 and the screen's size, with a vid_restart, unless they are
// already what the renderer uses (or nx_autoResolution is 0). qtrue if it did.
static qboolean NX_ApplyScreenSize( const char *why )
{
	int w, h;

	if ( !Cvar_VariableIntegerValue( "nx_autoResolution" ) ) {
		return qfalse;
	}

	NX_ScreenSize( &w, &h );
	if ( Cvar_VariableIntegerValue( "r_mode" ) == -1 &&
		 Cvar_VariableIntegerValue( "r_customwidth" ) == w &&
		 Cvar_VariableIntegerValue( "r_customheight" ) == h ) {
		return qfalse;
	}

	NX_LogPrintf( "[RTC-APPLET] video %dx%d (%s; was r_mode %d, %dx%d)\n", w, h, why,
		Cvar_VariableIntegerValue( "r_mode" ), Cvar_VariableIntegerValue( "r_customwidth" ),
		Cvar_VariableIntegerValue( "r_customheight" ) );
	Cvar_Set( "r_mode", "-1" );
	Cvar_Set( "r_customwidth", va( "%d", w ) );
	Cvar_Set( "r_customheight", va( "%d", h ) );
	Cbuf_AddText( "vid_restart\n" );
	NX_RestartBoost();
	return qtrue;
}

/*
==================
NX_VideoDefaults

The game's own first-run preset is made for PCs of 2001. Once (cvar
nx_videoDefaults below NX_VIDEO_DEFAULTS_VERSION), after that preset, set
what suits the Switch; saved in the config, so the player's changes stay.
  r_swapInterval 1, com_maxfps 60: one frame per refresh of a 60 Hz screen
      (76, the game's default, judders on 60 Hz).
  r_picmip 0: full-size textures; the Switch has the memory for them.
Version 2:
  cg_fixedAspect 2: HUD and menus in their own proportions on the 16:9 screen
      instead of stretched 4:3 (round crosshair, HUD in the corners; iortcw's
      own option, checked in Ryubing by the aspect test).
Each version sets only what it adds, so a player's earlier changes stay.
Returns qtrue when it changed latched cvars (a vid_restart is needed).
==================
*/
#define NX_VIDEO_DEFAULTS_VERSION 2

static qboolean NX_VideoDefaults( void )
{
	cvar_t *version = Cvar_Get( "nx_videoDefaults", "0", CVAR_ARCHIVE );
	int from = version->integer;

	// Registered by cgame, which the main menu has not loaded yet: its Options
	// page showed Crosshair Size with no value. Same default as cg_main.c.
	Cvar_Get( "cg_crosshairSize", "24", CVAR_ARCHIVE );

	if ( from >= NX_VIDEO_DEFAULTS_VERSION ) {
		return qfalse;
	}

	if ( from < 1 ) {
		Cvar_Set( "r_swapInterval", "1" );
		Cvar_Set( "com_maxfps", "60" );
		Cvar_Set( "r_picmip", "0" );
	}
	if ( from < 2 ) {
		Cvar_Set( "cg_fixedAspect", "2" );
	}
	Cvar_Set( "nx_videoDefaults", va( "%d", NX_VIDEO_DEFAULTS_VERSION ) );
	NX_LogPrintf( "[RTC] video defaults applied (version %d, from %d)\n",NX_VIDEO_DEFAULTS_VERSION, from );
	return qtrue;
}

static const char *NX_FocusName( AppletFocusState state )
{
	switch ( state ) {
	case AppletFocusState_InFocus:    return "in focus";
	case AppletFocusState_OutOfFocus: return "out of focus (applet)";
	case AppletFocusState_Background: return "background (HOME or sleep)";
	default:                          return "unknown";
	}
}

// The system's messages, as they arrive. The game's threads stop while it is
// on HOME or asleep, so a check once a frame never sees it leave (kit9 had
// only 8 s and 1.2 s frames to show it); libnx calls this hook when it takes
// each message, the one that says "back in focus" included.
static AppletHookCookie nxHookCookie;

static void NX_AppletHook( AppletHookType hook, void *param )
{
	const char *name;

	(void)param;
	switch ( hook ) {
	case AppletHookType_OnFocusState:     name = NX_FocusName( appletGetFocusState() ); break;
	case AppletHookType_OnOperationMode:  name = appletGetOperationMode() == AppletOperationMode_Console ? "operation mode: docked" : "operation mode: handheld"; break;
	case AppletHookType_OnPerformanceMode: name = "performance mode changed"; break;
	case AppletHookType_OnExitRequest:    name = "exit request"; break;
	case AppletHookType_OnResume:         name = "resume"; break;
	default:                              name = NULL; break;
	}
	if ( name ) {
		NX_LogPrintf( "[RTC-APPLET] message: %s (%u ms)\n", name, (unsigned)( armTicksToNs( armGetSystemTick() ) / 1000000 ) );
	} else {
		NX_LogPrintf( "[RTC-APPLET] message: hook %d\n", (int)hook );
	}
	NX_LogFlush();
}

void NX_AppletFrame( void )
{
	static qboolean started;
	static AppletOperationMode lastMode;
	static AppletFocusState lastFocus;
	AppletOperationMode mode = appletGetOperationMode();
	AppletFocusState focus = appletGetFocusState();

	if ( !started ) {
		started = qtrue;
		lastMode = mode;
		lastFocus = focus;
		appletHook( &nxHookCookie, NX_AppletHook, NULL );
		Cvar_Get( "nx_autoResolution", "1", CVAR_ARCHIVE );
		Cvar_Get( "nx_resolutionScale", "1", CVAR_ARCHIVE );
		Cmd_AddCommand( "nx_vidRestart", NX_VidRestart_f );
		Cvar_Get( "s_muteWhenUnfocused", "1", CVAR_ARCHIVE );
		NX_LogPrintf( "[RTC-APPLET] %s, %s\n", mode == AppletOperationMode_Console ? "docked" : "handheld",
			NX_FocusName( focus ) );

		// On the very first run the engine applies the game's hardware preset
		// (highVidhighCPU.cfg and friends), which sets r_mode 3 (640x480).
		// Keep its quality settings, put the Switch's resolution back, and
		// apply the Switch's own video defaults once.
		if ( NX_VideoDefaults() ) {
			if ( !NX_ApplyScreenSize( "first run" ) ) {
				Cbuf_AddText( "vid_restart\n" );
				NX_RestartBoost();
			}
		} else {
			NX_ApplyScreenSize( "first run preset changed the video mode" );
		}
		NX_SysLoadEnd( "main menu up" );   // the start's boost; a restart above keeps its own
	} else if ( nxRestartFrames && --nxRestartFrames == 0 ) {
		NX_SysLoadEnd( "video restart done" );
	}

	if ( mode != lastMode ) {
		lastMode = mode;
		NX_LogPrintf( "[RTC-APPLET] %s\n", mode == AppletOperationMode_Console ? "docked" : "handheld" );
		NX_ApplyScreenSize( "docked/handheld changed" );
	}

	if ( focus != lastFocus ) {
		lastFocus = focus;
		NX_LogPrintf( "[RTC-APPLET] %s\n", NX_FocusName( focus ) );
		Cvar_Set( "com_unfocused", focus == AppletFocusState_InFocus ? "0" : "1" );
		NX_LogFlush();
	}
}
