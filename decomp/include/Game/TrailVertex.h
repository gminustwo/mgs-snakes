#ifndef GAME_TRAILVERTEX_H
#define GAME_TRAILVERTEX_H

#include "types.h"

/* A point of the trails that Game/BloodSpurt.c and Game/SceneSpurt.c draw. */
typedef struct TrailVertex {
    u8 r, g, b, a;                  /* 0x0 */
    s16 u, v;                       /* 0x4 */
    s16 mWidth, mHeight;            /* 0x8 */
    s16 q1, q2;                     /* 0xC */
} TrailVertex;
CHECK_SIZEOF(TrailVertex, 0x10);

#endif
