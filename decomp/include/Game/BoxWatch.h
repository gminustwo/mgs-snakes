#ifndef GAME_BOXWATCH_H
#define GAME_BOXWATCH_H

#include "Engine/Math.h"

struct EventTrap;

/* Somebody or something the script's traps can catch: which of the map's boxes it is in. Control.c keeps one behind a control. */

enum {                              /* BoxWatch.mFlags */
    kWatchNotOnce = 1,              /* no traps with kTrapOnce, */
    kWatchOnlyOnce = 2,             /* none without it */
    kWatchOption4 = 4,              /* only traps with kTrapOption4, */
    kWatchOption8 = 8               /* or those with kTrapOption8; and it stands for Snake there */
};

typedef struct BoxWatch {
    Vec4* mPosition;                /* 0x00 */
    Angles* mRotation;              /* 0x04 */
    u32 mName;                      /* 0x08 */
    s32 mFlags;                     /* 0x0C */
    u32 mBox;                       /* 0x10  the box that is looked at now */
    u16 mCount;                     /* 0x14 */
    u16 mTrapCount;                 /* 0x16 */
    u32 mNames[12];                 /* 0x18  the boxes it is in */
    struct EventTrap* mTraps[24];   /* 0x48  that hold it */
} BoxWatch;
CHECK_SIZEOF(BoxWatch, 0xA8);

enum {                              /* hashes: what TrapsEvent is told, and EventTrap.mMessage */
    kEventEnter = 0x88DD18,
    kEventLeave = 0x346D94,
    kEventInside = 0x1B31BE,
    kEventAll = 0x2A,               /* '*': the last two (a guess) */
    kEventAny = 0x3F                /* '?' */
};

void BoxWatchInit(BoxWatch* self, u32 name, Vec4* position, Angles* rotation);      /* 7F0FFCE8 */
s32 TrapsEvent(u32 map, BoxWatch* watch, s32 event);        /* 7F0FF9A0  it entered, left or is in watch->mBox; returns 1 */

#endif
