#ifndef GAME_FEATHERSTREAM_H
#define GAME_FEATHERSTREAM_H

#include "Engine/Math.h"

/* What the feathers fall on. */
enum {
    kStreamNoFloor = 0,             /* nothing: each goes out after its time */
    kStreamGrounds = 1,             /* the map's grounds */
    kStreamFloor = 2                /* a floor at the height given */
};

/* 7F3D94D0  things that sail down, count at most. Message 0 lets one go at the place and along the z axis of the matrix (words: speed,
   whether it goes out once it lies, how many frames that takes), 1 takes all away */
void* NewFeatherStream(const Matrix* at, s32 count, s32 mode, f32 floor);

#endif
