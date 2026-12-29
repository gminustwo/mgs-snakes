#ifndef GAME_FALLINGPIECE_H
#define GAME_FALLINGPIECE_H

#include "Engine/Math.h"

/* A small piece that falls off something and stays on the ground, like a grenade's pin (Game/FallingPiece.c). */

enum {                              /* options; the names are guesses */
    kPieceUpright = 1,              /* it begins along the matrix's -y instead of its z */
    kPieceKeepsPitch = 2,           /* doesn't turn to lie flat */
    kPieceEnds = 4,                 /* gone two seconds after it has landed */
    kPieceLevel = 8,                /* doesn't begin a quarter turn up */
    kPieceFirstView = 0x10,         /* only in the first channel */
    kPieceKeepsFlag = 0x20          /* its control keeps the flag 0x100 when it slides */
};

/* middle: of the model, or NULL; below, above: from there to its ends, 0: they don't touch anything */
void* fn_7F27AEFC(const Matrix* at, const Vec4* middle, const Vec4* velocity, s32 name, s32 options, s32 height, f32 below, f32 above);

#endif
