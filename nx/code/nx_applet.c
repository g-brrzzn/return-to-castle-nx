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
// Out of focus (HOME menu, an applet, sleep) the engine is told it is
// unfocused, which mutes the sound (s_muteWhenUnfocused) and lowers the frame
// rate (com_maxfpsUnfocused), as on PC.

#include <switch.h>

#include "../../SP/code/qcommon/q_shared.h"
#include "../../SP/code/qcommon/qcommon.h"

#include "nx_local.h"

void NX_ScreenSize( int *width, int *height )
{
	if ( appletGetOperationMode() == AppletOperationMode_Console ) {
		*width = 1920;
		*height = 1080;
	} else {
		*width = 1280;
		*height = 720;
	}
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

	NX_LogPrintf( "[RTC-APPLET] video %dx%d (%s)\n", w, h, why );
	Cvar_Set( "r_mode", "-1" );
	Cvar_Set( "r_customwidth", va( "%d", w ) );
	Cvar_Set( "r_customheight", va( "%d", h ) );
	Cbuf_AddText( "vid_restart\n" );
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
Returns qtrue when it changed latched cvars (a vid_restart is needed).
UNVERIFIED: speed with these settings is measured by the console test kit.
==================
*/
#define NX_VIDEO_DEFAULTS_VERSION 1

static qboolean NX_VideoDefaults( void )
{
	cvar_t *version = Cvar_Get( "nx_videoDefaults", "0", CVAR_ARCHIVE );

	if ( version->integer >= NX_VIDEO_DEFAULTS_VERSION ) {
		return qfalse;
	}

	Cvar_Set( "r_swapInterval", "1" );
	Cvar_Set( "com_maxfps", "60" );
	Cvar_Set( "r_picmip", "0" );
	Cvar_Set( "nx_videoDefaults", va( "%d", NX_VIDEO_DEFAULTS_VERSION ) );
	NX_LogPrintf( "[RTC] video defaults applied (version %d): r_swapInterval 1, com_maxfps 60, r_picmip 0\n",
		NX_VIDEO_DEFAULTS_VERSION );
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

void NX_AppletFrame( void )
{
	static qboolean started;
	static AppletOperationMode lastMode;
	static AppletFocusState lastFocus;
	static cvar_t *nx_autoResolution;
	AppletOperationMode mode = appletGetOperationMode();
	AppletFocusState focus = appletGetFocusState();

	if ( !started ) {
		started = qtrue;
		lastMode = mode;
		lastFocus = focus;
		nx_autoResolution = Cvar_Get( "nx_autoResolution", "1", CVAR_ARCHIVE );
		Cvar_Get( "s_muteWhenUnfocused", "1", CVAR_ARCHIVE );
		NX_LogPrintf( "[RTC-APPLET] %s, %s\n", mode == AppletOperationMode_Console ? "docked" : "handheld",
			NX_FocusName( focus ) );

		// On the very first run the engine applies the game's hardware preset
		// (highVidhighCPU.cfg and friends), which sets r_mode 3 (640x480).
		// Keep its quality settings, put the Switch's resolution back, and
		// apply the Switch's own video defaults once.
		if ( NX_VideoDefaults() && !NX_ApplyScreenSize( "first run" ) ) {
			Cbuf_AddText( "vid_restart\n" );
		} else {
			NX_ApplyScreenSize( "first run preset changed the video mode" );
		}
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
