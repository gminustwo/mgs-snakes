#ifndef GAME_DRIPSOURCE_H
#define GAME_DRIPSOURCE_H

#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"

/* Boxes under a ceiling from which water drips (Game/DripSource.c), and the drops, actors of their own (Game/Drip.c). */

enum { kDrips = 32, kDripBoxes = 32 };

typedef struct DripSource {
    Actor mActor;                   /* 0x000 */
    s32 mName;                      /* 0x030  messages to it: 0: it drips, 1: it stops */
    s32 mMaps;                      /* 0x034 */
    Message* mMessages;             /* 0x038 */
    s32 mBoxCount;                  /* 0x03C */
    s32 mIsStopped;                 /* 0x040 */
    s32 mSnakeBox;                  /* 0x044  the box Snake is in, where it doesn't drip; -1: none */
    s32 mAges[kDripBoxes];          /* 0x048  frames since the last drop */
    s32 mWaits[kDripBoxes];         /* 0x0C8  until the next one */
    s32 mWaitLeast[kDripBoxes];     /* 0x148 */
    s32 mWaitMost[kDripBoxes];      /* 0x1C8 */
    Vec4 mLow[kDripBoxes];          /* 0x248 */
    Vec4 mHigh[kDripBoxes];         /* 0x448 */
    s32 mDripCount;                 /* 0x648  of this frame: each drop enters its place anew */
    Vec4* mDrips[kDrips];           /* 0x64C */
    Prim* mLight;                   /* 0x6CC */
    Prim* mShade;                   /* 0x6D0 */
} DripSource;
CHECK_SIZEOF(DripSource, 0x6D4);
CHECK_OFFSETOF(DripSource, mLow, 0x248);
CHECK_OFFSETOF(DripSource, mDripCount, 0x648);

void* NewDrip(DripSource* source, const Vec4* at);      /* 7F35C9F4  NULL: there are 32 already */
void* NewDripSource(s32 name, s32 maps);                /* 7F35D348  a script makes it */

#endif
