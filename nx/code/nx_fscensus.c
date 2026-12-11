/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_fscensus.c -- every request the game makes to the SD card, counted.
//
// nx/platform.mk links with --wrap on libnx's file calls (read, write, flush,
// open, create, delete, rename, entry type, open directory), so every card
// access from any library (newlib's stdio and POSIX calls, zlib's pk3 reads,
// the log, Mesa, SDL) passes here. With RTC_FS_CENSUS=N (seconds, 0 off) each
// call is counted with its bytes and its wall time, apart for the main thread
// and the other threads, and printed as
//   [RTC-FS] <why> <span> s | main: read <calls> <KB> <ms> ... | other: ...
// every N seconds, before each map load and over the load (from the client
// connecting to its first frames settling: nx_sys.c).
//
// Off, the wraps cost one test of a flag per call. The settings file is read
// before the flag is set, so its own reads are not counted.

#include <stdio.h>
#include <string.h>
#include <switch.h>

#include "nx_local.h"

enum {
	NX_FS_READ, NX_FS_WRITE, NX_FS_FLUSH, NX_FS_OPEN, NX_FS_CREATE, NX_FS_DELETE, NX_FS_RENAME,
	NX_FS_STAT, NX_FS_OPENDIR, NX_FS_KINDS
};
static const char *nxFsKindNames[NX_FS_KINDS] = {
	"read", "write", "flush", "open", "create", "delete", "rename", "stat", "opendir"
};

typedef struct {
	u64 calls, bytes, ticks;
} nxFsCount_t;

static nxFsCount_t nxFsCounts[2][NX_FS_KINDS];   // [0] main thread, [1] the others
static volatile int nxFsOn;
static Handle nxFsMainThread;
static u64 nxFsSpanStart;

static inline int NX_FsWho( void )
{
	return threadGetCurHandle() == nxFsMainThread ? 0 : 1;
}

static inline void NX_FsAdd( int kind, u64 bytes, u64 start )
{
	nxFsCount_t *c = &nxFsCounts[NX_FsWho()][kind];

	__atomic_fetch_add( &c->calls, 1, __ATOMIC_RELAXED );
	__atomic_fetch_add( &c->bytes, bytes, __ATOMIC_RELAXED );
	__atomic_fetch_add( &c->ticks, armGetSystemTick() - start, __ATOMIC_RELAXED );
}

Result __real_fsFileRead( FsFile *f, s64 off, void *buf, u64 read_size, u32 option, u64 *bytes_read );
Result __real_fsFileWrite( FsFile *f, s64 off, const void *buf, u64 write_size, u32 option );
Result __real_fsFileFlush( FsFile *f );
Result __real_fsFsOpenFile( FsFileSystem *fs, const char *path, u32 mode, FsFile *out );
Result __real_fsFsCreateFile( FsFileSystem *fs, const char *path, s64 size, u32 option );
Result __real_fsFsDeleteFile( FsFileSystem *fs, const char *path );
Result __real_fsFsRenameFile( FsFileSystem *fs, const char *cur_path, const char *new_path );
Result __real_fsFsGetEntryType( FsFileSystem *fs, const char *path, FsDirEntryType *out );
Result __real_fsFsOpenDirectory( FsFileSystem *fs, const char *path, u32 mode, FsDir *out );

Result __wrap_fsFileRead( FsFile *f, s64 off, void *buf, u64 read_size, u32 option, u64 *bytes_read )
{
	u64 start;
	Result rc;

	if ( !nxFsOn ) {
		return __real_fsFileRead( f, off, buf, read_size, option, bytes_read );
	}
	start = armGetSystemTick();
	rc = __real_fsFileRead( f, off, buf, read_size, option, bytes_read );
	NX_FsAdd( NX_FS_READ, R_SUCCEEDED( rc ) && bytes_read ? *bytes_read : 0, start );
	return rc;
}

Result __wrap_fsFileWrite( FsFile *f, s64 off, const void *buf, u64 write_size, u32 option )
{
	u64 start;
	Result rc;

	if ( !nxFsOn ) {
		return __real_fsFileWrite( f, off, buf, write_size, option );
	}
	start = armGetSystemTick();
	rc = __real_fsFileWrite( f, off, buf, write_size, option );
	NX_FsAdd( NX_FS_WRITE, R_SUCCEEDED( rc ) ? write_size : 0, start );
	return rc;
}

// The calls without a byte count share one shape.
#define NX_FS_WRAP( kind, call ) \
	u64 start; \
	Result rc; \
	if ( !nxFsOn ) { \
		return call; \
	} \
	start = armGetSystemTick(); \
	rc = call; \
	NX_FsAdd( kind, 0, start ); \
	return rc;

Result __wrap_fsFileFlush( FsFile *f )
{
	NX_FS_WRAP( NX_FS_FLUSH, __real_fsFileFlush( f ) )
}

Result __wrap_fsFsOpenFile( FsFileSystem *fs, const char *path, u32 mode, FsFile *out )
{
	NX_FS_WRAP( NX_FS_OPEN, __real_fsFsOpenFile( fs, path, mode, out ) )
}

Result __wrap_fsFsCreateFile( FsFileSystem *fs, const char *path, s64 size, u32 option )
{
	NX_FS_WRAP( NX_FS_CREATE, __real_fsFsCreateFile( fs, path, size, option ) )
}

Result __wrap_fsFsDeleteFile( FsFileSystem *fs, const char *path )
{
	NX_FS_WRAP( NX_FS_DELETE, __real_fsFsDeleteFile( fs, path ) )
}

Result __wrap_fsFsRenameFile( FsFileSystem *fs, const char *cur_path, const char *new_path )
{
	NX_FS_WRAP( NX_FS_RENAME, __real_fsFsRenameFile( fs, cur_path, new_path ) )
}

Result __wrap_fsFsGetEntryType( FsFileSystem *fs, const char *path, FsDirEntryType *out )
{
	NX_FS_WRAP( NX_FS_STAT, __real_fsFsGetEntryType( fs, path, out ) )
}

Result __wrap_fsFsOpenDirectory( FsFileSystem *fs, const char *path, u32 mode, FsDir *out )
{
	NX_FS_WRAP( NX_FS_OPENDIR, __real_fsFsOpenDirectory( fs, path, mode, out ) )
}

void NX_FsCensusStart( void )
{
	if ( nx_settings.fsCensusSecs <= 0 ) {
		return;
	}
	nxFsMainThread = threadGetCurHandle();   // called from the main thread
	nxFsSpanStart = armGetSystemTick();
	nxFsOn = 1;
	NX_LogPrintf( "[RTC-FS] card request census on, every %d s, at each map load and over it\n",
		nx_settings.fsCensusSecs );
}

// Appends one thread group's counts to out; empty kinds are left out.
static void NX_FsGroupText( char *out, int size, const char *who, nxFsCount_t *counts )
{
	int k, len = strlen( out );

	len += snprintf( out + len, size - len, " | %s:", who );
	for ( k = 0; k < NX_FS_KINDS && len < size; k++ ) {
		nxFsCount_t c;

		c.calls = __atomic_exchange_n( &counts[k].calls, 0, __ATOMIC_RELAXED );
		c.bytes = __atomic_exchange_n( &counts[k].bytes, 0, __ATOMIC_RELAXED );
		c.ticks = __atomic_exchange_n( &counts[k].ticks, 0, __ATOMIC_RELAXED );
		if ( !c.calls ) {
			continue;
		}
		if ( k == NX_FS_READ || k == NX_FS_WRITE ) {
			len += snprintf( out + len, size - len, " %s %lu %lu KB %.1f ms", nxFsKindNames[k],
				(unsigned long)c.calls, (unsigned long)( c.bytes / 1024 ), armTicksToNs( c.ticks ) / 1e6 );
		} else {
			len += snprintf( out + len, size - len, " %s %lu %.1f ms", nxFsKindNames[k],
				(unsigned long)c.calls, armTicksToNs( c.ticks ) / 1e6 );
		}
	}
}

// Prints and empties the counts since the last report.
void NX_FsCensusReport( const char *why )
{
	char text[1024];
	u64 now;

	if ( !nxFsOn ) {
		return;
	}
	now = armGetSystemTick();
	snprintf( text, sizeof( text ), "[RTC-FS] %s %.1f s", why, armTicksToNs( now - nxFsSpanStart ) / 1e9 );
	nxFsSpanStart = now;
	NX_FsGroupText( text, sizeof( text ), "main", nxFsCounts[0] );
	NX_FsGroupText( text, sizeof( text ), "other", nxFsCounts[1] );
	NX_LogPrintf( "%s\n", text );
}

// From NX_Frame: a report every RTC_FS_CENSUS seconds.
void NX_FsCensusFrame( void )
{
	if ( nxFsOn && armTicksToNs( armGetSystemTick() - nxFsSpanStart ) >= (u64)nx_settings.fsCensusSecs * 1000000000ULL ) {
		NX_FsCensusReport( "play" );
	}
}
