/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors

This file is part of Return to Castle NX, a derivative of iortcw and of the
Return to Castle Wolfenstein single player GPL Source Code
(Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company).

This program is free software: you can redistribute it and/or modify it
under the terms of the GNU General Public License version 3 as published by
the Free Software Foundation, with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_main.c -- libnx start-up and shutdown.
//
// libnx calls userAppInit before main() and userAppExit after it returns,
// so the engine's own main() in sys_main.c stays untouched.

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>
#include <switch.h>

#include "nx_paths.h"

static int nxlinkSocket = -1;

// Set by libnx's argvSetup before userAppInit; crt0 then calls
// main(__system_argc, __system_argv).
extern int    __system_argc;
extern char **__system_argv;

// Settings the Switch needs on every start, passed to the engine as if they
// were on the command line. Anything the user passes (nxlink -- args) comes
// after them and wins.
static char *nxDefaultArgs[] = {
	"+set", "r_mode", "-2",          // the screen's own size: 720p handheld, 1080p docked
	"+set", "r_fullscreen", "1",
	"+set", "in_joystick", "1",
	"+set", "net_enabled", "1",      // IPv4 only: the Switch has no IPv6
};

static char *nxArgv[64];

static void NX_InjectDefaultArgs( void )
{
	int i, n = 0;
	int numDefaults = sizeof( nxDefaultArgs ) / sizeof( nxDefaultArgs[0] );

	if ( __system_argc < 1 || __system_argc + numDefaults >= 64 ) {
		return;
	}

	nxArgv[n++] = __system_argv[0];
	for ( i = 0; i < numDefaults; i++ ) {
		nxArgv[n++] = nxDefaultArgs[i];
	}
	for ( i = 1; i < __system_argc; i++ ) {
		nxArgv[n++] = __system_argv[i];
	}
	nxArgv[n] = NULL;

	__system_argc = n;
	__system_argv = nxArgv;
}

void userAppInit( void )
{
	NX_InjectDefaultArgs();

	socketInitializeDefault();

	// Remote stdout over the network when the app is started with nxlink -s.
	nxlinkSocket = nxlinkStdio();

	// The game data lives on the SD card; the engine uses the current
	// directory as fs_basepath and $HOME for fs_homepath (configs, saves).
	mkdir( NX_DATA_DIR, 0777 );
	chdir( NX_DATA_DIR );
	setenv( "HOME", NX_DATA_DIR, 1 );

	// Keep the CPU at full clock while loading levels and shaders.
	appletSetCpuBoostMode( ApmCpuBoostMode_FastLoad );
}

void userAppExit( void )
{
	appletSetCpuBoostMode( ApmCpuBoostMode_Normal );

	if ( nxlinkSocket >= 0 ) {
		close( nxlinkSocket );
	}

	socketExit();
}
