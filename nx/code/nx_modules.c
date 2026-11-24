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

#define NX_DECLARE_MODULE( prefix ) \
	extern intptr_t prefix##_vmMain( intptr_t, intptr_t, intptr_t, intptr_t, \
		intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, \
		intptr_t, intptr_t ); \
	extern void prefix##_dllEntry( intptr_t (QDECL *syscallptr)( intptr_t, ... ) );

NX_DECLARE_MODULE( qagame )
NX_DECLARE_MODULE( cgame )
NX_DECLARE_MODULE( ui )

typedef struct {
	const char      *name;
	vmMainProc      vmMain;
	nxDllEntryProc  dllEntry;
} nxStaticModule_t;

static const nxStaticModule_t nxStaticModules[] = {
	{ "qagame", qagame_vmMain, qagame_dllEntry },
	{ "cgame",  cgame_vmMain,  cgame_dllEntry },
	{ "ui",     ui_vmMain,     ui_dllEntry },
};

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
		const nxStaticModule_t *m = &nxStaticModules[i];

		if ( Q_stricmp( name, m->name ) ) {
			continue;
		}

		Com_DPrintf( "Using built-in %s module\n", m->name );
		*entryPoint = m->vmMain;
		m->dllEntry( systemcalls );
		return (void *)m;
	}

	return NULL;
}
