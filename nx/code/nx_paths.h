/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

#ifndef NX_PATHS_H
#define NX_PATHS_H

// Where players copy their own game files: sdmc:/return-to-castle/main/pak*.pk3
#define NX_DATA_DIR "sdmc:/return-to-castle"

// SDL's own "Switch Controller" entry with a/b and x/y swapped (by label).
#define NX_SDL_PAD_MAPPING "000038f853776974636820436f6e7400,Switch Controller," \
	"a:b0,b:b1,x:b2,y:b3,back:b11,start:b10,leftshoulder:b6,rightshoulder:b7," \
	"lefttrigger:b8,righttrigger:b9,leftstick:b4,rightstick:b5," \
	"dpup:b13,dpdown:b15,dpleft:b12,dpright:b14,leftx:a0,lefty:a1,rightx:a2,righty:a3,"

// argv[0] when the loader passed none.
#define NX_DEFAULT_NRO "sdmc:/switch/return-to-castle-nx.nro"

#endif
