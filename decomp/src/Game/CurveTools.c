#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Vector.h"
#include "Game/CurveTools.h"
#include "Sdk/MTX.h"

extern const f32 lbl_7F494AF8[360];         /* the sines of whole degrees */

u16 RandomBelow(u16 count) {
    u16 random = Random();

    return random % count;
}

u16 RandomDegrees(void) {
    s32 degrees = RandomBelow(360);

    return degrees;
}

f32 SinDegrees(u16* angle) {
    if (*angle >= 360) {
        *angle = *angle % 360;
    }
    return lbl_7F494AF8[*angle];
}

void VectorCopy(Vec4* to, const Vec4* from) {
    to->x = from->x;
    to->y = from->y;
    to->z = from->z;
    to->w = from->w;
}

void VectorNormalize(Vec4* to, Vec4* from) {
    VecNormalize(from, to);
}

f32 VectorDistance(const Vec4* a, const Vec4* b) {
    return VecDistance(a, b);
}

f32 VectorLength(const Vec4* v) {
    Vec4 copy;
    f32 square;

    VectorCopy(&copy, v);
    copy.w = 0.0f;
    square = PSVECDotProduct(&copy, &copy);
    if (square == 0.0f) {
        return 0.0f;
    }
    square = sqrtf(square);
    return square;
}

void VectorScale(Vec4* to, Vec4* from, f32 scale) {
    PSVEC4Scale(from, to, scale);
}

void VectorSubtract(Vec4* to, Vec4* a, Vec4* b) {
    PSVEC4Subtract(a, b, to);
}

void VectorAdd(Vec4* to, Vec4* a, Vec4* b) {
    PSVEC4Add(a, b, to);
}

s32 ToTexCoord(f32 part) {
    return 4096.0f * part;
}

Prim* EffectPrimEnd(Prim* prim) {
    if (prim != NULL) {
        PrimHide(prim);
        PrimFree(prim);
        prim = NULL;
    }
    return prim;
}

/* Instead of a 0 that would be divided by */
#define TINY 0.000001f

/* The well-known algorithm: elimination in a matrix with three diagonals, then back from the end. */
static void SplineMake(s32 count, f32* steps, f32* sums, const f32* x, const f32* y, f32* bend) {
    s32 i;
    f32 part;

    bend[0] = 0.0f;
    bend[count - 1] = 0.0f;
    for (i = 0; i < count - 1; i++) {
        steps[i] = x[i + 1] - x[i];
        if (steps[i] == 0.0f) {
            steps[i] = TINY;
        }
        sums[i + 1] = (y[i + 1] - y[i]) / steps[i];
    }
    bend[1] = sums[2] - sums[1] - steps[0] * bend[0];
    sums[1] = 2.0f * (x[2] - x[0]);
    for (i = 1; i < count - 2; i++) {
        if (sums[i] == 0.0f) {
            sums[i] = TINY;
        }
        part = steps[i] / sums[i];
        bend[i + 1] = sums[i + 2] - sums[i + 1] - bend[i] * part;
        sums[i + 1] = 2.0f * (x[i + 2] - x[i]) - steps[i] * part;
    }
    bend[count - 2] -= steps[count - 2] * bend[count - 1];
    for (i = count - 2; i > 0; i--) {
        if (sums[i] == 0.0f) {
            sums[i] = TINY;
        }
        bend[i] = (bend[i] - steps[i] * bend[i + 1]) / sums[i];
    }
}

void CurveMake(s32 count, const f32* x, const f32* y, const f32* z, f32* bendX, f32* bendY, f32* bendZ, f32* at, f32* steps,
    f32* sums) {
    s32 i;
    f32 dx, dy, dz;

    at[0] = 0.0f;
    for (i = 1; i < count; i++) {
        dx = x[i] - x[i - 1];
        dy = y[i] - y[i - 1];
        dz = z[i] - z[i - 1];
        at[i] = at[i - 1] + sqrt(dx * dx + dy * dy + dz * dz);
    }
    for (i = 1; i < count; i++) {
        if (at[count - 1] == 0.0f) {
            at[count - 1] = TINY;
        }
        at[i] /= at[count - 1];
    }
    SplineMake(count, steps, sums, at, x, bendX);
    SplineMake(count, steps, sums, at, y, bendY);
    SplineMake(count, steps, sums, at, z, bendZ);
}

static f32 SplineAt(s32 count, const f32* x, const f32* y, const f32* bend, f32 at) {
    s32 low = 0;
    s32 high = count - 1;
    s32 middle;
    f32 way, step;

    while (low < high) {
        middle = (low + high) / 2;
        if (x[middle] < at) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    if (low > 0) {
        low--;
    }
    step = x[low + 1] - x[low];
    way = at - x[low];
    if (step == 0.0f) {
        step = TINY;
    }
    return (((bend[low + 1] - bend[low]) * way / step + bend[low] * 3.0f) * way
        + ((y[low + 1] - y[low]) / step - (bend[low] * 2.0f + bend[low + 1]) * step)) * way + y[low];
}

void CurvePointAt(s32 count, const f32* at, const f32* x, const f32* y, const f32* z, const f32* bendX, const f32* bendY,
    const f32* bendZ, f32* toX, f32* toY, f32* toZ, f32 part) {
    *toX = SplineAt(count, at, x, bendX, part);
    *toY = SplineAt(count, at, y, bendY, part);
    *toZ = SplineAt(count, at, z, bendZ, part);
}
