/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_sys.c -- the console's state in the log, and two switches for tests.
//
//   [RTC-SYS] at start: applet type, cores, memory, operation and performance
//             mode, performance configuration, firmware.
//   [RTC-MEM] process memory used/total, the newlib heap, the engine's hunk:
//             every RTC_SYS_LOG seconds, and when a map loads.
//   [RTC-SYS] battery and temperatures every RTC_SYS_LOG seconds.
//
//   nx_gpuBoost 1: in handheld mode, the system's own 0x92220008 performance
//             configuration (GPU 460.8 MHz, memory 1331.2 MHz instead of a
//             homebrew's 307.2 MHz GPU). Costs battery and heat. From
//             recomp-playbook guide 07. Off by default.
//   nx_perfConfig <hex>: any handheld performance configuration, for tests
//             (0: none set; it wins over nx_gpuBoost). The ones that matter:
//               0x00020003  GPU 307.2 MHz, memory 1331.2 MHz (a homebrew's default)
//               0x00020001  GPU 307.2 MHz, memory 1600 MHz
//               0x00020004  GPU 384 MHz,   memory 1331.2 MHz
//               0x92220008  GPU 460.8 MHz, memory 1331.2 MHz
//               0x92220007  GPU 460.8 MHz, memory 1600 MHz
//   [RTC-CLOCK] the clocks the system really runs (clkrst), at start, after
//             every change and every RTC_SYS_LOG seconds: whether a
//             configuration took effect, not only that it was accepted.
//   nx_gpuClockMHz <MHz>: the GPU clock set directly (clkrst), for tests.
//             Only the handheld clocks the system itself uses: 307.2, 384,
//             460.8. 0 puts back the clock found before, as leaving does;
//             leaving also puts back the usual configuration if one was set.
//   nx_cpuClockMHz <MHz>: the same for the CPU: 1020, 1224, 1785.
//   nx_cpuBoost: the system's CPU boost (appletSetCpuBoostMode FastLoad,
//             CPU 1785 MHz) while something loads: from the start to the main
//             menu (with the video restart of the first frames), each server
//             map load, the client from connecting to its first frame in game,
//             cgame's loads and every video restart (nx_applet.c). It is a
//             configuration of its own (0x9222000A: GPU 76.8 MHz) that wins
//             over any other, so it must not stay on in play: up to kit5 it
//             did, and the GPU ran at 76.8 MHz (30 fps at 720p; 60 with the
//             GPU at 460.8). 1 while loading (default), 0 never, 2 always.
//   nx_abLabel: a label printed on every [perf] line, so one session can
//             compare states that a command script switches (A/B).

#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <switch.h>

#include "../../SP/code/qcommon/q_shared.h"
#include "../../SP/code/qcommon/qcommon.h"

#include "nx_local.h"

extern char *fake_heap_start, *fake_heap_end;   // libnx's heap bounds

#define NX_GPU_BOOST_CONFIG 0x92220008

static qboolean nxPsm, nxTs, nxApm, nxClkrst;
static qboolean nxConfigSet;   // a configuration other than the usual one was set
static u32 nxGpuClockSaved;    // the GPU clock before nx_gpuClockMHz set one, 0 none
static u32 nxCpuClockSaved;    // the same for nx_cpuClockMHz

// Can the game run a thread on core 3, the system's? The process core mask
// (logged at start) is 0x7 on a console in application mode; this asks the
// kernel directly, once, for the log line [RTC-SYS] core 3.
static volatile int nxCore3Ran;

static void NX_Core3Main( void *arg )
{
	(void)arg;
	nxCore3Ran = svcGetCurrentProcessorNumber() + 1;
}

static void NX_SysProbeCore3( void )
{
	Thread t;
	Result rc = threadCreate( &t, NX_Core3Main, NULL, NULL, 0x4000, 0x2C, 3 );
	Result rcStart = 0;

	if ( R_SUCCEEDED( rc ) ) {
		rcStart = threadStart( &t );
		if ( R_SUCCEEDED( rcStart ) ) {
			threadWaitForExit( &t );
		}
		threadClose( &t );
	}
	if ( R_SUCCEEDED( rc ) && R_SUCCEEDED( rcStart ) ) {
		NX_LogPrintf( "[RTC-SYS] core 3: a thread ran there (on core %d)\n", nxCore3Ran - 1 );
	} else {
		NX_LogPrintf( "[RTC-SYS] core 3: not for the game (thread create 0x%x, start 0x%x)\n", rc, rcStart );
	}
}

// The console's local time. newlib's localtime() has no time zone here (no TZ), so it gives UTC: the Save page's
// automatic name read 00:13 at 21:13. The time service knows the console's own zone rule.
int NX_LocalTime( qtime_t *q )
{
	u64 now = 0;
	TimeCalendarTime cal;
	TimeCalendarAdditionalInfo info;

	if ( R_FAILED( timeGetCurrentTime( TimeType_UserSystemClock, &now ) ) ) {
		return 0;
	}
	if ( R_FAILED( timeToCalendarTimeWithMyRule( now, &cal, &info ) ) ) {
		return 0;
	}
	q->tm_sec = cal.second;
	q->tm_min = cal.minute;
	q->tm_hour = cal.hour;
	q->tm_mday = cal.day;
	q->tm_mon = cal.month - 1;
	q->tm_year = cal.year - 1900;
	q->tm_wday = info.wday;
	q->tm_yday = info.yday;
	q->tm_isdst = info.DST;
	return 1;
}

static void NX_SysLogTime( void )
{
	qtime_t q;
	time_t t = time( NULL );
	struct tm *u = gmtime( &t );

	if ( NX_LocalTime( &q ) ) {
		NX_LogPrintf( "[RTC-TIME] local %04d-%02d-%02d %02d:%02d, UTC %02d:%02d\n", q.tm_year + 1900, q.tm_mon + 1,
			q.tm_mday, q.tm_hour, q.tm_min, u ? u->tm_hour : -1, u ? u->tm_min : -1 );
	} else {
		NX_LogPrintf( "[RTC-TIME] local time not available, saves use UTC\n" );
	}
}

static const char *NX_AppletTypeName( AppletType type )
{
	switch ( type ) {
	case AppletType_Application:       return "application (title or forwarder: full memory)";
	case AppletType_SystemApplication: return "system application";
	case AppletType_LibraryApplet:     return "library applet (Homebrew Menu from the album: limited memory)";
	case AppletType_OverlayApplet:     return "overlay applet";
	case AppletType_SystemApplet:      return "system applet";
	default:                           return "unknown";
	}
}

void NX_SysLogStart( void )
{
	u64 coreMask = 0, total = 0, used = 0;
	u32 perfConfig = 0;
	SetSysFirmwareVersion fw;
	ApmPerformanceMode perfMode;

	svcGetInfo( &coreMask, InfoType_CoreMask, CUR_PROCESS_HANDLE, 0 );
	svcGetInfo( &total, InfoType_TotalMemorySize, CUR_PROCESS_HANDLE, 0 );
	svcGetInfo( &used, InfoType_UsedMemorySize, CUR_PROCESS_HANDLE, 0 );

	NX_LogPrintf( "[RTC-SYS] applet type: %s\n", NX_AppletTypeName( appletGetAppletType() ) );
	NX_LogPrintf( "[RTC-SYS] cores mask 0x%lx, process memory %lu MB (libnx takes it all for the heap at start)\n",
		coreMask, total >> 20 );
	NX_LogPrintf( "[RTC-SYS] heap %lu MB: everything the game, Mesa and the GPU allocate comes from it\n",
		(unsigned long)( fake_heap_end - fake_heap_start ) >> 20 );
	NX_SysProbeCore3();
	NX_SysLogTime();

	if ( R_SUCCEEDED( setsysInitialize() ) ) {
		if ( R_SUCCEEDED( setsysGetFirmwareVersion( &fw ) ) ) {
			NX_LogPrintf( "[RTC-SYS] firmware %s\n", fw.display_version );
		}
		setsysExit();
	}

	nxApm = R_SUCCEEDED( apmInitialize() );
	perfMode = appletGetPerformanceMode();
	if ( nxApm && R_SUCCEEDED( apmGetPerformanceConfiguration( perfMode, &perfConfig ) ) ) {
		NX_LogPrintf( "[RTC-SYS] performance mode %d (%s), configuration 0x%08x\n", perfMode,
			perfMode == ApmPerformanceMode_Boost ? "docked" : "handheld", perfConfig );
	}

	nxPsm = R_SUCCEEDED( psmInitialize() );
	nxTs = R_SUCCEEDED( tsInitialize() );
	nxClkrst = R_SUCCEEDED( clkrstInitialize() );
}

// The clocks the system really runs.
static void NX_SysLogClocks( const char *why )
{
	static const struct { PcvModuleId id; const char *name; } modules[] = {
		{ PcvModuleId_CpuBus, "cpu" }, { PcvModuleId_GPU, "gpu" }, { PcvModuleId_EMC, "memory" },
	};
	char line[160];
	int i, len;

	if ( !nxClkrst ) {
		NX_LogPrintf( "[RTC-CLOCK] %s: clkrst not available\n", why );
		return;
	}
	len = Com_sprintf( line, sizeof( line ), "[RTC-CLOCK] %s:", why );
	for ( i = 0; i < ARRAY_LEN( modules ); i++ ) {
		ClkrstSession session;
		u32 hz = 0;

		if ( R_SUCCEEDED( clkrstOpenSession( &session, modules[i].id, 3 ) ) ) {
			clkrstGetClockRate( &session, &hz );
			clkrstCloseSession( &session );
		}
		len += Com_sprintf( line + len, sizeof( line ) - len, " %s %.1f MHz", modules[i].name, hz / 1e6 );
	}
	NX_LogPrintf( "%s\n", line );
}

void NX_SysLogMemory( const char *why )
{
	u64 total = 0, used = 0;
	struct mallinfo mi = mallinfo();

	svcGetInfo( &total, InfoType_TotalMemorySize, CUR_PROCESS_HANDLE, 0 );
	svcGetInfo( &used, InfoType_UsedMemorySize, CUR_PROCESS_HANDLE, 0 );

	(void)used;
	(void)total;
	NX_LogPrintf( "[RTC-MEM] %s: heap in use %d MB of %lu MB (arena %d MB), hunk free %d MB\n", why,
		(int)( mi.uordblks >> 20 ), (unsigned long)( fake_heap_end - fake_heap_start ) >> 20, (int)( mi.arena >> 20 ),
		com_fullyInitialized ? Hunk_MemoryRemaining() >> 20 : -1 );
}

static void NX_SysLogHealth( void )
{
	u32 battery = 0;
	s32 pcb = 0, soc = 0;
	PsmChargerType charger = PsmChargerType_Unconnected;

	if ( nxPsm ) {
		psmGetBatteryChargePercentage( &battery );
		psmGetChargerType( &charger );
	}
	if ( nxTs ) {
		tsGetTemperature( TsLocation_Internal, &pcb );
		tsGetTemperature( TsLocation_External, &soc );
	}
	NX_LogPrintf( "[RTC-SYS] battery %u%% (charger %d), temperature pcb %d C soc %d C\n",
		battery, charger, pcb, soc );
}

// Sets the handheld performance configuration (0x00020003 is the usual one).
static void NX_SysSetConfig( const char *why, u32 wanted )
{
	u32 config = 0;
	Result rc;

	if ( !nxApm ) {
		NX_LogPrintf( "[RTC-SYS] %s: apm not available\n", why );
		return;
	}
	rc = apmSetPerformanceConfiguration( ApmPerformanceMode_Normal, wanted );
	apmGetPerformanceConfiguration( ApmPerformanceMode_Normal, &config );
	nxConfigSet = wanted != 0x00020003;
	NX_LogPrintf( "[RTC-SYS] %s: 0x%08x, result 0x%x, handheld configuration now 0x%08x\n", why, wanted, rc, config );
	svcSleepThread( 100000000LL );   // the call returns before the clocks move
	NX_SysLogClocks( why );
}

// A clock straight through clkrst (hz 0: back to the one saved).
static void NX_SysSetClock( PcvModuleId module, const char *cvar, u32 hz, u32 *saved, qboolean log )
{
	ClkrstSession session;
	u32 before = 0, after = 0;
	Result rc = 0;

	if ( !nxClkrst || R_FAILED( clkrstOpenSession( &session, module, 3 ) ) ) {
		if ( log ) {
			NX_LogPrintf( "[RTC-SYS] %s: clkrst not available\n", cvar );
		}
		return;
	}
	clkrstGetClockRate( &session, &before );
	if ( hz ) {
		if ( !*saved ) {
			*saved = before;
		}
	} else {
		hz = *saved;
		*saved = 0;
	}
	if ( hz ) {
		rc = clkrstSetClockRate( &session, hz );
		svcSleepThread( 100000000LL );
	}
	clkrstGetClockRate( &session, &after );
	clkrstCloseSession( &session );
	if ( log ) {
		NX_LogPrintf( "[RTC-SYS] %s: %.1f MHz asked, result 0x%x, %.1f -> %.1f MHz\n",
			cvar, hz / 1e6, rc, before / 1e6, after / 1e6 );
		NX_SysLogClocks( cvar );
	}
}

// A test clock cvar: only the values in `allowed` (tenths of a MHz), 0 puts back.
static void NX_SysClockCvar( cvar_t *cv, PcvModuleId module, const int *allowed, int numAllowed,
	const char *names, u32 *saved )
{
	int tenths = (int)( cv->value * 10.0f + 0.5f ), i;

	cv->modified = qfalse;
	for ( i = 0; tenths && i < numAllowed && allowed[i] != tenths; i++ ) {
	}
	if ( tenths && i == numAllowed ) {
		NX_LogPrintf( "[RTC-SYS] %s %s: not one of %s, left alone\n", cv->name, cv->string, names );
	} else {
		NX_SysSetClock( module, cv->name, (u32)tenths * 100000u, saved, qtrue );
	}
}

// The system's CPU boost, on only while something loads (nx_cpuBoost).
static int nxLoadDepth;         // loads under way (the start counts as one, until the main menu)
static int nxBoostOn = -1;
static cvar_t *nx_cpuBoost;

static void NX_SysApplyBoost( const char *why )
{
	int mode = nx_cpuBoost ? nx_cpuBoost->integer : 1;
	int want = mode == 2 || ( mode == 1 && nxLoadDepth > 0 );

	if ( want == nxBoostOn ) {
		return;
	}
	nxBoostOn = want;
	appletSetCpuBoostMode( want ? ApmCpuBoostMode_FastLoad : ApmCpuBoostMode_Normal );
	if ( com_fullyInitialized ) {
		NX_LogPrintf( "[RTC-SYS] cpu boost %s (%s)\n", want ? "on" : "off", why );
	}
}

void NX_SysLoadBegin( const char *why )
{
	nxLoadDepth++;
	NX_SysApplyBoost( why );
}

void NX_SysLoadEnd( const char *why )
{
	if ( nxLoadDepth > 0 ) {
		nxLoadDepth--;
	}
	NX_SysApplyBoost( why );
}

// The two loads: the server's map and the client's cgame (models, sounds, shaders).
void __real_SV_SpawnServer( char *server, qboolean killBots );
void __real_CL_InitCGame( void );

void __wrap_SV_SpawnServer( char *server, qboolean killBots )
{
	NX_SysLoadBegin( "server map load" );
	__real_SV_SpawnServer( server, killBots );
	NX_SysLoadEnd( "server map loaded" );
}

void __wrap_CL_InitCGame( void )
{
	NX_SysLoadBegin( "client load" );
	__real_CL_InitCGame();
	NX_SysLoadEnd( "client loaded" );
}

// While a map loads, cgame and the client redraw the loading screen after each
// thing they load, and each redraw ends in a swap that waits for the screen's
// next refresh (up to 16.7 ms). nx_loadDrawMs: at most one redraw per that many
// ms while loading; 0 draws every one (iortcw's way).
int NX_ClientLoading( void );
void __real_SCR_UpdateScreen( void );
static int nxLoadDrawn, nxLoadSkipped;

// The pk3 read-ahead thread (SP/code/zlib-1.2.11/ioapi.c): off by default, nx_pakPrefetch 1 turns it on.
extern int nx_pakPrefetch;
void NX_PakPrefetchStats( unsigned *asked, unsigned *used, unsigned *waited );
// Small files read small (ioapi.c): nx_pakSmallRead 0 reads 64 KB at each header.
extern int nx_pakSmallRead;
void NX_PakSmallReadStats( unsigned *reads, unsigned *kb );

void __wrap_SCR_UpdateScreen( void )
{
	static cvar_t *nx_loadDrawMs;
	static int last;
	int now;

	if ( !nx_loadDrawMs ) {
		nx_loadDrawMs = Cvar_Get( "nx_loadDrawMs", "100", CVAR_ARCHIVE );
	}
	// Only while the client loads: the boost's load depth also covers the first
	// frames in game, which must not be held back.
	if ( NX_ClientLoading() && nx_loadDrawMs->integer > 0 && com_fullyInitialized ) {
		now = Sys_Milliseconds();
		if ( now - last >= 0 && now - last < nx_loadDrawMs->integer ) {
			nxLoadSkipped++;
			return;
		}
		last = now;
		nxLoadDrawn++;
	}
	__real_SCR_UpdateScreen();
}

// Leaving: what the tests changed goes back.
void NX_SysExit( void )
{
	if ( nxGpuClockSaved ) {
		NX_SysSetClock( PcvModuleId_GPU, "nx_gpuClockMHz", 0, &nxGpuClockSaved, qtrue );
	}
	if ( nxCpuClockSaved ) {
		NX_SysSetClock( PcvModuleId_CpuBus, "nx_cpuClockMHz", 0, &nxCpuClockSaved, qtrue );
	}
	if ( nxConfigSet && nxApm ) {
		apmSetPerformanceConfiguration( ApmPerformanceMode_Normal, 0x00020003 );
		NX_LogPrintf( "[RTC-SYS] exit: handheld configuration back to 0x00020003\n" );
	}
	appletSetCpuBoostMode( ApmCpuBoostMode_Normal );
}

void NX_SysFrame( void )
{
	static int lastLog;
	static cvar_t *nx_gpuBoost, *nx_perfConfig, *nx_gpuClockMHz, *nx_cpuClockMHz, *nx_pakPrefetchCvar, *nx_pakSmallReadCvar;
	static cvar_t *nx_texStageCvar;
	static qboolean firstCheck = qtrue;
	int now = Sys_Milliseconds();

	if ( !nx_gpuBoost ) {
		nx_gpuBoost = Cvar_Get( "nx_gpuBoost", "0", CVAR_ARCHIVE );
		nx_perfConfig = Cvar_Get( "nx_perfConfig", "0", 0 );   // tests only: not saved
		nx_gpuClockMHz = Cvar_Get( "nx_gpuClockMHz", "0", 0 );
		nx_cpuClockMHz = Cvar_Get( "nx_cpuClockMHz", "0", 0 );
		nx_cpuBoost = Cvar_Get( "nx_cpuBoost", "1", 0 );
		nx_pakPrefetchCvar = Cvar_Get( "nx_pakPrefetch", "0", CVAR_ARCHIVE );
		nx_pakSmallReadCvar = Cvar_Get( "nx_pakSmallRead", "1", CVAR_ARCHIVE );
		nx_texStageCvar = Cvar_Get( "nx_texStage", "1", CVAR_ARCHIVE );
		nx_gpuClockMHz->modified = qfalse;
		nx_cpuClockMHz->modified = qfalse;
		nx_cpuBoost->modified = qfalse;
		Cvar_Get( "nx_abLabel", "-", 0 );
		nx_gpuBoost->modified = qtrue;
		nx_perfConfig->modified = qfalse;
		lastLog = now;
		NX_SysLogHealth();
		NX_SysLogClocks( "start (cpu boost on)" );
	}
	nx_pakPrefetch = nx_pakPrefetchCvar->integer;
	nx_pakSmallRead = nx_pakSmallReadCvar->integer;
	nx_texStage = nx_texStageCvar->integer;

	{
		// The whole of a map's load on the client's side: kit6 had the boost
		// only in SV_SpawnServer and CL_InitCGame, and the UI's restart and the
		// file reads between them ran at 1020 MHz (forest 24.5 -> 33 s). The
		// CPU clock is the whole CPU's, the system's file service too.
		//
		// The client's first frames in game still load (cgame registers what
		// it draws first): kit8 had 0.3-0.8 s frames after the boost went off at
		// the first frame in game, before the pregame screen showed. The boost
		// now stays until 15 frames in a row take under 40 ms, at most 4 s.
		static int clientLoading, settling, settleStart, settleGood, lastFrame;
		int loading = NX_ClientLoading();

		if ( loading != clientLoading ) {
			clientLoading = loading;
			if ( loading ) {
				if ( settling ) {
					settling = 0;   // a new load before the last one settled: keep its boost
				} else {
					NX_FsCensusReport( "before load" );
					NX_SysLoadBegin( "client connecting" );
				}
			} else {
				settling = 1;
				settleStart = now;
				settleGood = 0;
				NX_LogPrintf( "[RTC-SYS] client in game: boost until its frames settle\n" );
			}
		} else if ( settling ) {
			settleGood = ( now - lastFrame < 40 ) ? settleGood + 1 : 0;
			if ( settleGood >= 15 || now - settleStart > 4000 ) {
				settling = 0;
				NX_SysLoadEnd( va( "client settled after %d ms", now - settleStart ) );
				NX_FsCensusReport( "load" );
				NX_LogPrintf( "[RTC-LOAD] loading screen: %d redraws, %d skipped (nx_loadDrawMs)\n",
					nxLoadDrawn, nxLoadSkipped );
				{
					unsigned asked, used, waited;
					NX_PakPrefetchStats( &asked, &used, &waited );
					NX_LogPrintf( "[RTC-LOAD] pk3 read ahead (nx_pakPrefetch %d): %u blocks of 256 KB asked, %u used, "
						"%u of them waited for\n", nx_pakPrefetch, asked, used, waited );
				}
				{
					unsigned reads, kb;
					NX_PakSmallReadStats( &reads, &kb );
					NX_LogPrintf( "[RTC-LOAD] small reads (nx_pakSmallRead %d): %u headers read in %u KB instead of %u KB\n",
						nx_pakSmallRead, reads, kb, reads * 64 );
				}
				NX_TexStageTrim( "load settled" );
				nxLoadDrawn = nxLoadSkipped = 0;
			}
		}
		lastFrame = now;
	}

	if ( nx_cpuBoost->modified ) {
		nx_cpuBoost->modified = qfalse;
		NX_SysApplyBoost( "nx_cpuBoost" );
		svcSleepThread( 100000000LL );
		NX_SysLogClocks( "nx_cpuBoost" );
	}

	if ( nx_gpuBoost->modified || nx_perfConfig->modified ) {
		u32 config = (u32)strtoul( nx_perfConfig->string, NULL, 16 );

		nx_gpuBoost->modified = qfalse;
		nx_perfConfig->modified = qfalse;
		if ( config ) {
			NX_SysSetConfig( "nx_perfConfig", config );
		} else if ( nx_gpuBoost->integer || !firstCheck ) {
			NX_SysSetConfig( "nx_gpuBoost", nx_gpuBoost->integer ? NX_GPU_BOOST_CONFIG : 0x00020003 );
		}
		firstCheck = qfalse;
	}

	if ( nx_gpuClockMHz->modified ) {
		static const int allowed[] = { 3072, 3840, 4608 };   // tenths of a MHz
		NX_SysClockCvar( nx_gpuClockMHz, PcvModuleId_GPU, allowed, ARRAY_LEN( allowed ),
			"the handheld GPU clocks (307.2, 384, 460.8)", &nxGpuClockSaved );
	}
	if ( nx_cpuClockMHz->modified ) {
		static const int allowed[] = { 10200, 12240, 17850 };
		NX_SysClockCvar( nx_cpuClockMHz, PcvModuleId_CpuBus, allowed, ARRAY_LEN( allowed ),
			"the system's CPU clocks (1020, 1224, 1785)", &nxCpuClockSaved );
	}

	if ( nx_settings.sysLogSecs > 0 && now - lastLog >= nx_settings.sysLogSecs * 1000 ) {
		lastLog = now;
		NX_SysLogHealth();
		NX_SysLogClocks( "periodic" );
		NX_SysLogMemory( "periodic" );
	}
}
