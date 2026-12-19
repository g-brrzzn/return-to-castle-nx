/*
 * Return to Castle NX - profile-guided optimisation counts (make -C nx PGO=gen)
 *
 * The counting build compiles every object with -fprofile-generate and
 * -fprofile-info-section=gcov_info: each object registers its counters in
 * that section, and libgcov writes nothing at exit (its exit path assumes a
 * host file system, and a Switch title usually ends from HOME). A thread here
 * writes all of them with __gcov_info_to_gcda() into one file every 60 s and
 * at exit:
 *     sdmc:/return-to-castle/pgo/rtcw_<run id>.stream
 * each snapshot replacing the last (counts only grow). nx/tools/pgo_merge.py
 * turns the streams into the .gcda files the PGO=use build reads.
 *
 * In every other build this file is empty and the calls do nothing.
 * Technique from recomp-playbook guide 04 (tools/pgo_stream.c).
 */
#include "nx_local.h"
#include "nx_paths.h"

#ifdef PGO_GENERATE
#include <gcov.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <switch.h>

#include <errno.h>

// libgcov wraps the exec family to write counts before a process image is
// replaced; the Switch has no exec, and newlib no execv.
int execv( const char *path, char *const argv[] ) { (void)path; (void)argv; errno = ENOSYS; return -1; }

#define NX_PGO_DIR      NX_DATA_DIR "/pgo"
#define NX_PGO_PERIOD_S 60

extern const struct gcov_info *const __start_gcov_info[] __attribute__((weak));
extern const struct gcov_info *const __stop_gcov_info[] __attribute__((weak));

static Mutex nxPgoMutex;
static unsigned long long nxPgoRun;
static unsigned nxPgoSnapshots;
static int nxPgoStarted;

static void NX_PgoDump( const void *data, unsigned length, void *arg ) { fwrite( data, 1, length, (FILE *)arg ); }
static void NX_PgoName( const char *name, void *arg ) { __gcov_filename_to_gcfn( name, NX_PgoDump, arg ); }
static void *NX_PgoAlloc( unsigned length, void *arg ) { (void)arg; return malloc( length ); }

void NX_PgoSnapshot( const char *why )
{
	static char buffer[1 << 20];
	char path[192], tmp[200];
	const struct gcov_info *const *p;
	unsigned objects = 0;
	long bytes;
	int ok, renamed;
	u64 t0;
	FILE *f;

	if ( !nxPgoStarted || !__start_gcov_info || !__stop_gcov_info ) {
		return;
	}
	mutexLock( &nxPgoMutex );
	snprintf( path, sizeof( path ), NX_PGO_DIR "/rtcw_%016llX.stream", nxPgoRun );
	snprintf( tmp, sizeof( tmp ), "%s.tmp", path );
	t0 = armGetSystemTick();
	f = fopen( tmp, "wb" );
	if ( !f ) {
		NX_LogPrintf( "[PGO] cannot open %s\n", tmp );
		mutexUnlock( &nxPgoMutex );
		return;
	}
	setvbuf( f, buffer, _IOFBF, sizeof( buffer ) );
	for ( p = __start_gcov_info; p < __stop_gcov_info; ++p, ++objects ) {
		__gcov_info_to_gcda( *p, NX_PgoName, NX_PgoDump, NX_PgoAlloc, f );
	}
	bytes = ftell( f );
	ok = fclose( f ) == 0;
	remove( path );
	renamed = ok && rename( tmp, path ) == 0;   // a cut write never replaces a good snapshot
	nxPgoSnapshots++;
	NX_LogPrintf( "[PGO] snapshot %u (%s): %u objects, %.1f MB, %llu ms, %s\n", nxPgoSnapshots, why, objects,
		bytes / 1048576.0, (unsigned long long)( armTicksToNs( armGetSystemTick() - t0 ) / 1000000ull ),
		renamed ? path : "WRITE FAILED" );
	mutexUnlock( &nxPgoMutex );
}

static void NX_PgoThread( void *arg )
{
	(void)arg;
	for ( ;; ) {
		svcSleepThread( (s64)NX_PGO_PERIOD_S * 1000000000ll );
		NX_PgoSnapshot( "periodic" );
	}
}

void NX_PgoStart( void )
{
	static Thread thread;
	long n = ( __start_gcov_info && __stop_gcov_info ) ? (long)( __stop_gcov_info - __start_gcov_info ) : -1;
	Result rc;

	nxPgoRun = armGetSystemTick();
	mutexInit( &nxPgoMutex );
	mkdir( NX_PGO_DIR, 0777 );
	nxPgoStarted = 1;
	// 0x3B: the lowest priority a homebrew thread may take; any core but the main thread's own.
	rc = threadCreate( &thread, NX_PgoThread, NULL, NULL, 0x10000, 0x3B, -2 );
	if ( R_SUCCEEDED( rc ) ) {
		rc = threadStart( &thread );
	}
	NX_LogPrintf( "[PGO] counting build: %ld objects registered, run %016llX, snapshot thread rc=0x%X (every %d s)\n",
		n, nxPgoRun, rc, NX_PGO_PERIOD_S );
}

#else

void NX_PgoStart( void ) { }
void NX_PgoSnapshot( const char *why ) { (void)why; }

#endif
