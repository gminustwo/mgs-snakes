#ifndef GAME_SNAKELOOK_H
#define GAME_SNAKELOOK_H

#include "Engine/Math.h"

/* How Snake looks round through his own eyes (fn_7F2994D4 in Game/SnakeGround.c), and what others change of it for a while.
 * Game/SnakeReset.c sets it back at the begin of a stage. */
extern s32 lbl_7F4860AC[2];         /* the limits of his look: down, up, */
extern s32 lbl_7F4860B4[2];         /* and to the sides */
extern s32 lbl_7F4860BC;            /* how fast he looks up and down; lbl_7F4860C0 (Game/WeaponUse.h): to the sides */
extern s32 lbl_7F4860C4[2];         /* other limits in place of those, 0: none */
extern s32 lbl_7F4860CC[2];
extern s32 lbl_7F4860D4;            /* and other speeds, < 0: none */
extern s32 lbl_7F4860D8;
extern f32 lbl_7F4860DC;            /* a zoom for one frame, not above 0: none */

extern f32 lbl_7F485D54[4];         /* SnakeActor.mHeight by pose (xf40_), */
extern f32 lbl_7F485D64[4];         /* and how high his eyes are (a guess) */
extern Vec4 lbl_80580A7C;           /* how far his eyes are moved while he peeps (Game/SnakePeep.c) */
extern s16 lbl_80580B08[];          /* where he looks when he leans on a wall, -1: he doesn't (a guess) */

#endif
