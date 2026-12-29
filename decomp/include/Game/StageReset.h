#ifndef GAME_STAGERESET_H
#define GAME_STAGERESET_H

#include "types.h"

/* Numbers that effects share. fn_7F1C6744 (Game/StageReset.c) sets them to 0 before a stage starts. */

extern s32 lbl_80575948;            /* Game/RainSpray.c sets it to 1. Not 0: boxes get stains (Game/BoxPiece.c, a guess) */
extern s32 lbl_80575D58;            /* not 0: there is smoke (Game/Beam.c) */
extern s32 lbl_80575D5C;            /* not 0: Game/LimbSplash.c makes splashes, 0: it only keeps the places */
extern s32 lbl_80575D64;            /* 1: Game/FogFade.c stands still (a guess) */

#endif
