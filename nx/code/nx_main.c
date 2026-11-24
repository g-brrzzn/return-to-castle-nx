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

void userAppInit( void )
{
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
