#ifndef GAME_SHADOWWALLS_H
#define GAME_SHADOWWALLS_H

#include "Engine/Math.h"

/* Up to four walls that Game/WallShadows.c throws a body's shadow on. A cutscene makes them. */

typedef struct Plane {
    Vec4 mNormal;                   /* 0x00 */
    f32 mDistance;                  /* 0x10  points on it: DOT(mNormal, point) + mDistance = 0 */
} Plane;
CHECK_SIZEOF(Plane, 0x14);

typedef struct ShadowWall {
    Matrix mMatrix;                 /* 0x00  its z is the wall's normal */
    Plane mPlane;                   /* 0x40 */
} ShadowWall;
CHECK_SIZEOF(ShadowWall, 0x54);

enum { kShadowWalls = 4 };

enum {
    kShadowWallHide = 0,
    kShadowWallShow = 1,
    kShadowWallPlace = 0x8000       /* a matrix */
};

void* NewShadowWall(const Matrix* at);                                  /* 7F453150 */
ShadowWall** ShadowWalls(void);                                         /* 7F4532A0  all four, NULL: hidden or not made */

#endif
