#ifndef GAME_LAMPPLACES_H
#define GAME_LAMPPLACES_H

#include "Engine/Actor.h"
#include "Engine/Math.h"

/* What the lamps of a stage tell the actor at lbl_8057F448 about themselves. */

enum { kLampPlaces = 64 };

typedef struct LampPlaces {
    Actor mActor;                   /* 0x00 */
    u8 x30_[8];
    s32 mCount;                     /* 0x38 */
    Vec4 mPlaces[kLampPlaces];      /* 0x3C */
} LampPlaces;
CHECK_OFFSETOF(LampPlaces, mPlaces, 0x3C);

extern LampPlaces* lbl_8057F448;    /* 7F20D7F0 sets it, to an actor of another shape and only 0x29C bytes: a mistake of the game's (a guess) */

void LampPlaceAdd(const Vec4* place);       /* 7F1F8534 */

#endif
