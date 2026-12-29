#ifndef GAME_ARCDOTS_H
#define GAME_ARCDOTS_H

#include "Sdk/MTX.h"

/* The dots that electric arcs are made of: Game/LongArc.c, Game/ShortArc.c, Game/Lightning.c. */

/* one of the first two's */
typedef struct ArcDot {
    Vec4 mOffset;                   /* 0x00  from the lines between the three places */
    Vec4 mSpeed;                    /* 0x10 */
    Vec4 mShake;                    /* 0x20 */
    Vec4 mShakeSpeed;               /* 0x30 */
} ArcDot;
CHECK_SIZEOF(ArcDot, 0x40);

/* The sum of four: a place on the line and what moves the dot away from it. */
INLINE void DotPlace(Vec4* to, const Vec4* line, Vec4* offset, Vec4* shake, Vec4* speed) {
    Vec4 a, b;

    PSVEC4Add(line, offset, &a);
    PSVEC4Add(shake, speed, &b);
    PSVEC4Add(&a, &b, to);
}

#endif
