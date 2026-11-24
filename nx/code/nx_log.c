/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_log.c -- the port's log: a file on the SD card and the debug output.
//
// svcOutputDebugString lines show up in the Ryujinx/Ryubing log, so an
// emulator run needs no card access to read what the engine printed.
// The file is buffered and flushed once a second (NX_Frame), at markers and
// in the crash handler.

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <switch.h>

#include "nx_local.h"

static FILE *nxLogFile;
static RMutex nxLogLock;   // the hang watchdog writes from its own thread
static char  nxLogBuffer[64 * 1024];

// Makes every directory in path (not the last component).
static void NX_MakeDirs( const char *path )
{
	char dir[256];
	char *p;

	strncpy( dir, path, sizeof( dir ) - 1 );
	dir[sizeof( dir ) - 1] = '\0';

	p = strstr( dir, ":/" );
	p = p ? p + 2 : dir;
	for ( ; *p; p++ ) {
		if ( *p == '/' ) {
			*p = '\0';
			mkdir( dir, 0777 );
			*p = '/';
		}
	}
}

void NX_LogOpen( void )
{
	char previous[300];

	if ( !nx_settings.log || nxLogFile ) {
		return;
	}

	NX_MakeDirs( nx_settings.logFile );

	// Keep one earlier run: name.log -> name.prev.log
	snprintf( previous, sizeof( previous ), "%s", nx_settings.logFile );
	if ( strlen( previous ) > 4 && !strcmp( previous + strlen( previous ) - 4, ".log" ) ) {
		strcpy( previous + strlen( previous ) - 4, ".prev.log" );
		remove( previous );
		rename( nx_settings.logFile, previous );
	}

	nxLogFile = fopen( nx_settings.logFile, "w" );
	if ( nxLogFile ) {
		setvbuf( nxLogFile, nxLogBuffer, _IOFBF, sizeof( nxLogBuffer ) );
	}
}

// Writes text with the engine's colour codes (^1, ^7, ...) removed.
void NX_LogWrite( const char *text )
{
	char clean[1024];
	size_t n = 0;

	if ( !text ) {
		return;
	}

	while ( *text ) {
		for ( n = 0; *text && n < sizeof( clean ) - 1; text++ ) {
			if ( text[0] == '^' && text[1] && text[1] != '^' ) {
				text++;
				continue;
			}
			clean[n++] = *text;
		}
		clean[n] = '\0';

		rmutexLock( &nxLogLock );
		if ( nxLogFile ) {
			fputs( clean, nxLogFile );
		}
		rmutexUnlock( &nxLogLock );
		if ( nx_settings.debugOut && n ) {
			svcOutputDebugString( clean, n );
		}
	}
}

void NX_LogPrintf( const char *fmt, ... )
{
	char text[1024];
	va_list ap;

	va_start( ap, fmt );
	vsnprintf( text, sizeof( text ), fmt, ap );
	va_end( ap );

	NX_LogWrite( text );
}

void NX_LogFlush( void )
{
	rmutexLock( &nxLogLock );
	if ( nxLogFile ) {
		fflush( nxLogFile );
	}
	rmutexUnlock( &nxLogLock );
}

void NX_LogClose( void )
{
	rmutexLock( &nxLogLock );
	if ( nxLogFile ) {
		fclose( nxLogFile );
		nxLogFile = NULL;
	}
	rmutexUnlock( &nxLogLock );
}
