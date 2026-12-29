#ifndef GAME_PRIMMAKE_H
#define GAME_PRIMMAKE_H

#include "Engine/Prim.h"

/* Prims that are ready but for their points (Game/PrimMake.c). alpha: Prim.mAlpha, 0: PrimNew's; color: 0xAABBGGRR. NULL: no memory */
Prim* fn_7F33B934(s32 count, s32 texture, u64 alpha, f32 size, u32 color);              /* sprites */
Prim* fn_7F33BE50(s32 count, s32 kind, s32 texture, u64 alpha, u32 color);              /* separate squares; texture: 0: none */
Prim* fn_7F33BF18(s32 count, s32 texture, u64 alpha, u32 color);                        /* the same of the usual kind */

#endif
