/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_aimassist.h -- what the cgame module (cg_view.c) and the engine
// (nx_aimassist.c, cl_input.c) share for the aim assist. Both live in the
// same binary; the engine owns the variables.

#ifndef NX_AIMASSIST_H
#define NX_AIMASSIST_H

typedef struct {
	int   valid;      // 1: an enemy is near the crosshair and in sight
	int   time;       // Sys_Milliseconds() when the cgame wrote it
	int   entity;     // its entity number
	float eye[3];     // the view origin of that frame
	float aim[3];     // the point of his body nearest the crosshair's line
	float cone;       // degrees around it where the assist acts
	int   players, enemies, inCone;   // the last scan's counts (nx_aimAssistLog)
	float nearest;    // degrees from the crosshair to the nearest enemy in front, or -1
} nxAimTarget_t;

extern nxAimTarget_t nx_aimTarget;       // written by the cgame every frame
extern float nx_aimAssistStrength;       // nx_aimAssist, 0 (off) to 1; read by the cgame

#endif
