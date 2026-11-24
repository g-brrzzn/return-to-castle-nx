/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_textinput.c -- the Switch's software keyboard for the menus' text fields.
//
// ui_shared.c calls NX_TextInput when a text field is clicked (for example the
// name of a saved game). It blocks while the system keyboard is up.
// RTC_SWKBD_TEXT in env.txt answers without showing the keyboard, so scripted
// tests can type.

#include <string.h>
#include <switch.h>

#include "nx_local.h"

typedef int qboolean;

qboolean NX_TextInput( const char *initial, char *out, int outSize, int maxChars, qboolean numeric )
{
	SwkbdConfig kbd;
	char result[256];
	Result rc;

	if ( outSize <= 0 ) {
		return 0;
	}

	if ( nx_settings.swkbdText[0] ) {
		strncpy( out, nx_settings.swkbdText, outSize - 1 );
		out[outSize - 1] = '\0';
		NX_LogPrintf( "[RTC-SWKBD] scripted text \"%s\"\n", out );
		return 1;
	}

	rc = swkbdCreate( &kbd, 0 );
	if ( R_FAILED( rc ) ) {
		NX_LogPrintf( "[RTC-SWKBD] swkbdCreate failed: 0x%x\n", rc );
		return 0;
	}

	swkbdConfigMakePresetDefault( &kbd );
	swkbdConfigSetInitialText( &kbd, initial ? initial : "" );
	if ( maxChars > 0 && maxChars < (int)sizeof( result ) ) {
		swkbdConfigSetStringLenMax( &kbd, maxChars );
	}
	if ( numeric ) {
		swkbdConfigSetType( &kbd, SwkbdType_NumPad );
	}

	result[0] = '\0';
	rc = swkbdShow( &kbd, result, sizeof( result ) );
	swkbdClose( &kbd );

	if ( R_FAILED( rc ) ) {
		// Also the result when the player cancels.
		NX_LogPrintf( "[RTC-SWKBD] closed without text (0x%x)\n", rc );
		return 0;
	}

	strncpy( out, result, outSize - 1 );
	out[outSize - 1] = '\0';
	NX_LogPrintf( "[RTC-SWKBD] \"%s\"\n", out );
	return 1;
}
