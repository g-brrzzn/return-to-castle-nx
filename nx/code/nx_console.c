/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_console.c -- the engine's system console on the Switch.
//
// Replaces con_passive.c / con_tty.c (selected in SP/Makefile). Everything
// the engine prints goes to stderr (nxlink -s shows it on the PC) and to
// the port's log (SD card file and debug output).

#include <stdio.h>

#include "../../SP/code/qcommon/q_shared.h"
#include "../../SP/code/qcommon/qcommon.h"
#include "../../SP/code/sys/sys_local.h"

#include "nx_local.h"

void CON_Shutdown( void )
{
	NX_LogFlush();
}

void CON_Init( void )
{
}

char *CON_Input( void )
{
	return NULL;
}

void CON_Print( const char *msg )
{
	fputs( msg, stderr );
	NX_LogWrite( msg );
}
