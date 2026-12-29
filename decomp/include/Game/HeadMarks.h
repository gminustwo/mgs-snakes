#ifndef GAME_HEADMARKS_H
#define GAME_HEADMARKS_H

#include "Engine/Actor.h"
#include "Engine/Prim.h"

/* What is seen over a head: it is drawn at a matrix, usually that of a part of a figure. All are actors, NULL: not made. */

/* The letters that rise from a sleeper. The message 0 makes them come faster, the greater its value. */
typedef struct SleepMarks {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Matrix* mMatrix;                /* 0x34 */
    Vec4 mOffset;                   /* 0x38  where they begin, turned with the matrix */
    s32* mMaps;                     /* 0x48  the map it is in: somebody else's, read every frame */
    s16 mAges[4];                   /* 0x4C  of the letters, -1: not there */
    s16 mTime;                      /* 0x54  since the last one */
    u16 mNext;                      /* 0x56  counts them */
    s16 mPeriod;                    /* 0x58 */
} SleepMarks;
CHECK_SIZEOF(SleepMarks, 0x5C);

SleepMarks* NewSleepMarks(Matrix* matrix, s32* maps);       /* 7F228688 */
SleepMarks* NewSleepMarksAbove(Matrix* matrix, s32* maps);         /* 7F228738  not in front of it */
void* NewStunMarks(Matrix* matrix);                         /* 7F227830 */
void* fn_7F227E18(Matrix* at);                              /* a picture that flashes for eight frames, Game/HeadFlash.c */

struct Target;
struct Control;
void* fn_7F22D8A8(Matrix* part, u32* what, struct Target* target, struct Control* control);

#endif
