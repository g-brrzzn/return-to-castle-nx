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
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <switch.h>

#include "nx_local.h"
#include "nx_paths.h"

#ifndef NX_VERSION
#define NX_VERSION "dev"
#endif

static int nxlinkSocket = -1;

// Set by libnx's argvSetup before userAppInit; crt0 then calls
// main(__system_argc, __system_argv).
extern int    __system_argc;
extern char **__system_argv;

// Settings the Switch needs on every start, passed to the engine as if they
// were on the command line. RTC_ARGS from env.txt and anything passed with
// nxlink come after them and win.
static char *nxDefaultArgs[] = {
	// The engine would take the .nro's folder (sdmc:/switch) as its base path.
	"+set", "fs_basepath", NX_DATA_DIR,
	"+set", "fs_homepath", NX_DATA_DIR,
	"+set", "r_mode", "-2",          // the screen's own size: 720p handheld, 1080p docked
	"+set", "r_fullscreen", "1",
	"+set", "in_joystick", "1",
	"+set", "net_enabled", "1",      // IPv4 only: the Switch has no IPv6
};

static char *nxArgv[NX_MAX_ARGS + 1];

static void NX_BuildArgs( void )
{
	int i, n = 0;
	char *tok, *save = NULL;

	// Started without the Homebrew Menu's loader (an emulator opening the
	// .nro directly, some forwarders) there is no argv at all.
	nxArgv[n++] = ( __system_argc > 0 && __system_argv[0] ) ? __system_argv[0] : NX_DEFAULT_NRO;
	for ( i = 0; i < (int)( sizeof( nxDefaultArgs ) / sizeof( nxDefaultArgs[0] ) ) && n < NX_MAX_ARGS; i++ ) {
		nxArgv[n++] = nxDefaultArgs[i];
	}
	// RTC_ARGS lives in nx_settings for the whole run, so tokens can point into it.
	for ( tok = strtok_r( nx_settings.args, " \t", &save ); tok && n < NX_MAX_ARGS;
		  tok = strtok_r( NULL, " \t", &save ) ) {
		nxArgv[n++] = tok;
	}
	for ( i = 1; i < __system_argc && n < NX_MAX_ARGS; i++ ) {
		nxArgv[n++] = __system_argv[i];
	}
	nxArgv[n] = NULL;

	__system_argc = n;
	__system_argv = nxArgv;
}

void userAppInit( void )
{
	int i;

	socketInitializeDefault();

	// Remote stdout over the network when the app is started with nxlink -s.
	nxlinkSocket = nxlinkStdio();

	// The game data lives on the SD card; the engine uses the current
	// directory as fs_basepath and $HOME for fs_homepath (configs, saves).
	mkdir( NX_DATA_DIR, 0777 );
	chdir( NX_DATA_DIR );
	setenv( "HOME", NX_DATA_DIR, 1 );

	NX_LoadSettings( __system_argc > 0 && __system_argv[0] ? __system_argv[0] : NX_DEFAULT_NRO );
	NX_LogOpen();
	NX_LogPrintf( "[RTC] Return to Castle NX %s (%s %s)\n", NX_VERSION, __DATE__, __TIME__ );
	NX_CrashLogImageBase();

	NX_BuildArgs();
	NX_LogPrintf( "[RTC] command line:" );
	for ( i = 1; i < __system_argc; i++ ) {
		NX_LogPrintf( " %s", __system_argv[i] );
	}
	NX_LogPrintf( "\n" );
	NX_LogFlush();

	// Keep the CPU at full clock while loading levels and shaders.
	appletSetCpuBoostMode( ApmCpuBoostMode_FastLoad );
}

void userAppExit( void )
{
	appletSetCpuBoostMode( ApmCpuBoostMode_Normal );

	NX_LogPrintf( "[RTC-EXIT] exit\n" );
	NX_LogClose();

	if ( nxlinkSocket >= 0 ) {
		close( nxlinkSocket );
	}

	socketExit();
}
