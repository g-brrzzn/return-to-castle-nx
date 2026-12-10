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
//
// nx_logAsync 1: lines go to a memory buffer and a thread of the log writes
// it to the card once a second, so the main thread no longer waits on that
// write (recomp-playbook guide 07: small card writes while the GPU works).
// Markers and the crash handler still write at once, from their own thread.
// 0 (the default) is the way above.

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <switch.h>

#include "nx_local.h"

static FILE *nxLogFile;
static RMutex nxLogLock;   // the hang watchdog writes from its own thread
static char  nxLogBuffer[64 * 1024];

static volatile int nxLogAsync;        // nx_logAsync
static RMutex nxLogWriteLock;          // one writer of the file at a time
static char   nxLogPending[64 * 1024]; // lines not yet written (nx_logAsync 1), under nxLogLock
static size_t nxLogPendingLen;
static char   nxLogOut[64 * 1024];     // what one drain writes, under nxLogWriteLock
static Thread nxLogThread;
static volatile bool nxLogThreadRun;
static bool   nxLogThreadStarted;
static u32    nxLogDrains, nxLogDrainKb;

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

// Writes what is pending to the file and flushes it, on the calling thread.
static void NX_LogDrain( void )
{
	size_t len;

	rmutexLock( &nxLogWriteLock );
	rmutexLock( &nxLogLock );
	len = nxLogPendingLen;
	memcpy( nxLogOut, nxLogPending, len );
	nxLogPendingLen = 0;
	rmutexUnlock( &nxLogLock );
	if ( len && nxLogFile ) {
		fwrite( nxLogOut, 1, len, nxLogFile );
		fflush( nxLogFile );
		nxLogDrains++;
		nxLogDrainKb += ( len + 512 ) / 1024;
	}
	rmutexUnlock( &nxLogWriteLock );
}

static void NX_LogThreadMain( void *arg )
{
	(void)arg;
	while ( nxLogThreadRun ) {
		svcSleepThread( 1000000000ULL );
		if ( nxLogAsync ) {
			NX_LogDrain();
		}
	}
}

// nx_logAsync, from NX_Frame when it changes.
void NX_LogSetAsync( int on )
{
	on = on ? 1 : 0;
	if ( on == nxLogAsync || !nxLogFile ) {
		return;
	}
	if ( on ) {
		rmutexLock( &nxLogLock );
		fflush( nxLogFile );   // what the old way buffered goes first
		nxLogAsync = 1;
		rmutexUnlock( &nxLogLock );
		if ( !nxLogThreadStarted ) {
			nxLogThreadRun = true;
			// Lowest homebrew priority, any core (like the watchdog).
			nxLogThreadStarted = R_SUCCEEDED( threadCreate( &nxLogThread, NX_LogThreadMain, NULL, NULL, 0x4000, 0x3B, -2 ) ) &&
				R_SUCCEEDED( threadStart( &nxLogThread ) );
		}
		NX_LogPrintf( "[RTC-LOG] nx_logAsync 1: the log's thread writes it to the card (thread %s)\n",
			nxLogThreadStarted ? "started" : "FAILED, written at markers only" );
	} else {
		rmutexLock( &nxLogLock );
		nxLogAsync = 0;
		rmutexUnlock( &nxLogLock );
		NX_LogDrain();   // the lines buffered so far, before the old way's
		NX_LogPrintf( "[RTC-LOG] nx_logAsync 0: the main thread flushes the log once a second "
			"(the log's thread wrote %u times, %u KB)\n", nxLogDrains, nxLogDrainKb );
	}
}

int NX_LogIsAsync( void )
{
	return nxLogAsync;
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
		if ( nxLogAsync ) {
			if ( nxLogPendingLen + n > sizeof( nxLogPending ) ) {
				// Full before the log's thread came by: written here.
				rmutexUnlock( &nxLogLock );
				NX_LogDrain();
				rmutexLock( &nxLogLock );
			}
			if ( nxLogPendingLen + n <= sizeof( nxLogPending ) ) {
				memcpy( nxLogPending + nxLogPendingLen, clean, n );
				nxLogPendingLen += n;
			}
		} else if ( nxLogFile ) {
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
	if ( nxLogAsync ) {
		NX_LogDrain();
		return;
	}
	rmutexLock( &nxLogLock );
	if ( nxLogFile ) {
		fflush( nxLogFile );
	}
	rmutexUnlock( &nxLogLock );
}

void NX_LogClose( void )
{
	if ( nxLogThreadStarted ) {
		nxLogThreadRun = false;
		threadWaitForExit( &nxLogThread );
		threadClose( &nxLogThread );
		nxLogThreadStarted = false;
	}
	NX_LogDrain();
	nxLogAsync = 0;
	rmutexLock( &nxLogLock );
	if ( nxLogFile ) {
		fclose( nxLogFile );
		nxLogFile = NULL;
	}
	rmutexUnlock( &nxLogLock );
}
