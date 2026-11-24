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
//   nx_abLabel: a label printed on every [perf] line, so one session can
//             compare states that a command script switches (A/B).

#include <malloc.h>
#include <string.h>
#include <switch.h>

#include "../../SP/code/qcommon/q_shared.h"
#include "../../SP/code/qcommon/qcommon.h"

#include "nx_local.h"

extern char *fake_heap_start, *fake_heap_end;   // libnx's heap bounds

#define NX_GPU_BOOST_CONFIG 0x92220008

static qboolean nxPsm, nxTs, nxApm;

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
		mi.uordblks >> 20, (unsigned long)( fake_heap_end - fake_heap_start ) >> 20, mi.arena >> 20,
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

static void NX_SysGpuBoost( qboolean on )
{
	u32 config = 0;
	Result rc;

	if ( !nxApm ) {
		NX_LogPrintf( "[RTC-SYS] nx_gpuBoost: apm not available\n" );
		return;
	}
	// Off: back to 0x00020003, the usual handheld configuration (GPU 307.2 MHz).
	rc = apmSetPerformanceConfiguration( ApmPerformanceMode_Normal, on ? NX_GPU_BOOST_CONFIG : 0x00020003 );
	apmGetPerformanceConfiguration( ApmPerformanceMode_Normal, &config );
	NX_LogPrintf( "[RTC-SYS] nx_gpuBoost %d: result 0x%x, handheld configuration now 0x%08x\n", on, rc, config );
}

void NX_SysFrame( void )
{
	static int lastLog;
	static cvar_t *nx_gpuBoost;
	static qboolean firstCheck = qtrue;
	int now = Sys_Milliseconds();

	if ( !nx_gpuBoost ) {
		nx_gpuBoost = Cvar_Get( "nx_gpuBoost", "0", CVAR_ARCHIVE );
		Cvar_Get( "nx_abLabel", "-", 0 );
		nx_gpuBoost->modified = qtrue;
		lastLog = now;
		NX_SysLogHealth();
	}

	if ( nx_gpuBoost->modified ) {
		nx_gpuBoost->modified = qfalse;
		if ( nx_gpuBoost->integer || !firstCheck ) {
			NX_SysGpuBoost( nx_gpuBoost->integer != 0 );
		}
		firstCheck = qfalse;
	}

	if ( nx_settings.sysLogSecs > 0 && now - lastLog >= nx_settings.sysLogSecs * 1000 ) {
		lastLog = now;
		NX_SysLogHealth();
		NX_SysLogMemory( "periodic" );
	}
}
