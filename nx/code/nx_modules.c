/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors

This file is part of Return to Castle NX, a derivative of iortcw and of the
Return to Castle Wolfenstein single player GPL Source Code
(Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company).

This program is free software: you can redistribute it and/or modify it
under the terms of the GNU General Public License version 3 as published by
the Free Software Foundation, with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_modules.c -- table of the game modules linked into the executable.
//
// The Switch cannot load shared libraries, so nx/rules.mk pre-links qagame,
// cgame and ui into single objects whose only global symbols are their
// renamed entry points. VM_Create asks here first, before searching disk.

#include "../../SP/code/qcommon/q_shared.h"
#include "../../SP/code/qcommon/qcommon.h"

typedef void (*nxDllEntryProc)( intptr_t (QDECL *syscallptr)( intptr_t, ... ) );

// Entry points, and the bounds of each module's writable data and bss
// (from nx/module.ld.in).
#define NX_DECLARE_MODULE( prefix ) \
	extern intptr_t prefix##_vmMain( intptr_t, intptr_t, intptr_t, intptr_t, \
		intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, \
		intptr_t, intptr_t ); \
	extern void prefix##_dllEntry( intptr_t (QDECL *syscallptr)( intptr_t, ... ) ); \
	extern byte nx_##prefix##_data_start[], nx_##prefix##_data_end[]; \
	extern byte nx_##prefix##_bss_start[], nx_##prefix##_bss_end[];

NX_DECLARE_MODULE( qagame )
NX_DECLARE_MODULE( cgame )
NX_DECLARE_MODULE( ui )

typedef struct {
	const char      *name;
	vmMainProc      vmMain;
	nxDllEntryProc  dllEntry;
	byte            *dataStart, *dataEnd;
	byte            *bssStart, *bssEnd;
	byte            *pristineData;   // copy of the data as linked, taken at the first load
	int             loads;
} nxStaticModule_t;

#define NX_MODULE( prefix ) { #prefix, prefix##_vmMain, prefix##_dllEntry, \
	nx_##prefix##_data_start, nx_##prefix##_data_end, \
	nx_##prefix##_bss_start, nx_##prefix##_bss_end, NULL, 0 }

static nxStaticModule_t nxStaticModules[] = {
	NX_MODULE( qagame ),
	NX_MODULE( cgame ),
	NX_MODULE( ui ),
};

/*
=================
NX_ResetModuleState

A shared library starts with its data as linked and its bss zeroed every
time it is loaded. A built-in module would keep whatever its last run left
in its globals, so do the same by hand: keep a copy of the data from before
the first run, and put it back (and clear the bss) on every later load.
=================
*/
static void NX_ResetModuleState( nxStaticModule_t *m )
{
	size_t dataSize = m->dataEnd - m->dataStart;
	size_t bssSize = m->bssEnd - m->bssStart;

	if ( !m->loads ) {
		m->pristineData = malloc( dataSize );
		if ( !m->pristineData ) {
			Com_Error( ERR_FATAL, "Out of memory keeping the %s module's data (%u bytes)",
				m->name, (unsigned)dataSize );
		}
		memcpy( m->pristineData, m->dataStart, dataSize );
	} else {
		memcpy( m->dataStart, m->pristineData, dataSize );
	}
	memset( m->bssStart, 0, bssSize );

	m->loads++;
	Com_Printf( "[RTC] module %s: load %d, data %u bytes, bss %u bytes%s\n", m->name, m->loads,
		(unsigned)dataSize, (unsigned)bssSize, m->loads > 1 ? ", reset to its first state" : "" );
}

/*
=================
Sys_LoadStaticGameModule

Returns a non-NULL handle (the table entry) when the module is built in.
The handle is never unloaded: VM_Free skips Sys_UnloadDll on this platform.
=================
*/
void *Sys_LoadStaticGameModule( const char *name, vmMainProc *entryPoint,
	intptr_t (QDECL *systemcalls)( intptr_t, ... ) )
{
	int i;

	for ( i = 0; i < ARRAY_LEN( nxStaticModules ); i++ ) {
		nxStaticModule_t *m = &nxStaticModules[i];

		if ( Q_stricmp( name, m->name ) ) {
			continue;
		}

		Com_DPrintf( "Using built-in %s module\n", m->name );
		NX_ResetModuleState( m );
		*entryPoint = m->vmMain;
		m->dllEntry( systemcalls );
		return (void *)m;
	}

	return NULL;
}
