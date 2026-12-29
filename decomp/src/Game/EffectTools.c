#include "Game/EffectTools.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/MenuFont.h"
#include "Game/Status.h"
#include "Game/Walls.h"

#define kPi 3.1415937f

f32 fn_7F1C68BC(const Vec4* a, const Vec4* b) {
    Vec4 way;
    f32 most;

    PSVEC4Subtract(a, b, &way);
    most = AbsF(way.x);
    way.y = AbsF(way.y);
    way.z = AbsF(way.z);
    if (way.y > most) {
        most = way.y;
    }
    if (way.z > most) {
        most = way.z;
    }
    return most;
}

void DrawTextAt(Vec4* at, const char* text, const GXColor* color) {
    Vec4 seen;
    f32 w;
    s32 isOutside, x, y;

    if (color->a == 0) {
        return;
    }
    if (GameStatus(0x78000000)) {
        return;
    }
    isOutside = 0;
    w = at->w;
    at->w = 1.0f;
    MatrixApply(&gChannels[0].mWorldToScreen, at, &seen);
    at->w = w;
    if (seen.z <= seen.w) {
        isOutside = 1;
    }
    if (seen.w < 0.0f) {
        seen.w = -seen.w;
    }
    if (seen.x > 2.0f * seen.w || seen.x < 2.0f * -seen.w) {
        isOutside = 1;
    }
    if (seen.y > seen.w || seen.y < -seen.w) {
        isOutside = 1;
    }
    if (SnakeStatus(0x40000000003LL, 0)) {
        if (seen.y > 0.5f * seen.w) {
            seen.y = 0.5f * seen.w;
        } else if (seen.y < 0.5f * -seen.w) {
            seen.y = 0.5f * -seen.w;
        }
        if (seen.x > 0.5f * seen.w) {
            seen.x = 0.5f * seen.w;
        } else if (seen.x < 0.5f * -seen.w) {
            seen.x = 0.5f * -seen.w;
        }
    }
    if (!isOutside) {
        x = (s32)(512.0f * (seen.x / seen.w) / 2.0f) + 256;
        y = (s32)(448.0f * (seen.y / -seen.w) / 2.0f) + 192;
    } else {
        return;
    }
    MenuTextBlendCommon(0x44);
    fn_7F0B9990(0, x, y, 2);
    MenuTextColorCommon(0, color->r, color->g, color->b, color->a);
    MenuTextPrint("%s\n", text);
}

Prim* fn_7F1C6BB4(Prim* prim) {
    if (prim != NULL) {
        PrimHide(prim);
        PrimFree(prim);
        prim = NULL;
    }
    return prim;
}

void fn_7F1C6BF4(const Vec4* to, const Vec4* from, Angles* angles) {
    Vec4 way;
    Angles turn;
    f32 angle;

    PSVEC4Subtract(from, to, &way);
    angle = Atan2F(way.x, way.z);
    angles->y = (s32)(0.5f + 2048.0f * angle / kPi) & 0xFFF;
    turn.x = 0;
    turn.y = -angles->y;
    turn.z = 0;
    TransformMake(&lbl_7F493220, &turn);
    TransformPoints(&way, &way, 1);
    angle = -Atan2F(way.y, way.z);
    angles->x = (s32)(0.5f + 2048.0f * angle / kPi) & 0xFFF;
    angles->z = 0;
}

void AnglesUpAlong(const Vec4* to, const Vec4* from, Angles* angles) {
    fn_7F1C6BF4(to, from, angles);
    angles->x -= 0x400;
}

void fn_7F1C6D38(f32* to, f32* other, f32 part) {
    *to += (1.0f - part) * (*other - *to);
}

void fn_7F1C6D5C(Angles* to, Angles* other, f32 part) {
    s16 x, y, z;
    f32 rest = 1.0f - part;

    to->x &= 0xFFF;
    to->y &= 0xFFF;
    to->z &= 0xFFF;
    other->x &= 0xFFF;
    other->y &= 0xFFF;
    other->z &= 0xFFF;
    x = other->x - to->x;
    y = other->y - to->y;
    z = other->z - to->z;
    if (x >= 0x800) {
        to->x += 0x1000;
    }
    if (y >= 0x800) {
        to->y += 0x1000;
    }
    if (z >= 0x800) {
        to->z += 0x1000;
    }
    if (x <= -0x800) {
        other->x += 0x1000;
    }
    if (y <= -0x800) {
        other->y += 0x1000;
    }
    if (z <= -0x800) {
        other->z += 0x1000;
    }
    to->x = to->x * part + other->x * rest;
    to->y = to->y * part + other->y * rest;
    to->z = to->z * part + other->z * rest;
}

#define LESS(a, b) ((a) < (b) ? (a) : (b))
#define MORE(a, b) ((a) > (b) ? (a) : (b))

void QuadBounds(const Vec4* corners, f32* bounds) {
    bounds[0] = corners[0].x;
    bounds[0] = LESS(bounds[0], corners[1].x);
    bounds[0] = LESS(bounds[0], corners[2].x);
    bounds[0] = LESS(bounds[0], corners[3].x);
    bounds[1] = corners[0].y;
    bounds[1] = LESS(bounds[1], corners[1].y);
    bounds[1] = LESS(bounds[1], corners[2].y);
    bounds[1] = LESS(bounds[1], corners[3].y);
    bounds[2] = corners[0].x;
    bounds[2] = MORE(bounds[2], corners[1].x);
    bounds[2] = MORE(bounds[2], corners[2].x);
    bounds[2] = MORE(bounds[2], corners[3].x);
    bounds[3] = corners[0].y;
    bounds[3] = MORE(bounds[3], corners[1].y);
    bounds[3] = MORE(bounds[3], corners[2].y);
    bounds[3] = MORE(bounds[3], corners[3].y);
}

void BoundsClear(f32* bounds, f32* range) {
    bounds[0] = 2100000000.0f;
    bounds[1] = 2100000000.0f;
    bounds[2] = -2100000000.0f;
    bounds[3] = -2100000000.0f;
    range[0] = -2100000000.0f;
    range[1] = 2100000000.0f;
}

s32 fn_7F1C70E8(Vec4* to, Vec4* at, Vec4* way, f32 bounce, f32 radius, s32 grounds) {
    ControlWall walls[2];
    Vec4 ahead, normal, hit, goal;
    s32 kinds[2];
    f32 longer, length;
    s32 what;

    length = VecLength(way);
    longer = 1.0f + 1.41421f * radius / length;
    ahead.x = way->x * longer;
    ahead.y = way->y * longer;
    ahead.z = way->z * longer;
    PSVEC4Add(at, &ahead, &goal);
    what = fn_7F10B744(grounds, at, &goal, 5, 0x10, 0x10);
    if (what == 1) {
        fn_7F10B7C4(&hit);
        fn_7F10B784(walls, kinds);
        normal.x = walls[0].z1 - walls[0].z0;
        normal.y = 0.0f;
        normal.z = walls[0].x0 - walls[0].x1;
        MirrorDirection(&normal, way, way);
        way->x *= 0.5f;
        way->y *= bounce;
        way->z *= 0.5f;
        *to = *at;
        return 1;
    } else if (what == 2) {
        fn_7F10B7C4(&hit);
        way->y *= -bounce;
        *to = *at;
        to->y = hit.y + radius;
        return 1;
    }
    PSVEC4Add(at, way, to);
    return 0;
}

s32 IsOverEdge(Vec4* normal, Vec4* at, Vec4* corners, f32 radius) {
    Vec4 way;
    f32 distance;

    normal->x = corners[1].y - corners[0].y;
    normal->y = 0.0f;
    normal->z = -(corners[1].x - corners[0].x);
    VecNormalize(normal, normal);
    way.x = corners[0].x - at->x;
    way.y = 0.0f;
    way.z = corners[0].y - at->z;
    distance = PSVECDotProduct(&way, normal);
    if (distance < 0.0f) {
        distance = -distance;
    }
    if (distance < radius) {
        return 1;
    }
    normal->x = corners[2].y - corners[1].y;
    normal->y = 0.0f;
    normal->z = -(corners[2].x - corners[1].x);
    VecNormalize(normal, normal);
    way.x = corners[1].x - at->x;
    way.y = 0.0f;
    way.z = corners[1].y - at->z;
    if (PSVECDotProduct(&way, normal) < radius) {
        return 1;
    }
    normal->x = corners[3].y - corners[2].y;
    normal->y = 0.0f;
    normal->z = -(corners[3].x - corners[2].x);
    VecNormalize(normal, normal);
    way.x = corners[2].x - at->x;
    way.y = 0.0f;
    way.z = corners[2].y - at->z;
    if (PSVECDotProduct(&way, normal) < radius) {
        return 1;
    }
    normal->x = corners[0].y - corners[3].y;
    normal->y = 0.0f;
    normal->z = -(corners[0].x - corners[3].x);
    VecNormalize(normal, normal);
    way.x = corners[3].x - at->x;
    way.y = 0.0f;
    way.z = corners[3].y - at->z;
    return PSVECDotProduct(&way, normal) < radius;
}
