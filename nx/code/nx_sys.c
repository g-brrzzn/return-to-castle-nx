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
//   nx_gpuClockMHz <MHz>: the GPU clock set directly (clkrst), for tests, in
//             case a configuration is accepted and the clock does not move.
//             Only the handheld clocks the system itself uses: 307.2, 384,
//             460.8. 0 puts back the clock found before, as leaving does;
//             leaving also puts back the usual configuration if one was set.
//   nx_abLabel: a label printed on every [perf] line, so one session can
//             compare states that a command script switches (A/B).

#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include <switch.h>

#include "../../SP/code/qcommon/q_shared.h"
#include "../../SP/code/qcommon/qcommon.h"

#include "nx_local.h"

extern char *fake_heap_start, *fake_heap_end;   // libnx's heap bounds

#define NX_GPU_BOOST_CONFIG 0x92220008

static qboolean nxPsm, nxTs, nxApm, nxClkrst;
static qboolean nxConfigSet;   // a configuration other than the usual one was set
static u32 nxGpuClockSaved;    // the GPU clock before nx_gpuClockMHz set one, 0 none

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

// The GPU clock straight through clkrst (hz 0: back to the one saved).
static void NX_SysGpuClock( u32 hz, qboolean log )
{
	ClkrstSession session;
	u32 before = 0, after = 0;
	Result rc = 0;

	if ( !nxClkrst || R_FAILED( clkrstOpenSession( &session, PcvModuleId_GPU, 3 ) ) ) {
		if ( log ) {
			NX_LogPrintf( "[RTC-SYS] nx_gpuClockMHz: clkrst not available\n" );
		}
		return;
	}
	clkrstGetClockRate( &session, &before );
	if ( hz ) {
		if ( !nxGpuClockSaved ) {
			nxGpuClockSaved = before;
		}
	} else {
		hz = nxGpuClockSaved;
		nxGpuClockSaved = 0;
	}
	if ( hz ) {
		rc = clkrstSetClockRate( &session, hz );
		svcSleepThread( 100000000LL );
	}
	clkrstGetClockRate( &session, &after );
	clkrstCloseSession( &session );
	if ( log ) {
		NX_LogPrintf( "[RTC-SYS] nx_gpuClockMHz: %.1f MHz asked, result 0x%x, gpu %.1f -> %.1f MHz\n",
			hz / 1e6, rc, before / 1e6, after / 1e6 );
		NX_SysLogClocks( "nx_gpuClockMHz" );
	}
}

// Leaving: what the tests changed goes back.
void NX_SysExit( void )
{
	if ( nxGpuClockSaved ) {
		NX_SysGpuClock( 0, qtrue );
	}
	if ( nxConfigSet && nxApm ) {
		apmSetPerformanceConfiguration( ApmPerformanceMode_Normal, 0x00020003 );
		NX_LogPrintf( "[RTC-SYS] exit: handheld configuration back to 0x00020003\n" );
	}
}

void NX_SysFrame( void )
{
	static int lastLog;
	static cvar_t *nx_gpuBoost, *nx_perfConfig, *nx_gpuClockMHz;
	static qboolean firstCheck = qtrue;
	int now = Sys_Milliseconds();

	if ( !nx_gpuBoost ) {
		nx_gpuBoost = Cvar_Get( "nx_gpuBoost", "0", CVAR_ARCHIVE );
		nx_perfConfig = Cvar_Get( "nx_perfConfig", "0", 0 );   // tests only: not saved
		nx_gpuClockMHz = Cvar_Get( "nx_gpuClockMHz", "0", 0 );
		nx_gpuClockMHz->modified = qfalse;
		Cvar_Get( "nx_abLabel", "-", 0 );
		nx_gpuBoost->modified = qtrue;
		nx_perfConfig->modified = qfalse;
		lastLog = now;
		NX_SysLogHealth();
		NX_SysLogClocks( "start" );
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
		int tenths = (int)( nx_gpuClockMHz->value * 10.0f + 0.5f ), i;

		nx_gpuClockMHz->modified = qfalse;
		for ( i = 0; tenths && i < ARRAY_LEN( allowed ) && allowed[i] != tenths; i++ ) {
		}
		if ( tenths && i == ARRAY_LEN( allowed ) ) {
			NX_LogPrintf( "[RTC-SYS] nx_gpuClockMHz %s: not a handheld clock (307.2, 384, 460.8), left alone\n",
				nx_gpuClockMHz->string );
		} else {
			NX_SysGpuClock( (u32)tenths * 100000u, qtrue );
		}
	}

	if ( nx_settings.sysLogSecs > 0 && now - lastLog >= nx_settings.sysLogSecs * 1000 ) {
		lastLog = now;
		NX_SysLogHealth();
		NX_SysLogClocks( "periodic" );
		NX_SysLogMemory( "periodic" );
	}
}
