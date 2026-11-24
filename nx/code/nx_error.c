/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_error.c -- shows the engine's fatal errors on screen.
//
// On PC, Sys_ErrorDialog opens a desktop dialog; on the Switch that fails
// silently and the app just closes. nx/platform.mk links with
// --wrap=Sys_ErrorDialog, so every call lands here first: the error goes to
// the log as [RTC-ERROR], the upstream code still writes crashlog.txt, and
// the system's error applet shows the message (for example which .pk3 file
// is missing or has the wrong checksum).

#include <string.h>
#include <switch.h>

#include "nx_local.h"

void __real_Sys_ErrorDialog( const char *error );

void __wrap_Sys_ErrorDialog( const char *error )
{
	ErrorApplicationConfig config;
	char message[2048];

	NX_LogPrintf( "[RTC-ERROR] %s\n", error );
	NX_LogFlush();

	__real_Sys_ErrorDialog( error );

	if ( !nx_settings.errorDialog ) {
		return;
	}

	// Skip the leading blank lines the engine's messages start with.
	while ( *error == '\n' ) {
		error++;
	}
	strncpy( message, error, sizeof( message ) - 1 );
	message[sizeof( message ) - 1] = '\0';

	if ( R_SUCCEEDED( errorApplicationCreate( &config, "Return to Castle NX stopped with an error.", message ) ) ) {
		errorApplicationShow( &config );
	}
}
