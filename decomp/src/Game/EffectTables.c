#include "Game/EffectMath.h"

/* Two tables that the effects share. */

/* bright at first, then dying away */
static f32 sUsualCurve[21] = {
    1.0f, 0.95f, 0.9f, 0.8f, 0.6f, 0.4f, 0.375f, 0.35f, 0.325f, 0.3f, 0.275f,
    0.25f, 0.225f, 0.2f, 0.175f, 0.15f, 0.125f, 0.1f, 0.075f, 0.05f, 0.0f
};

/* At 1 it reads the value behind the table as well, and multiplies it by 0. */
f32 CurveAt(f32* curve, f32 at) {
    s32 step;

    if (curve == NULL) {
        curve = sUsualCurve;
    }
    if (at < 0.0f) {
        at = 0.0f;
    }
    if (at > 1.0f) {
        at = 1.0f;
    }
    at *= 20.0f;
    step = at;
    return (at - step) * (curve[step + 1] - curve[step]) + curve[step];
}

static u32 sBlends[3] = {0x44, 0x48, 0x42};

u32 BlendOf(s32 number) {
    return sBlends[number];
}
