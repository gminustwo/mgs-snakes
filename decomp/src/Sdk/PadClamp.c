#include "Sdk/PAD.h"

/* Takes out the sticks' dead middle and what lies out of reach. */

typedef struct PadRegion {
    u8 mLowTrigger;
    u8 mHighTrigger;
    s8 mStickDead;                  /* around the middle */
    s8 mStickMost;                  /* along an axis, */
    s8 mStickCorner;                /* and the same on both axes: the corner of an octagon (not used here) */
    s8 mCStickDead;
    s8 mCStickMost;
    s8 mCStickCorner;
    s8 mStickRadius;                /* 0x8  as a circle */
    s8 mCStickRadius;
} PadRegion;

static const PadRegion sRegion = {30, 180, 15, 72, 40, 15, 59, 31, 56, 44};

#ifdef __MWERKS__
static inline f32 SquareRoot(f32 x) {
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}
#else
static inline f32 SquareRoot(f32 x) { return x > 0.0f ? __builtin_sqrtf(x) : x; }
#endif

static void PadClampRound(s8* stickX, s8* stickY, s8 radius, s8 dead) {
    s32 x = *stickX;
    s32 y = *stickY;
    s32 square;
    s32 length;
    if (-dead < x && x < dead) x = 0;
    else if (x > 0) x -= dead;
    else x += dead;
    if (-dead < y && y < dead) y = 0;
    else if (y > 0) y -= dead;
    else y += dead;
    square = x * x + y * y;
    if (radius * radius < square) {
        length = SquareRoot(square);
        x = x * radius / length;
        y = y * radius / length;
    }
    *stickX = x;
    *stickY = y;
}

static inline void ClampTrigger(u8* trigger, u8 low, u8 high) {
    if (*trigger <= low) {
        *trigger = 0;
    } else {
        if (high < *trigger) *trigger = high;
        *trigger -= low;
    }
}

void PADClampCircle(PADStatus* pads) {
    s32 i;
    for (i = 0; i < 4; i++, pads++) {
        if (pads->err != 0) continue;
        PadClampRound(&pads->stickX, &pads->stickY, sRegion.mStickRadius, sRegion.mStickDead);
        PadClampRound(&pads->substickX, &pads->substickY, sRegion.mCStickRadius, sRegion.mCStickDead);
        ClampTrigger(&pads->triggerL, sRegion.mLowTrigger, sRegion.mHighTrigger);
        ClampTrigger(&pads->triggerR, sRegion.mLowTrigger, sRegion.mHighTrigger);
    }
}
