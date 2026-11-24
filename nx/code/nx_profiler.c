/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_profiler.c -- a sampling profiler that runs on the console.
//
// RTC_PROFILE=<ms> (0, off, by default): every <ms> a thread of its own pauses
// the main thread (svcSetThreadActivity), reads where it is (svcGetThreadContext3),
// looks through its stack for the calls that led there, and lets it go on. Each
// sample counts under the frame phase the main thread was in (nx_stats.c:
// cgame, renderer front end, back end, swap, ...) and the A/B label
// (nx_abLabel) of the moment. Every 30 s the table goes to
// <log folder>/profile.txt; nx/tools/profile_report.py names the addresses
// from the ELF of the same build (release/return-to-castle-nx.elf).
//
// Where it waits counts as much as where it works: a sample whose pc is right
// after an svc instruction is the thread blocked in the kernel (a GPU fence,
// vsync, a mutex, sleep), and the report shows it as such.
//
// The call chain follows the frame pointers (x29), exact through the game and
// the port. Code without them (Mesa) is found by a stack scan, as in
// lswtcs-nx's hw_profiler.cpp: each word on the stack that points just after a
// call (BL/BLR) in the code counts as a return address. It covers the stack
// below the last frame record (the driver's calls, and the return into the
// game function that called it; each word checked against the call before it,
// NX_ProfScanBelow), and the whole stack, unchecked, when the chain is too
// short. pc and lr are exact; scanned words say what was probably calling.
// While the main thread is paused it may hold any lock, so nothing between
// pause and resume allocates, prints or takes a lock.

#include <stdio.h>
#include <string.h>
#include <switch.h>

#include "../../SP/code/qcommon/q_shared.h"
#include "../../SP/code/qcommon/qcommon.h"

#include "nx_local.h"

#define NX_PROF_FRAMES   20           // pc, lr, then return addresses
#define NX_PROF_WORDS    2048         // stack words looked at
#define NX_PROF_TABLE    ( 1 << 14 )  // distinct (phase, label, chain) per window
#define NX_PROF_WINDOW   30           // seconds
#define NX_PROF_FUNC_MAX 0x10000      // a function's size, at most (the largest hot one is ~33 KB)

typedef struct {
	u32 count;
	u8  used, phase, label, waiting;
	u32 frames[NX_PROF_FRAMES];       // offsets from the code base, 0 = none
} nxProfEntry_t;

static nxProfEntry_t nxProfTable[NX_PROF_TABLE];
static u32 nxProfUsed, nxProfDropped, nxProfSamples, nxProfFailed;
static u64 nxCodeBase, nxCodeEnd;
static Handle nxMainThread;
static Thread nxProfThread;
static int nxProfPeriodMs;
static char nxProfPath[300];

// Phases and labels by small index: the strings live in the main thread, which
// only ever writes NX_StatsPhase / NX_StatsAbIndex with whole pointers / ints.
#define NX_PROF_MAX_NAMES 32
static const char *nxProfPhases[NX_PROF_MAX_NAMES];
static int nxProfNumPhases;

static int NX_ProfPhaseIndex( const char *phase )
{
	int i;

	for ( i = 0; i < nxProfNumPhases; i++ ) {
		if ( nxProfPhases[i] == phase ) {
			return i;
		}
	}
	if ( nxProfNumPhases < NX_PROF_MAX_NAMES ) {
		nxProfPhases[nxProfNumPhases] = phase;
		return nxProfNumPhases++;
	}
	return NX_PROF_MAX_NAMES - 1;
}

static qboolean NX_InCode( u64 v )
{
	return v >= nxCodeBase && v < nxCodeEnd;
}

// Whether the instruction before v is a call: BL or BLR.
static qboolean NX_FollowsCall( u64 v )
{
	u32 insn;

	if ( ( v & 3 ) || v < nxCodeBase + 4 || v >= nxCodeEnd ) {
		return qfalse;
	}
	insn = *(const u32 *)( v - 4 );
	return ( insn & 0xFC000000u ) == 0x94000000u || ( insn & 0xFFFFFC1Fu ) == 0xD63F0000u;
}

// The target of the BL just before return address r; 0 for a BLR, a call
// through a pointer, which tells nothing of where it went.
static u64 NX_CallTarget( u64 r )
{
	u32 insn = *(const u32 *)( r - 4 );

	if ( ( insn & 0xFC000000u ) != 0x94000000u ) {
		return 0;
	}
	return r - 4 + (u64)( (s64)( (s32)( insn << 6 ) >> 6 ) * 4 );
}

// Whether a call to target can have led to code at inner: inner is in the
// function that starts at target, as far as one can tell without symbols.
static qboolean NX_Leads( u64 target, u64 inner )
{
	return target && target <= inner && inner - target < NX_PROF_FUNC_MAX;
}

static int NX_ProfAppend( u32 *frames, int n, u64 v )
{
	u32 off = (u32)( v - nxCodeBase );

	if ( n < NX_PROF_FRAMES && off != frames[n - 1] && off != frames[1] ) {
		frames[n++] = off;
	}
	return n;
}

// The stack below the last frame record, for a sample in code without frame
// pointers: the return addresses of the calls in between. Code without frame
// pointers leaves old return addresses in its locals too (from calls made
// earlier), so each word must fit the chain: the BL before it went into the
// function of the frame found before it. A call through a pointer (BLR) can't
// be checked; it is kept only once a later checked call leads into it.
static int NX_ProfScanBelow( u32 *frames, int n, const ThreadContext *ctx, u64 fp, u64 limit )
{
	const u64 *word = (const u64 *)( ctx->sp & ~(u64)7 );
	u64 known[2] = { ctx->pc.x, ctx->lr };   // the frames last found real
	u64 pending[3];                          // pointer calls since then
	int numKnown = 2, numPending = 0, w, k, hit;

	for ( w = 0; word + w < (const u64 *)fp && w < NX_PROF_WORDS && n < NX_PROF_FRAMES - 6; w++ ) {
		u64 r = word[w], target;

		if ( !NX_FollowsCall( r ) ) {
			continue;
		}
		target = NX_CallTarget( r );
		if ( !target ) {
			if ( numPending == ARRAY_LEN( pending ) ) {
				memmove( pending, pending + 1, sizeof( pending ) - sizeof( pending[0] ) );
				numPending--;
			}
			pending[numPending++] = r;
			continue;
		}
		hit = -1;
		for ( k = 0; k < numKnown; k++ ) {
			if ( NX_Leads( target, known[k] ) ) {
				hit = -2;   // straight from the last real frame: the pointer calls were old words
			}
		}
		for ( k = numPending - 1; hit == -1 && k >= 0; k-- ) {
			if ( NX_Leads( target, pending[k] ) ) {
				hit = k;
			}
		}
		if ( hit == -1 ) {
			continue;   // an old word
		}
		for ( k = 0; k <= hit; k++ ) {
			n = NX_ProfAppend( frames, n, pending[k] );
		}
		n = NX_ProfAppend( frames, n, r );
		known[0] = r;
		numKnown = 1;
		numPending = 0;
	}
	// The frame chain's first return address checks the pointer calls left.
	if ( numPending && fp + 16 <= limit && NX_FollowsCall( ( (const u64 *)fp )[1] ) ) {
		u64 target = NX_CallTarget( ( (const u64 *)fp )[1] );

		for ( hit = -1, k = numPending - 1; hit == -1 && k >= 0; k-- ) {
			if ( NX_Leads( target, pending[k] ) ) {
				hit = k;
			}
		}
		for ( k = 0; k <= hit; k++ ) {
			n = NX_ProfAppend( frames, n, pending[k] );
		}
	}
	return n;
}

// Whether pc is just after an SVC: the thread is waiting in the kernel.
static qboolean NX_AfterSvc( u64 pc )
{
	if ( ( pc & 3 ) || pc < nxCodeBase + 4 || pc >= nxCodeEnd ) {
		return qfalse;
	}
	// The saved pc of a thread in a syscall is the SVC itself or the one after it.
	return ( *(const u32 *)( pc - 4 ) & 0xFFE0001Fu ) == 0xD4000001u ||
		( pc + 4 <= nxCodeEnd && ( *(const u32 *)pc & 0xFFE0001Fu ) == 0xD4000001u );
}

static void NX_ProfAdd( int phase, int label, int waiting, const u32 *frames )
{
	u32 h = 2166136261u ^ (u32)phase ^ ( (u32)label << 8 ) ^ ( (u32)waiting << 16 );
	u32 probe;
	int i;

	for ( i = 0; i < NX_PROF_FRAMES; i++ ) {
		h = ( h ^ frames[i] ) * 16777619u;
	}
	for ( probe = 0; probe < 64; probe++ ) {
		nxProfEntry_t *e = &nxProfTable[( h + probe ) & ( NX_PROF_TABLE - 1 )];

		if ( !e->used ) {
			e->used = 1;
			e->phase = (u8)phase;
			e->label = (u8)label;
			e->waiting = (u8)waiting;
			memcpy( e->frames, frames, sizeof( e->frames ) );
			e->count = 1;
			nxProfUsed++;
			return;
		}
		if ( e->phase == phase && e->label == label && e->waiting == waiting &&
			 !memcmp( e->frames, frames, sizeof( e->frames ) ) ) {
			e->count++;
			return;
		}
	}
	nxProfDropped++;
}

static void NX_ProfSample( void )
{
	ThreadContext ctx;
	u32 frames[NX_PROF_FRAMES];
	MemoryInfo mi;
	u32 page;
	Result rc;
	int n = 0, retry, phase, label, waiting = 0;

	phase = NX_ProfPhaseIndex( (const char *)NX_StatsPhase );
	label = NX_StatsAbIndex;

	if ( R_FAILED( svcSetThreadActivity( nxMainThread, ThreadActivity_Paused ) ) ) {
		nxProfFailed++;
		return;
	}
	memset( frames, 0, sizeof( frames ) );
	rc = svcGetThreadContext3( &ctx, nxMainThread );
	for ( retry = 0; R_FAILED( rc ) && retry < 3; retry++ ) {   // still leaving its core
		svcSleepThread( 0 );
		rc = svcGetThreadContext3( &ctx, nxMainThread );
	}
	if ( R_SUCCEEDED( rc ) ) {
		if ( NX_InCode( ctx.pc.x ) ) {
			frames[0] = (u32)( ctx.pc.x - nxCodeBase );
			waiting = NX_AfterSvc( ctx.pc.x );
		}
		if ( NX_InCode( ctx.lr ) ) {
			frames[1] = (u32)( ctx.lr - nxCodeBase );
		}
		n = 2;
		if ( R_SUCCEEDED( svcQueryMemory( &mi, &page, ctx.sp ) ) && ( mi.perm & Perm_R ) ) {
			const u64 *word = (const u64 *)( ctx.sp & ~(u64)7 );
			const u64 limit = mi.addr + mi.size;
			u64 fp = ctx.fp;
			int w;

			// Code without frame pointers (Mesa, libnx) leaves x29 alone: it
			// still points at the frame of the last function with one, so
			// the calls in between, and the return into that function, are
			// only in the stack below it. (A function with a frame pointer
			// puts its frame record at the bottom of its frame: for a sample
			// in one there is little or nothing there.)
			if ( fp > ctx.sp && fp <= limit ) {
				n = NX_ProfScanBelow( frames, n, &ctx, fp, limit );
			}
			// Then the frame pointer chain: the game and the port are built
			// with frame pointers, so even deep in the driver it leads back
			// through the game's calls exactly.
			while ( n < NX_PROF_FRAMES && fp >= ctx.sp && fp + 16 <= limit && !( fp & 7 ) ) {
				const u64 *record = (const u64 *)fp;
				u64 ret = record[1];

				if ( NX_InCode( ret ) ) {
					u32 off = (u32)( ret - nxCodeBase );
					if ( off != frames[n - 1] && off != frames[1] ) {
						frames[n++] = off;
					}
				}
				if ( record[0] <= fp ) {
					break;   // the chain goes up the stack, or ends with 0
				}
				fp = record[0];
			}
			// Too short (a thread start, or code without frame pointers all
			// the way): look through the stack for return addresses.
			for ( w = 0; n < 4 && w < NX_PROF_WORDS && n < NX_PROF_FRAMES && (u64)( word + 1 ) <= limit; w++, word++ ) {
				if ( NX_FollowsCall( *word ) ) {
					u32 off = (u32)( *word - nxCodeBase );
					if ( off != frames[n - 1] && off != frames[1] ) {
						frames[n++] = off;
					}
				}
			}
		}
	}
	svcSetThreadActivity( nxMainThread, ThreadActivity_Runnable );

	if ( R_SUCCEEDED( rc ) ) {
		NX_ProfAdd( phase, label, waiting, frames );
		nxProfSamples++;
	} else {
		nxProfFailed++;
	}
}

// Writes the window's table and empties it. The main thread runs meanwhile.
static void NX_ProfWrite( FILE *f, u64 startMs, u64 endMs )
{
	int i, k;
	char labels[NX_STATS_MAX_AB][32];

	NX_StatsAbLabels( labels );
	fprintf( f, "window %lu %lu samples %u failed %u dropped %u\n", (unsigned long)startMs, (unsigned long)endMs,
		nxProfSamples, nxProfFailed, nxProfDropped );
	for ( i = 0; i < nxProfNumPhases; i++ ) {
		fprintf( f, "phase %d %s\n", i, nxProfPhases[i] );
	}
	for ( i = 0; i < NX_STATS_MAX_AB; i++ ) {
		if ( labels[i][0] ) {
			fprintf( f, "label %d %s\n", i, labels[i] );
		}
	}
	for ( i = 0; i < NX_PROF_TABLE; i++ ) {
		nxProfEntry_t *e = &nxProfTable[i];

		if ( !e->used ) {
			continue;
		}
		fprintf( f, "s %u %u %u %u", e->phase, e->label, e->waiting, e->count );
		for ( k = 0; k < NX_PROF_FRAMES; k++ ) {
			fprintf( f, " %x", e->frames[k] );
		}
		fputc( '\n', f );
		e->used = 0;
	}
	fflush( f );
	nxProfUsed = nxProfDropped = nxProfSamples = nxProfFailed = 0;
}

static void NX_ProfMain( void *arg )
{
	FILE *f = fopen( nxProfPath, "w" );
	u64 windowStart, now;

	(void)arg;
	if ( !f ) {
		return;
	}
	setvbuf( f, NULL, _IOFBF, 64 * 1024 );
	fprintf( f, "rtcprof 1 code %lx %lx period_ms %d\n", (unsigned long)nxCodeBase, (unsigned long)nxCodeEnd,
		nxProfPeriodMs );
	fflush( f );
	windowStart = armTicksToNs( armGetSystemTick() ) / 1000000;

	for ( ;; ) {
		svcSleepThread( (s64)nxProfPeriodMs * 1000000 );
		NX_ProfSample();
		now = armTicksToNs( armGetSystemTick() ) / 1000000;
		if ( now - windowStart >= NX_PROF_WINDOW * 1000 ) {
			NX_ProfWrite( f, windowStart, now );
			windowStart = now;
		}
	}
}

void NX_ProfilerStart( int periodMs )
{
	MemoryInfo info;
	u32 page;
	char *slash;
	Result rc;

	if ( periodMs <= 0 ) {
		return;
	}
	nxProfPeriodMs = periodMs;
	nxMainThread = threadGetCurHandle();   // called from the main thread
	if ( R_SUCCEEDED( svcQueryMemory( &info, &page, (u64)&NX_ProfilerStart ) ) ) {
		nxCodeBase = info.addr;
		nxCodeEnd = info.addr + info.size;
	}

	Q_strncpyz( nxProfPath, nx_settings.logFile, sizeof( nxProfPath ) - 16 );
	slash = strrchr( nxProfPath, '/' );
	if ( slash ) {
		strcpy( slash + 1, "profile.txt" );
	} else {
		Q_strncpyz( nxProfPath, "sdmc:/return-to-castle/logs/profile.txt", sizeof( nxProfPath ) );
	}

	// Above the main thread's priority (0x2C), on a core of its own; it sleeps
	// almost all the time.
	rc = threadCreate( &nxProfThread, NX_ProfMain, NULL, NULL, 0x8000, 0x2A, 2 );
	if ( R_SUCCEEDED( rc ) ) {
		rc = threadStart( &nxProfThread );
	}
	NX_LogPrintf( "[RTC-PROF] sampling the main thread every %d ms into %s: %s (code 0x%lx-0x%lx)\n",
		periodMs, nxProfPath, R_SUCCEEDED( rc ) ? "on" : "could not start", (unsigned long)nxCodeBase,
		(unsigned long)nxCodeEnd );
}
