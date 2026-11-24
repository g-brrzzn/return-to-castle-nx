/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_crash.c -- writes a CPU exception to the log as offsets into the ELF.
//
// libnx calls __libnx_exception_handler on its own stack when a thread
// faults. Every address is printed as "image+0x..." so it can be read with
//   aarch64-none-elf-addr2line -f -C -i -e release/return-to-castle-nx.elf 0x...
// (the ELF is linked at 0, so the offset is the ELF address). The frame
// chain is walked through x29: nx/platform.mk keeps frame pointers on.

#include <stdio.h>
#include <string.h>
#include <switch.h>

#include "nx_local.h"

// Without these libnx would not run the handler.
u8 __nx_exception_stack[0x8000] __attribute__(( aligned( 16 ) ));
u64 __nx_exception_stack_size = sizeof( __nx_exception_stack );
u32 __nx_exception_ignoredebug = 1;   // also when a debugger is attached

static u64 nxImageBase, nxImageEnd;

static void NX_FindImage( void )
{
	MemoryInfo info;
	u32 page;

	if ( nxImageBase ) {
		return;
	}
	// The region holding our own code starts at the image base (.text first).
	if ( R_SUCCEEDED( svcQueryMemory( &info, &page, (u64)&NX_FindImage ) ) ) {
		nxImageBase = info.addr;
		nxImageEnd = info.addr + info.size;
	}
}

void NX_CrashLogImageBase( void )
{
	NX_FindImage();
	NX_LogPrintf( "[RTC] image base 0x%lx, size 0x%lx\n", nxImageBase, nxImageEnd - nxImageBase );
}

static void NX_FormatAddress( char *out, size_t size, u64 addr )
{
	if ( nxImageBase && addr >= nxImageBase && addr < nxImageEnd ) {
		snprintf( out, size, "0x%lx (image+0x%lx)", addr, addr - nxImageBase );
	} else {
		snprintf( out, size, "0x%lx", addr );
	}
}

static bool NX_Readable( u64 addr, u64 size )
{
	MemoryInfo info;
	u32 page;

	if ( !addr || ( addr & 7 ) ) {
		return false;
	}
	if ( R_FAILED( svcQueryMemory( &info, &page, addr ) ) ) {
		return false;
	}
	return ( info.perm & Perm_R ) && addr + size <= info.addr + info.size;
}

static const char *NX_ExceptionName( u32 desc )
{
	switch ( desc ) {
	case ThreadExceptionDesc_InstructionAbort: return "instruction abort";
	case ThreadExceptionDesc_MisalignedPC:     return "misaligned PC";
	case ThreadExceptionDesc_MisalignedSP:     return "misaligned SP";
	case ThreadExceptionDesc_SError:           return "SError";
	case ThreadExceptionDesc_BadSVC:           return "bad SVC";
	case ThreadExceptionDesc_Trap:             return "trap";
	case ThreadExceptionDesc_Other:            return "data abort / other";
	default:                                   return "unknown";
	}
}

void __libnx_exception_handler( ThreadExceptionDump *ctx )
{
	char a[64], b[64];
	u64 fp;
	int i;

	NX_FindImage();

	NX_FormatAddress( a, sizeof( a ), ctx->pc.x );
	NX_LogPrintf( "\n[RTC-CRASH] %s (desc 0x%x), pc %s\n", NX_ExceptionName( ctx->error_desc ), ctx->error_desc, a );

	NX_FormatAddress( a, sizeof( a ), ctx->lr.x );
	NX_LogPrintf( "[RTC-CRASH] lr %s sp 0x%lx fp 0x%lx far 0x%lx esr 0x%x\n",
		a, ctx->sp.x, ctx->fp.x, ctx->far.x, ctx->esr );
	NX_LogPrintf( "[RTC-CRASH] image base 0x%lx\n", nxImageBase );

	for ( i = 0; i < 29; i += 2 ) {
		if ( i + 1 < 29 ) {
			NX_FormatAddress( a, sizeof( a ), ctx->cpu_gprs[i].x );
			NX_FormatAddress( b, sizeof( b ), ctx->cpu_gprs[i + 1].x );
			NX_LogPrintf( "[RTC-CRASH] x%-2d %-36s x%-2d %s\n", i, a, i + 1, b );
		} else {
			NX_FormatAddress( a, sizeof( a ), ctx->cpu_gprs[i].x );
			NX_LogPrintf( "[RTC-CRASH] x%-2d %s\n", i, a );
		}
	}

	// Frame chain: [fp] = previous fp, [fp + 8] = return address.
	fp = ctx->fp.x;
	for ( i = 0; i < 32 && NX_Readable( fp, 16 ); i++ ) {
		u64 *frame = (u64 *)fp;

		NX_FormatAddress( a, sizeof( a ), frame[1] );
		NX_LogPrintf( "[RTC-CRASH] frame %2d %s\n", i, a );
		if ( frame[0] <= fp ) {
			break;
		}
		fp = frame[0];
	}

	NX_LogPrintf( "[RTC-CRASH] end\n" );
	NX_LogFlush();
	NX_LogClose();
}
