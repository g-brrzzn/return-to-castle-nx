/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_posix.c -- the few POSIX calls sys_unix.c uses that libnx lacks.
//
// Providing them here keeps sys_unix.c as upstream wrote it. Each one does
// what the engine needs on a console with one user and no processes.

#include <errno.h>
#include <pwd.h>
#include <stdarg.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

// Sys_GetCurrentUser falls back to "player" when there is no entry.
uid_t getuid( void )
{
	return 0;
}

struct passwd *getpwuid( uid_t uid )
{
	(void)uid;
	return NULL;
}

// Only used for the CD key file's permissions; the SD card has none.
mode_t umask( mode_t mask )
{
	(void)mask;
	return 0;
}

// The dedicated server's command FIFO: not available, the engine logs it.
int mkfifo( const char *path, mode_t mode )
{
	(void)path;
	(void)mode;
	errno = ENOSYS;
	return -1;
}

// Starting other programs (dialog helpers, URLs): not possible here.
int execl( const char *path, const char *arg, ... )
{
	(void)path;
	(void)arg;
	errno = ENOSYS;
	return -1;
}

int execvp( const char *file, char *const argv[] )
{
	(void)file;
	(void)argv;
	errno = ENOSYS;
	return -1;
}

// POSIX dirname, aware of the "sdmc:/" device prefix: modifies path in place.
char *dirname( char *path )
{
	static char dot[] = ".";
	char *root, *slash;

	if ( !path || !*path ) {
		return dot;
	}

	// Keep "device:/" as the root.
	root = strchr( path, ':' );
	root = ( root && root[1] == '/' ) ? root + 2 : path;

	// Drop trailing slashes, then the last component, then its slashes.
	slash = path + strlen( path ) - 1;
	while ( slash > root && *slash == '/' ) {
		*slash-- = '\0';
	}
	slash = strrchr( root, '/' );
	if ( !slash ) {
		if ( root != path ) {
			*root = '\0';
			return path;
		}
		return dot;
	}
	while ( slash > root && slash[-1] == '/' ) {
		slash--;
	}
	if ( slash == root && root == path ) {
		slash++; // "/name" -> "/"
	}
	*slash = '\0';
	return path;
}
