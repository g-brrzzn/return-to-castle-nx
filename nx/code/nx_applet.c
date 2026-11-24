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
	}

	if ( mode != lastMode ) {
		lastMode = mode;
		NX_LogPrintf( "[RTC-APPLET] %s\n", mode == AppletOperationMode_Console ? "docked" : "handheld" );

		if ( nx_autoResolution->integer ) {
			int w, h;

			NX_ScreenSize( &w, &h );
			Cvar_Set( "r_mode", "-1" );
			Cvar_Set( "r_customwidth", va( "%d", w ) );
			Cvar_Set( "r_customheight", va( "%d", h ) );
			Cbuf_AddText( "vid_restart\n" );
		}
	}

	if ( focus != lastFocus ) {
		lastFocus = focus;
		NX_LogPrintf( "[RTC-APPLET] %s\n", NX_FocusName( focus ) );
		Cvar_Set( "com_unfocused", focus == AppletFocusState_InFocus ? "0" : "1" );
		NX_LogFlush();
	}
}
