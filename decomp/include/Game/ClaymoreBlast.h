#ifndef GAME_CLAYMOREBLAST_H
#define GAME_CLAYMOREBLAST_H

#include "Engine/Math.h"

/* What a Claymore does when it goes off (Game/Claymore.c calls the first two; the names of the parameters are partly guesses). NULL: no memory. */

/* flags 2: another one goes off close by: fewer splinters, no flash. r4: it goes on with *from, r7: not known. A width in millimeters. */
void* fn_7F2598DC(s32 count, Matrix* from, Vec4* at, Vec4* way, f32 size, s32 r7, s32 flags);
void* fn_7F259908(s32 count, Matrix* from, Vec4* at, Vec4* way, f32 size, s32 r7, u64 kind);       /* kind: more bits for its target's mKind */

/* Game/ClaymoreSplinters.c: its splinters, count of them, and the box that hurts. alpha: what they begin with, from 16 on */
void* fn_7F258B70(s32 count, Matrix* from, Vec4* at, Vec4* way, s32 r7, f32 alpha, u64 kind);

/* Game/ClaymoreBeam.c: the light that shows where a Claymore in Snake's hand points. hand: the part that holds it, isShown: 0: not now */
void* fn_7F2591B0(Matrix* hand, s32* isShown);

#endif
