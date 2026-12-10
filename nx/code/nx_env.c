/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_env.c -- reads sdmc:/return-to-castle/env.txt.
//
// One KEY=VALUE per line, '#' starts a comment. Unknown keys are ignored.
// With no file, the defaults are the release settings: log on, nothing else.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "nx_local.h"
#include "nx_paths.h"

nxSettings_t nx_settings;

static void NX_CopyString( char *dst, size_t size, const char *src )
{
	snprintf( dst, size, "%s", src );
}

// "sdmc:/switch/return-to-castle-nx.nro" -> "return-to-castle-nx"
static void NX_NroName( const char *nroPath, char *out, size_t size )
{
	const char *base = nroPath ? strrchr( nroPath, '/' ) : NULL;
	char *dot;

	NX_CopyString( out, size, base ? base + 1 : ( nroPath && *nroPath ? nroPath : "return-to-castle-nx" ) );
	dot = strrchr( out, '.' );
	if ( dot ) {
		*dot = '\0';
	}
}

// Replaces every "{nro}" in path.
static void NX_ExpandNro( char *path, size_t size, const char *nroName )
{
	char out[256];
	const char *p = path;
	size_t n = 0;

	while ( *p && n < sizeof( out ) - 1 ) {
		if ( !strncmp( p, "{nro}", 5 ) ) {
			size_t len = strlen( nroName );
			if ( n + len >= sizeof( out ) ) {
				break;
			}
			memcpy( out + n, nroName, len );
			n += len;
			p += 5;
		} else {
			out[n++] = *p++;
		}
	}
	out[n] = '\0';
	NX_CopyString( path, size, out );
}

static char *NX_Trim( char *s )
{
	char *end;

	while ( isspace( (unsigned char)*s ) ) {
		s++;
	}
	end = s + strlen( s );
	while ( end > s && isspace( (unsigned char)end[-1] ) ) {
		*--end = '\0';
	}
	return s;
}

static void NX_SetKey( const char *key, const char *value )
{
	if ( !strcmp( key, "RTC_LOG" ) ) {
		nx_settings.log = atoi( value );
	} else if ( !strcmp( key, "RTC_LOG_FILE" ) ) {
		NX_CopyString( nx_settings.logFile, sizeof( nx_settings.logFile ), value );
	} else if ( !strcmp( key, "RTC_DEBUG_OUT" ) ) {
		nx_settings.debugOut = atoi( value );
	} else if ( !strcmp( key, "RTC_ERROR_DIALOG" ) ) {
		nx_settings.errorDialog = atoi( value );
	} else if ( !strcmp( key, "RTC_AUTO_EXIT_SECS" ) ) {
		nx_settings.autoExitSecs = atoi( value );
	} else if ( !strcmp( key, "RTC_PERF_LOG" ) ) {
		nx_settings.perfSecs = atoi( value );
	} else if ( !strcmp( key, "RTC_PAD_SCRIPT" ) ) {
		NX_CopyString( nx_settings.padScript, sizeof( nx_settings.padScript ), value );
	} else if ( !strcmp( key, "RTC_CMD_SCRIPT" ) ) {
		NX_CopyString( nx_settings.cmdScript, sizeof( nx_settings.cmdScript ), value );
	} else if ( !strcmp( key, "RTC_SWKBD_TEXT" ) ) {
		NX_CopyString( nx_settings.swkbdText, sizeof( nx_settings.swkbdText ), value );
	} else if ( !strcmp( key, "RTC_HITCH_MS" ) ) {
		nx_settings.hitchMs = atoi( value );
	} else if ( !strcmp( key, "RTC_HANG_SECS" ) ) {
		nx_settings.hangSecs = atoi( value );
	} else if ( !strcmp( key, "RTC_SYS_LOG" ) ) {
		nx_settings.sysLogSecs = atoi( value );
	} else if ( !strcmp( key, "RTC_CORES_LOG" ) ) {
		nx_settings.coresLogSecs = atoi( value );
	} else if ( !strcmp( key, "RTC_PROFILE" ) ) {
		nx_settings.profileMs = atoi( value );
	} else if ( !strcmp( key, "RTC_FS_CENSUS" ) ) {
		nx_settings.fsCensusSecs = atoi( value );
	} else if ( !strcmp( key, "RTC_MESA_CACHE" ) ) {
		nx_settings.mesaCache = atoi( value );
	} else if ( !strcmp( key, "RTC_ARGS" ) ) {
		NX_CopyString( nx_settings.args, sizeof( nx_settings.args ), value );
	}
}

void NX_LoadSettings( const char *nroPath )
{
	char nroName[128];
	char line[8448];   // the longest value (RTC_CMD_SCRIPT) and its key
	FILE *f;

	memset( &nx_settings, 0, sizeof( nx_settings ) );
	nx_settings.log = 1;
	nx_settings.debugOut = 1;
	nx_settings.errorDialog = 1;
	nx_settings.mesaCache = 1;
	NX_CopyString( nx_settings.logFile, sizeof( nx_settings.logFile ), NX_DATA_DIR "/logs/{nro}.log" );

	f = fopen( NX_DATA_DIR "/env.txt", "r" );
	if ( f ) {
		while ( fgets( line, sizeof( line ), f ) ) {
			char *hash = strchr( line, '#' );
			char *eq, *key, *value;

			if ( hash ) {
				*hash = '\0';
			}
			eq = strchr( line, '=' );
			if ( !eq ) {
				continue;
			}
			*eq = '\0';
			key = NX_Trim( line );
			value = NX_Trim( eq + 1 );
			NX_SetKey( key, value );
		}
		fclose( f );
	}

	NX_NroName( nroPath, nroName, sizeof( nroName ) );
	NX_ExpandNro( nx_settings.logFile, sizeof( nx_settings.logFile ), nroName );
}
