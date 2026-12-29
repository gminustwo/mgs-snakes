#ifndef GAME_SMOKEROWS_H
#define GAME_SMOKEROWS_H

#include "Engine/Actor.h"
#include "Game/DriftSmoke.h"

enum { kRowSmokes = 8 };

/* Two rows of smoke along the left and the right side of something big, 4.4 m apart and 5.4 m long. */
typedef struct SmokeRows {
    Actor mActor;                   /* 0x00 */
    Matrix mMatrix;                 /* 0x30 */
    DriftSmoke* mRight[kRowSmokes]; /* 0x70 */
    DriftSmoke* mLeft[kRowSmokes];  /* 0x90 */
    Vec4 mFrom, mTo;                /* 0xB0  the ends of the right row; x is turned round for the left one */
    s32 xd0_;
} SmokeRows;
CHECK_SIZEOF(SmokeRows, 0xD4);

/* color: it isn't used. Messages: 0 turns the smoke on, 1 off, 0x8000 moves it. */
SmokeRows* NewSmokeRows(Matrix* at, u32 color);                 /* 7F3D34AC */

#endif
