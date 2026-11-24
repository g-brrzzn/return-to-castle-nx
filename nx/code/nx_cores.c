/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_cores.c -- how the CPU cores and the game's threads are used.
//
// RTC_CORES_LOG=<s> (0, off, by default) logs every <s> seconds:
//   [RTC-CORES] busy core0 ..% core1 ..% core2 ..%
//       How busy each core an application may use was (core 3 is the
//       system's), from the kernel's idle time. The kernel only tells a core's
//       idle time to a thread running on that core, so a small thread sits on
//       each core, wakes once a second and reads it.
//   [RTC-THREADS] <name> core <ideal> mask <m> prio <p> cpu <%> ...
//       Every thread of the game: the main thread, and each thread anyone
//       creates (SDL's audio, Mesa's queues, newlib's pthreads, ours), caught
//       by --wrap=threadCreate. cpu is its share of one core over the
//       interval. A thread is named by who created it: the first callers
//       outside libnx and newlib, as image offsets ("by image+0x...");
//       nx/tools/profile_report.py --log names them from the ELF.
//
// Together they say whether the game is bound by one thread on one core while
// the others wait, which is what a second render or sound thread would use.

#include <string.h>
#include <switch.h>

#include "../../SP/code/qcommon/q_shared.h"
#include "../../SP/code/qcommon/qcommon.h"

#include "nx_local.h"

#define NX_MAX_THREADS  48
#define NX_APP_CORES    3

typedef struct {
	Thread *thread;        // NULL for the main thread
	Handle handle;
	int    used, gone;
	int    prio, cpuid;
	u64    callers[4];     // image offsets of the creating calls
	u64    lastTicks;
	char   name[24];
} nxThreadInfo_t;

static nxThreadInfo_t nxThreads[NX_MAX_THREADS];
static Mutex nxThreadsLock;
static u64 nxImageBase, nxImageEnd;

static volatile u64 nxCoreIdle[NX_APP_CORES];     // idle ticks over the last second
static volatile u64 nxCoreSpan[NX_APP_CORES];     // that second, in ticks
static Thread nxCoreThreads[NX_APP_CORES];
static qboolean nxCoresStarted;

Result __real_threadCreate( Thread *t, ThreadFunc entry, void *arg, void *stack_mem, size_t stack_sz, int prio, int cpuid );
Result __real_threadClose( Thread *t );

static qboolean NX_InImage( u64 v )
{
	return v >= nxImageBase && v < nxImageEnd;
}

static void NX_FindImageRange( void )
{
	MemoryInfo info;
	u32 page;

	if ( !nxImageBase && R_SUCCEEDED( svcQueryMemory( &info, &page, (u64)&NX_FindImageRange ) ) ) {
		nxImageBase = info.addr;
		nxImageEnd = info.addr + info.size;
	}
}

// The creating calls, from the frame pointer chain (the game and the port keep
// frame pointers; libnx and newlib leave x29 alone).
static void NX_Callers( u64 *out, int max )
{
	u64 *fp = (u64 *)__builtin_frame_address( 0 );
	int n = 0, depth;

	for ( depth = 0; fp && depth < 16 && n < max; depth++ ) {
		u64 ret = fp[1];
		u64 *next = (u64 *)fp[0];

		if ( NX_InImage( ret ) ) {
			out[n++] = ret - nxImageBase;
		}
		if ( next <= fp ) {
			break;
		}
		fp = next;
	}
}

static void NX_AddThread( Thread *t, Handle handle, int prio, int cpuid, const char *name, const u64 *callers )
{
	int i;

	mutexLock( &nxThreadsLock );
	for ( i = 0; i < NX_MAX_THREADS; i++ ) {
		if ( !nxThreads[i].used || nxThreads[i].gone ) {
			memset( &nxThreads[i], 0, sizeof( nxThreads[i] ) );
			nxThreads[i].used = 1;
			nxThreads[i].thread = t;
			nxThreads[i].handle = handle;
			nxThreads[i].prio = prio;
			nxThreads[i].cpuid = cpuid;
			Q_strncpyz( nxThreads[i].name, name, sizeof( nxThreads[i].name ) );
			if ( callers ) {
				memcpy( nxThreads[i].callers, callers, sizeof( nxThreads[i].callers ) );
			}
			break;
		}
	}
	mutexUnlock( &nxThreadsLock );
}

Result __wrap_threadCreate( Thread *t, ThreadFunc entry, void *arg, void *stack_mem, size_t stack_sz, int prio, int cpuid )
{
	Result rc = __real_threadCreate( t, entry, arg, stack_mem, stack_sz, prio, cpuid );

	if ( R_SUCCEEDED( rc ) ) {
		u64 callers[4] = { 0 };

		NX_FindImageRange();
		NX_Callers( callers, 4 );
		NX_AddThread( t, t->handle, prio, cpuid, "thread", callers );
	}
	return rc;
}

Result __wrap_threadClose( Thread *t )
{
	int i;

	mutexLock( &nxThreadsLock );
	for ( i = 0; i < NX_MAX_THREADS; i++ ) {
		if ( nxThreads[i].used && nxThreads[i].thread == t ) {
			nxThreads[i].gone = 1;
		}
	}
	mutexUnlock( &nxThreadsLock );
	return __real_threadClose( t );
}

// One per application core: reads that core's idle time once a second.
static void NX_CoreMain( void *arg )
{
	int core = (int)(uintptr_t)arg;
	u64 lastIdle = 0, lastTick = armGetSystemTick();

	svcGetInfo( &lastIdle, InfoType_IdleTickCount, INVALID_HANDLE, (u64)-1 );
	for ( ;; ) {
		u64 idle = 0, tick;

		svcSleepThread( 1000000000LL );
		if ( R_FAILED( svcGetInfo( &idle, InfoType_IdleTickCount, INVALID_HANDLE, (u64)-1 ) ) ) {
			return;
		}
		tick = armGetSystemTick();
		nxCoreIdle[core] = idle - lastIdle;
		nxCoreSpan[core] = tick - lastTick;
		lastIdle = idle;
		lastTick = tick;
	}
}

void NX_CoresStart( int seconds )
{
	int core;

	if ( seconds <= 0 ) {
		return;
	}
	NX_FindImageRange();
	mutexInit( &nxThreadsLock );
	NX_AddThread( NULL, threadGetCurHandle(), -1, -2, "main", NULL );
	for ( core = 0; core < NX_APP_CORES; core++ ) {
		// High priority so it gets to run on a busy core; it runs a few
		// microseconds a second.
		if ( R_SUCCEEDED( __real_threadCreate( &nxCoreThreads[core], NX_CoreMain, (void *)(uintptr_t)core,
				NULL, 0x2000, 0x20, core ) ) ) {
			threadStart( &nxCoreThreads[core] );
		}
	}
	nxCoresStarted = qtrue;
	NX_LogPrintf( "[RTC-CORES] logging the cores and threads every %d s\n", seconds );
}

// Called once per engine frame (nx_frame.c); logs every RTC_CORES_LOG seconds.
void NX_CoresFrame( void )
{
	static int lastLog;
	static u64 lastTick;
	char line[1400];
	int now, i, core, len;
	u64 tick, span;

	if ( !nxCoresStarted ) {
		return;
	}
	now = Sys_Milliseconds();
	if ( lastLog && now - lastLog < nx_settings.coresLogSecs * 1000 ) {
		return;
	}
	lastLog = now;
	tick = armGetSystemTick();
	span = lastTick ? tick - lastTick : 0;
	lastTick = tick;

	len = Com_sprintf( line, sizeof( line ), "[RTC-CORES] busy" );
	for ( core = 0; core < NX_APP_CORES; core++ ) {
		u64 s = nxCoreSpan[core], idle = nxCoreIdle[core];

		if ( s ) {
			len += Com_sprintf( line + len, sizeof( line ) - len, " core%d %.0f%%", core,
				100.0 - 100.0 * (double)( idle > s ? s : idle ) / (double)s );
		} else {
			len += Com_sprintf( line + len, sizeof( line ) - len, " core%d ?", core );
		}
	}
	len += Com_sprintf( line + len, sizeof( line ) - len, " (last second) map %s ab %s\n",
		Cvar_VariableString( "mapname" ), Cvar_VariableString( "nx_abLabel" ) );
	NX_LogPrintf( "%s", line );

	mutexLock( &nxThreadsLock );
	for ( i = 0; i < NX_MAX_THREADS; i++ ) {
		nxThreadInfo_t *t = &nxThreads[i];
		u64 ticks = 0, mask = 0;
		s32 ideal = -9, prio = -1;
		int k;

		if ( !t->used || t->gone ) {
			continue;
		}
		if ( R_FAILED( svcGetInfo( &ticks, InfoType_ThreadTickCount, t->handle, (u64)-1 ) ) ) {
			t->gone = 1;   // it ended
			continue;
		}
		svcGetThreadCoreMask( &ideal, &mask, t->handle );
		svcGetThreadPriority( &prio, t->handle );
		len = Com_sprintf( line, sizeof( line ), "[RTC-THREADS] %s#%d core %d mask %lx prio 0x%x cpu %.0f%%",
			t->name, i, ideal, (unsigned long)mask, prio,
			span && t->lastTicks ? 100.0 * (double)( ticks - t->lastTicks ) / (double)span : -1.0 );
		for ( k = 0; k < 4 && t->callers[k]; k++ ) {
			len += Com_sprintf( line + len, sizeof( line ) - len, "%s image+0x%lx", k ? "" : " by",
				(unsigned long)t->callers[k] );
		}
		t->lastTicks = ticks;
		NX_LogPrintf( "%s\n", line );
	}
	mutexUnlock( &nxThreadsLock );
}
