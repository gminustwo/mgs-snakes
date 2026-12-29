#include "Engine/Matrix.h"
#include "Game/TriangleLine.h"
#include "Sdk/MTX.h"

/* Whether a line goes through a triangle. */

static f32 SideOf(const Vec4* a, const Vec4* b, const Vec4* at);
static void VecFromShorts(Vec4* to, const s16* from);

s32 fn_7F33B544(Vec4* at, const Vec4* way, Vec4* corners) {
    Vec4 a;
    Vec4 b;
    Vec4 normal;
    f32 part;
    f32 side0, side1, side2;

    PSVEC4Subtract(&corners[0], &corners[1], &a);
    PSVEC4Subtract(&corners[1], &corners[2], &b);
    fn_7F1156FC(&normal, &a, &b);
    part = PSVECDotProduct((Vec*)&normal, (Vec*)way);
    if (0.0f == part) {
        return 0;
    }
    PSVEC4Subtract(&corners[0], at, &a);
    part = PSVECDotProduct((Vec*)&a, (Vec*)&normal) / part;
    PSVEC4Scale(way, &a, part);
    PSVEC4Add(&a, at, at);
    side0 = SideOf(&corners[0], &corners[1], at);
    side1 = SideOf(&corners[1], &corners[2], at);
    side2 = SideOf(&corners[2], &corners[0], at);
    if ((side0 > 0.0f && side1 > 0.0f && side2 > 0.0f) || (side0 < 0.0f && side1 < 0.0f && side2 < 0.0f)) {
        return 1;
    }
    return 0;
}

/* on which side of the plane through the origin and two corners it is */
static f32 SideOf(const Vec4* a, const Vec4* b, const Vec4* at) {
    Vec4 normal;

    fn_7F1156FC(&normal, a, b);
    return PSVECDotProduct((Vec*)at, (Vec*)&normal);
}

s32 fn_7F33B6F8(Vec4* at, const Vec4* way, const s16* a, const s16* b, const s16* c) {
    Vec4 corners[3];

    VecFromShorts(&corners[0], c);
    VecFromShorts(&corners[1], b);
    VecFromShorts(&corners[2], a);
    return fn_7F33B544(at, way, corners);
}

static void VecFromShorts(Vec4* to, const s16* from) {
    to->x = from[0];
    to->y = from[1];
    to->z = from[2];
}
