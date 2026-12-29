#ifndef GAME_PIECESMOKE_H
#define GAME_PIECESMOKE_H

#include "Engine/Math.h"
#include "Sdk/GX.h"

/* A trail of smoke behind a small piece that is thrown, for 100 frames at most. at, angles: the piece's own, looked at every frame; offset:
 * where the smoke comes out, seen from there; state: bit 0 goes when it lies still; size: how big a puff may be when it begins. */
void* NewPieceSmoke(Vec4* at, Angles* angles, Vec4* offset, u8* state, GXColor color, f32 size);        /* 7F26C9B8 */

#endif
