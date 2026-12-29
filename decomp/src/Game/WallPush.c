#include "Engine/Vector.h"
#include "Game/WallPush.h"
#include "Sdk/MTX.h"

/* Keeping something round out of the walls it touches. */

s32 WallsApart(s32 count, const Vec4* place, const Vec4* starts, const Vec4* toStarts, const s8* sides) {
    Vec4 corner;

    if (count < 2) {
        return count;
    }
    if (sides[1] == 0) {
        if (sides[0] == 0) {
            s32 yawA = VecYaw(&toStarts[0]);
            s32 yawB = VecYaw(&toStarts[1]);

            if (AngleBetween(yawA, yawB) > 4) {
                return 2;
            }
        } else {
            return 2;
        }
    } else if (sides[0] == 1) {
        if (AbsF(toStarts[0].x - toStarts[1].x) > 0.1f || AbsF(toStarts[0].z - toStarts[1].z) > 0.1f) {
            return 2;
        }
    } else {
        PSVEC4Add(place, &toStarts[1], &corner);
        if ((AbsF(corner.x - starts[0].x) > 0.1f || AbsF(corner.z - starts[0].y) > 0.1f)
            && (AbsF(corner.x - starts[1].x) > 0.1f || AbsF(corner.z - starts[1].y) > 0.1f)) {
            return 2;
        }
    }
    return 1;
}

void WallsPush(Vec4* push, s32 count, Vec4* toWalls, s32 radius) {
    Vec4 a, b, pushA, pushB;
    f32 lengthA, lengthB, aa, bb, ab, wide, cross;

    *push = lbl_7F493220;
    if (count == 0) {
        return;
    }
    a = toWalls[0];
    b = toWalls[1];
    a.y = b.y = 0.0f;
    lengthA = VecLength(&a);
    wide = radius;
    if (lengthA >= wide || lengthA <= 0.0f) {
        return;
    }
    if (count == 2) {
        lengthB = VecLength(&b);
        if (!(lengthB >= wide)) {
            VecSetLength(&a, &pushA, lengthA, wide);
            VecSetLength(&b, &pushB, lengthB, wide);
            PSVEC4Subtract(&pushA, &a, &pushA);
            PSVEC4Subtract(&pushB, &b, &pushB);
            aa = PSVECDotProduct(&pushA, &pushA);
            bb = PSVECDotProduct(&pushB, &pushB);
            ab = PSVECDotProduct(&pushB, &pushA);
            if (aa > ab && bb > ab) {
                /* the place that is as far along both */
                cross = -(pushA.z * pushB.x - pushB.z * pushA.x);
                if (AbsF(cross) > 0.1f) {
                    push->x = (pushA.z * bb - pushB.z * aa) / cross;
                    push->z = (pushB.x * aa - pushA.x * bb) / cross;
                    return;
                }
            }
        }
    }
    VecSetLength(&a, push, lengthA, wide);
    PSVEC4Subtract(&a, push, push);
}
