#include "Engine/Matrix.h"
#include "Game/Motion.h"

/* Turns as quaternions: x, y, z, and w for the cosine of half the angle. */

#define DOT3(a, b) ((a)->x * (b)->x + (a)->y * (b)->y + (a)->z * (b)->z)

/* below these a length counts as 0 */
#define kTiny 0.000001f
#define kTinySquare 0.0001f

/* Its transposed matrix, since the engine multiplies row vectors. */
void fn_7F113430(Matrix* to, const Vec4* rotation) {
#pragma STDC FP_CONTRACT OFF                /* the game's compiler doesn't fuse a product that is used twice */
    f32 x = rotation->x;
    f32 y = rotation->y;
    f32 z = rotation->z;
    f32 w = rotation->w;
    f32 x2 = x + x;
    f32 y2 = y + y;
    f32 z2 = z + z;

    to->mRow[0].x = 1.0f - (y * y2 + z * z2);
    to->mRow[1].x = x * y2 - w * z2;
    to->mRow[2].x = x * z2 + w * y2;
    to->mRow[3].x = 0.0f;
    to->mRow[0].y = x * y2 + w * z2;
    to->mRow[1].y = 1.0f - (x * x2 + z * z2);
    to->mRow[2].y = y * z2 - w * x2;
    to->mRow[3].y = 0.0f;
    to->mRow[0].z = x * z2 - w * y2;
    to->mRow[1].z = y * z2 + w * x2;
    to->mRow[2].z = 1.0f - (x * x2 + y * y2);
    to->mRow[3].z = 0.0f;
    to->mRow[0].w = 0.0f;
    to->mRow[1].w = 0.0f;
    to->mRow[2].w = 0.0f;
    to->mRow[3].w = 1.0f;
}

/* Of three angles: first about x, then y, then z. */
void fn_7F11350C(Vec4* to, const Vec4* angles) {
    f32 cx = cosf(angles->x / 2.0f);
    f32 cy = cosf(angles->y / 2.0f);
    f32 cz = cosf(angles->z / 2.0f);
    f32 sx = sinf(angles->x / 2.0f);
    f32 sy = sinf(angles->y / 2.0f);
    f32 sz = sinf(angles->z / 2.0f);

    to->w = cx * (cy * cz) + sx * (sy * sz);
    to->x = sx * (cy * cz) - cx * (sy * sz);
    to->y = cz * (cx * sy) + sz * (sx * cy);
    to->z = sz * (cx * cy) - cz * (sx * sy);
}

/* Of a matrix. */
void fn_7F11365C(Vec4* to, const Matrix* from) {
    const f32 (*m)[4] = (const f32 (*)[4])from;
    f32 q[4];
    s32 next[3] = {1, 2, 0};
    f32 trace, s;
    s32 i, j, k;

    trace = m[0][0] + m[1][1] + m[2][2];
    if (trace > 0.0f) {
        s = sqrtf(trace + 1.0f);
        to->w = s / 2.0f;
        s = 0.5f / s;
        to->x = (m[1][2] - m[2][1]) * s;
        to->y = (m[2][0] - m[0][2]) * s;
        to->z = (m[0][1] - m[1][0]) * s;
    } else {
        i = 0;
        if (m[1][1] > m[0][0]) {
            i = 1;
        }
        if (m[2][2] > m[i][i]) {
            i = 2;
        }
        j = next[i];
        k = next[j];
        s = sqrtf(m[i][i] - (m[j][j] + m[k][k]) + 1.0f);
        q[i] = s * 0.5f;
        if (s != 0.0f) {
            s = 0.5f / s;
        }
        q[3] = (m[j][k] - m[k][j]) * s;
        q[j] = (m[i][j] + m[j][i]) * s;
        q[k] = (m[i][k] + m[k][i]) * s;
        to->x = q[0];
        to->y = q[1];
        to->z = q[2];
        to->w = q[3];
    }
}

/* Along the shorter arc. */
void fn_7F11383C(Vec4* to, const Vec4* from, const Vec4* goal, f32 part) {
    f32 x, y, z, w;
    f32 cosine, sine, angle, partFrom, partGoal;

    cosine = from->x * (x = goal->x) + from->y * (y = goal->y) + from->z * (z = goal->z) + from->w * (w = goal->w);
    if (cosine < 0.0f) {
        cosine = -cosine;
        x = -x;
        y = -y;
        z = -z;
        w = -w;
    }
    if (1.0f - cosine > kTiny) {
        sine = sqrtf(1.0f - cosine * cosine);
        angle = Atan2F(sine, cosine);
        partFrom = sinf((1.0f - part) * angle) / sine;
        partGoal = sinf(part * angle) / sine;
    } else {
        partFrom = 1.0f - part;
        partGoal = part;
    }
    x = partFrom * from->x + partGoal * x;
    y = partFrom * from->y + partGoal * y;
    z = partFrom * from->z + partGoal * z;
    w = partFrom * from->w + partGoal * w;
    to->x = x;
    to->y = y;
    to->z = z;
    to->w = w;
}

/* The same turn with the length 1. */
void fn_7F1139E4(Vec4* to, const Vec4* from) {
    f32 xx = from->x * from->x;
    f32 yy = from->y * from->y;
    f32 zz = from->z * from->z;
    f32 ww = from->w * from->w;
    f32 square = xx + yy + zz + ww;

    if (square > 0.00001f) {
        f32 scale = 1.0f / sqrtf(square);

        to->x = from->x * scale;
        to->y = from->y * scale;
        to->z = from->z * scale;
        to->w = from->w * scale;
    } else {
        *to = *from;
    }
}

/* Two turns as one, b first. */
void fn_7F113AB0(Vec4* to, const Vec4* a, const Vec4* b) {
    Vec4 turn;

    turn.x = a->w * b->x + a->x * b->w + a->y * b->z - a->z * b->y;
    turn.y = a->w * b->y + a->y * b->w + a->z * b->x - a->x * b->z;
    turn.z = a->w * b->z + a->z * b->w + a->x * b->y - a->y * b->x;
    turn.w = a->w * b->w - a->x * b->x - a->y * b->y - a->z * b->z;
    fn_7F1139E4(to, &turn);
}

f64 acos(f64 x);

/* The compiler's library has it in its math.h. The whole module calls this copy. */
f32 acosf(f32 x) {
    return (f32)acos(x);
}

/* The turn back. */
void fn_7F113B68(Vec4* to, const Vec4* from) {
    f32 xx = from->x * from->x;
    f32 yy = from->y * from->y;
    f32 zz = from->z * from->z;
    f32 ww = from->w * from->w;
    f32 square = xx + yy + zz + ww;

    if (square > kTinySquare) {
        f32 scale = 1.0f / square;

        to->x = -from->x * scale;
        to->y = -from->y * scale;
        to->z = -from->z * scale;
        to->w = from->w * scale;
    } else {
        *to = lbl_7F493220;
    }
}

/* The shortest turn from one direction to another. */
void fn_7F113C18(Vec4* to, const Vec4* from, const Vec4* goal) {
    f32 x, y, z, length, scale;
    f32 cosine = DOT3(from, goal);

    if (cosine > 0.99999f) {
        to->x = to->y = to->z = 0.0f;
        to->w = 1.0f;
    } else if (cosine < -0.99999f) {        /* half a turn about any axis across it */
        x = 0.0f;
        y = from->x;
        z = -from->y;
        if (sqrtf(y * y + z * z) < kTiny) {
            x = -from->z;
            y = 0.0f;
            z = from->x;
        }
        length = x * x + y * y + z * z;
        if (length == 0.0f) {
            length = kTinySquare;
        }
        scale = 1.0f / sqrtf(length);
        x *= scale;
        y *= scale;
        z *= scale;
        to->x = x;
        to->y = y;
        to->z = z;
        to->w = 0.0f;
    } else {
        x = from->y * goal->z - from->z * goal->y;
        y = from->z * goal->x - from->x * goal->z;
        z = from->x * goal->y - from->y * goal->x;
        length = x * x + y * y + z * z;
        if (length == 0.0f) {
            length = kTinySquare;
        }
        scale = 1.0f / sqrtf(length);
        x *= scale;
        y *= scale;
        z *= scale;
        scale = sqrtf(0.5f * (1.0f - cosine));
        x *= scale;
        y *= scale;
        z *= scale;
        to->x = x;
        to->y = y;
        to->z = z;
        to->w = sqrtf(0.5f * (1.0f + cosine));
    }
}

/* The part of a turn that is about an axis. twist: that axis, then the turn about it. */
static void TurnAbout(const Vec4* turn, Vec4* twist) {
    f32 along = DOT3(turn, twist);
    f32 scale = 1.0f / sqrtf(along * along + turn->w * turn->w);

    twist->w = turn->w * scale;
    scale *= along;
    twist->x *= scale;
    twist->y *= scale;
    twist->z *= scale;
    fn_7F1139E4(twist, twist);
}

/* A turn in two: swing * twist, twist about the axis that it holds at first. */
void fn_7F113E2C(const Vec4* turn, Vec4* swing, Vec4* twist) {
    Vec4 back;

    TurnAbout(turn, twist);
    fn_7F113B68(&back, twist);
    fn_7F113AB0(swing, turn, &back);
}

/* The other way round: twist * swing. */
void fn_7F113F40(const Vec4* turn, Vec4* twist, Vec4* swing) {
    Vec4 back;

    TurnAbout(turn, twist);
    fn_7F113B68(&back, twist);
    fn_7F113AB0(swing, &back, turn);
}
