#include "Engine/GameState.h"
#include "Game/Particles.h"

/* Small functions that the clouds and the effects made of them share. */

#define PI 3.1415927f

f32 RestOf(f32 x, f32 of) {
    return x - of * (f32)(s32)(x / of);
}

f32 TurnWithin(f32 turn) {
    if (turn < 0.0f) {
        return 2.0f * PI - RestOf(-turn, 2.0f * PI);
    }
    return RestOf(turn, 2.0f * PI);
}

f32 LengthOf(const Vec4* way) {
    return sqrtf(way->x * way->x + way->y * way->y + way->z * way->z);
}

f32 LengthFlat(const Vec4* way) {
    return sqrtf(way->x * way->x + way->z * way->z);
}

f32 DistanceBetween(const Vec4* a, const Vec4* b) {
    f32 x = b->x - a->x;
    f32 y = b->y - a->y;
    f32 z = b->z - a->z;

    return sqrtf(x * x + y * y + z * z);
}

static u64 sBlends[3] = {0x44, 0x48, 0x42};

u64 BlendMode(s32 kind) {
    return sBlends[kind];
}

u32 ColorBrightened(u32 color) {
    f32 r = (s32)(color & 0xFF);
    f32 g = (s32)(color >> 8 & 0xFF);
    f32 b = (s32)(color >> 16 & 0xFF);
    f32 a = (s32)(color >> 24 & 0xFF);
    f32 most = r;
    f32 more;

    if (most <= g) {
        most = g;
    }
    if (most <= b) {
        most = b;
    }
    more = 0.1f * most;
    r = more + (most - r);
    g = more + (most - g);
    b = more + (most - b);
    if (r > 255.0f) {
        r = 255.0f;
    }
    if (g > 255.0f) {
        g = 255.0f;
    }
    if (b > 255.0f) {
        b = 255.0f;
    }
    return (u8)(s32)a << 24 | (u8)(s32)b << 16 | (u8)(s32)g << 8 | (u8)(s32)r;
}

u8 EffectsAreFull(void) {
    return (gState->mFlags >> 3 & 1) ^ 1;
}
