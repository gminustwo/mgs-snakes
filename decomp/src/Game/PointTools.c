#include "Engine/Matrix.h"
#include "Game/Effects.h"
#include "Game/PointTools.h"
#include "Sdk/MTX.h"

/* Small tools for points and ways, used by many of the game's later files. */

/* Hermite's curve: the powers of the part, from the third down, by these are how much both places and both ways count. */
static const Matrix sCurvePlace = {{
    {2.0f, -2.0f, 1.0f, 1.0f},
    {-3.0f, 3.0f, -2.0f, -1.0f},
    {0.0f, 0.0f, 1.0f, 0.0f},
    {1.0f, 0.0f, 0.0f, 0.0f},
}};

static const Matrix sCurveSpeed = {{
    {0.0f, 0.0f, 0.0f, 0.0f},
    {6.0f, -6.0f, 3.0f, 3.0f},
    {-6.0f, 6.0f, -4.0f, -2.0f},
    {0.0f, 0.0f, 1.0f, 0.0f},
}};

void PointByMatrix(Vec4* to, const Vec4* from, const Matrix* by) {
    MatrixApply(by, from, to);
}

void WayByMatrix(Vec4* to, const Vec4* from, Matrix* by) {
    Matrix turn = *by;

    turn.mRow[3].z = turn.mRow[3].y = turn.mRow[3].x = 0.0f;
    turn.mRow[3].w = 1.0f;
    MatrixApply(&turn, from, to);
}

void PointBetween(Vec4* to, const Vec4* a, const Vec4* b, f32 part) {
    Vec4 first, second;

    PSVEC4Scale(a, &first, 1.0f - part);
    PSVEC4Scale(b, &second, part);
    PSVEC4Add(&first, &second, to);
}

void CurvePoint(Vec4* to, Vec4* speed, Vec4* from, Vec4* goal, Vec4* fromWay, Vec4* goalWay, f32 part) {
    Matrix curve;
    Vec4 powers;

    powers.x = part * (powers.y = part * part);
    powers.z = part;
    powers.w = 1.0f;
    curve.mRow[0] = *from;
    curve.mRow[1] = *goal;
    curve.mRow[2] = *fromWay;
    curve.mRow[3] = *goalWay;
    PSMTX44Concat(&sCurvePlace, &curve, &curve);
    MatrixApply(&curve, &powers, to);
    PSMTX44Concat(&sCurveSpeed, &curve, &curve);
    MatrixApply(&curve, &powers, speed);
}

f32 WayLength(const Vec4* way) {
    return sqrtf(way->x * way->x + way->y * way->y + way->z * way->z);
}

f32 PlaceDistance(const Vec4* a, const Vec4* b) {
    Vec4 way;

    PSVEC4Subtract(a, b, &way);
    return sqrtf(way.x * way.x + way.y * way.y + way.z * way.z);
}

f32 FloorDistance(const Vec4* a, const Vec4* b) {
    Vec4 way;

    PSVEC4Subtract(a, b, &way);
    return sqrtf(way.x * way.x + way.z * way.z);
}

void WayTo(Vec4* direction, s32* distance, s32* yaw, const Vec4* from, const Vec4* to) {
    Vec4 way;

    PSVEC4Subtract(to, from, &way);
    if (direction != NULL) {
        VecNormalize(&way, direction);
    }
    if (distance != NULL) {
        *distance = fn_7F17413C(&way);
    }
    if (yaw != NULL) {
        *yaw = fn_7F174188(&way);
    }
}

s32 BoxHasPoint(const Vec4* at, const Vec4* low, const Vec4* high) {
    if (at->x >= low->x && at->y >= low->y && at->z >= low->z && at->x <= high->x && at->y <= high->y && at->z <= high->z) {
        return 1;
    }
    return 0;
}

s32 IsNearer(const Vec4* at, Vec4* place, s32 distance) {
    Vec4 way;
    Vec4 low, high;

    low.x = place->x - distance;
    low.y = place->y - distance;
    low.z = place->z - distance;
    high.x = place->x + distance;
    high.y = place->y + distance;
    high.z = place->z + distance;
    if (!BoxHasPoint(at, &low, &high)) {
        return 0;
    }
    PSVEC4Subtract(at, place, &way);
    return fn_7F17413C(&way) < distance;
}
