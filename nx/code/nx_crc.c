/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_crc.c -- zlib's crc32 on the processor's CRC32 instructions.
//
// unzip.c checks every file it reads from a pk3 with zlib's crc32, a table
// lookup a byte (crc32_little): 161 samples of the kit13 profile of two loads
// (~0.16 s a load), most of it under textures, models and the map. ARMv8's
// CRC32 instructions compute the same polynomial (0xEDB88320, the zip one,
// not CRC-32C) eight bytes at a time. Same result, bit for bit: a self-check at
// the first call compares both on a test buffer and keeps zlib's if they differ.
//
// --wrap=crc32 (all callers are in other objects: unzip.c, inflate.c).

#include <arm_acle.h>
#include <stdint.h>
#include <string.h>

#include "nx_local.h"

unsigned long __real_crc32( unsigned long crc, const unsigned char *buf, unsigned int len );

static unsigned long NX_Crc32Hw( unsigned long crc, const unsigned char *buf, unsigned int len )
{
	uint32_t c = ~(uint32_t)crc;

	while ( len && ( (uintptr_t)buf & 7 ) ) {
		c = __crc32b( c, *buf++ );
		len--;
	}
	while ( len >= 32 ) {
		uint64_t a, b, d, e;
		memcpy( &a, buf, 8 );
		memcpy( &b, buf + 8, 8 );
		memcpy( &d, buf + 16, 8 );
		memcpy( &e, buf + 24, 8 );
		c = __crc32d( c, a );
		c = __crc32d( c, b );
		c = __crc32d( c, d );
		c = __crc32d( c, e );
		buf += 32;
		len -= 32;
	}
	while ( len >= 8 ) {
		uint64_t a;
		memcpy( &a, buf, 8 );
		c = __crc32d( c, a );
		buf += 8;
		len -= 8;
	}
	while ( len-- ) {
		c = __crc32b( c, *buf++ );
	}
	return (unsigned long)~c;
}

static int nxCrcState;   // 0 unchecked, 1 the instructions, -1 zlib's

unsigned long __wrap_crc32( unsigned long crc, const unsigned char *buf, unsigned int len )
{
	if ( !buf ) {
		return 0;   // zlib: crc32(x, NULL, n) is the starting value
	}
	if ( !nxCrcState ) {
		unsigned char test[203];
		unsigned long a, b;
		unsigned int i;

		for ( i = 0; i < sizeof( test ); i++ ) {
			test[i] = (unsigned char)( i * 151u + 7u );
		}
		a = __real_crc32( __real_crc32( 0, NULL, 0 ), test + 1, sizeof( test ) - 1 );
		b = NX_Crc32Hw( 0, test + 1, sizeof( test ) - 1 );
		nxCrcState = ( a == b ) ? 1 : -1;
		NX_LogPrintf( "[RTC] crc32: %s (self-check %08lx %08lx)\n",
			nxCrcState > 0 ? "CRC32 instructions" : "zlib's table, the instructions differ", a, b );
	}
	if ( nxCrcState < 0 ) {
		return __real_crc32( crc, buf, len );
	}
	return NX_Crc32Hw( crc, buf, len );
}
