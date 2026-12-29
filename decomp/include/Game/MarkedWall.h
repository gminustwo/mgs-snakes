#ifndef GAME_MARKEDWALL_H
#define GAME_MARKEDWALL_H

#include "Engine/Actor.h"
#include "Engine/Math.h"

/* An upright rectangle on which marks appear while Snake points weapon 14 (one without a name) at it from less than 1.8 m
   (Game/MarkedWall.c). The marks are a child of it (Game/WallMarks.c). */
typedef struct MarkedWall {
    Actor mActor;                   /* 0x00 */
    Vec4 mPlace;                    /* 0x30  its middle */
    f32 mHeight, mWidth;            /* 0x40  half of each */
    Vec4 mNormal;                   /* 0x48  y is 0 */
    Vec4 mMuzzle;                   /* 0x58  from where on the weapon he points: 0, 0, 0, 1 */
    Vec4 mAim;                      /* 0x68 */
    Vec4 mHit;                      /* 0x78  the point he points at */
    s32 mFlags;                     /* 0x88 */
    s32 mMap;                       /* 0x8C */
} MarkedWall;
CHECK_SIZEOF(MarkedWall, 0x90);

enum { kWallHasMarks = 1 };

void* NewMarkedWall(Vec4* place, Vec4* normal, f32 width, f32 height);          /* 7F2EF390 */

/* Game/WallMarks.c. The message 2 has them go on for one frame more. */
void* NewWallMarks(MarkedWall* wall);                                           /* 7F2F0170 */
f32 fn_7F2F0218(const Vec* v);                                                  /* its length */

#endif
