#ifndef GAME_WATCHCAMERA_H
#define GAME_WATCHCAMERA_H

#include "Engine/Math.h"

struct WatcherLies;

/* The surveillance cameras of the stages (Game/WatchCamera.c), and how they look at something (Game/CameraSight.c). */

/* What a camera sees. */
typedef struct CameraSight {
    Vec4* mFrom;                    /* 0x00 */
    Vec4* mTo;                      /* 0x04  what it follows */
    Angles mAngles;                 /* 0x08  where it looks */
    Angles mField;                  /* 0x10  how far to each side it sees: x: up and down, y: left and right */
    f32 mRange;                     /* 0x18 */
    s16 x1c_[4];                    /* 0x1C */
    s32 mFoundName;                 /* 0x24  the guard it sees who isn't well, 0: none, */
    Vec4 mFoundAt;                  /* 0x28  his place, */
    s32 mFoundMap;                  /* 0x38  and its map */
    s32 x3c_;                       /* 0x3C  -10 */
    s32 mMap;                       /* 0x40  its map's bit (nobody sets it) */
    s32 mSeen;                      /* 0x44  kSees.. */
    s32 mFound;                     /* 0x48  what is wrong with guards, kFound.. */
} CameraSight;
CHECK_SIZEOF(CameraSight, 0x4C);

void AnglesTo(const Vec4* from, const Vec4* to, Angles* angles);                /* 7F213790  the angles to look from one to the other */
struct WatcherLies* SightFindLying(CameraSight* sight, Vec4* at);               /* 7F2138D8  a guard on the ground that it sees, NULL: none */

/* A script's three kinds: they have different models and boxes, and the last one shoots. */
void* NewWatchCamera(s32 name, s32 map);                                        /* 7F217B9C */
void* NewWatchCamera2(s32 name, s32 map);                                       /* 7F217C50 */
void* NewGunCamera(s32 name, s32 map);                                          /* 7F217D04 */

#endif
