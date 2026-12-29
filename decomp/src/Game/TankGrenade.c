#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Control.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Tank.h"
#include "Game/TankGrenade.h"
#include "Runtime/String.h"

/* Grenades against the tank: they stay lying on it, and one that is thrown about right flies into its hatch. */

static f32 sThrowTime = 1.5f;       /* seconds, for a throw as far as it may be */
static f32 sGravity = -6.0f;


/* Whether it lies on this floor of the tank. It goes along with the tank then: mStep becomes how far that has moved below it. */
static s32 LiesOn(Thrown* at, void* before, void* now, Vec4* moved, Angles* turned) {
    Vec4 place;
    f32 heights[2];
    Angles turn;
    s32 found;

    place = at->mPlace;
    place.y += 45.0f;
    if (fn_7F1072F0(before, &place, 0) == 1) {
        fn_7F106FC0(heights);
        if ((s32)(at->mPlace.y - heights[0]) < 90) {
            TransformMake(moved, turned);
            memset(&turn, 0, sizeof(Angles));
            turn.y = gTank->mTurns[3].y - gTank->mTurnsBefore[3].y;
            TransformTurn(&turn);
            place = at->mPlace;
            place.x -= gTank->mControlBefore.mPosition.x;
            place.y -= gTank->mControlBefore.mPosition.y;
            place.z -= gTank->mControlBefore.mPosition.z;
            TransformPoints(&place, &place, 1);
            place.x += gTank->mControlBefore.mPosition.x;
            place.y += gTank->mControlBefore.mPosition.y;
            place.z += gTank->mControlBefore.mPosition.z;
            found = fn_7F1072F0(now, &place, 0);
            fn_7F106FC0(heights);
            if (found & 1) {
                at->mPlace.y = heights[0];
            } else if (found & 2) {
                at->mPlace.y = heights[1];
            }
            if ((found & 1) || (found & 2)) {
                at->mStep.x = place.x - at->mPlace.x;
                at->mStep.z = place.z - at->mPlace.z;
                return 1;
            }
        }
    }
    return 0;
}

void fn_7F02BDB4(void) {
}

s32 TankGrenadeGravity(void) {
    return sGravity;
}

#define MAX(a, b) ((a) > (b) ? (a) : (b))

s32 TankGrenadeUpdate(Thrown* at, s32 unused, s16* flags, s32* part, Vec4* local) {
    Matrix inverse;
    Vec4 moved, way, seen, step, goal;
    Angles turn;
    f32 x, z, up, reach, time, angle, length;
    s32 distance, limit;
    s32 aside = 0;
    s32 spread;

    moved.x = gTank->mControl.mPosition.x - gTank->mControlBefore.mPosition.x;
    moved.y = gTank->mControl.mPosition.y - gTank->mControlBefore.mPosition.y;
    moved.z = gTank->mControl.mPosition.z - gTank->mControlBefore.mPosition.z;
    turn.x = gTank->mControl.mRotation.x - gTank->mControlBefore.mRotation.x;
    turn.y = gTank->mControl.mRotation.y - gTank->mControlBefore.mRotation.y;
    turn.z = gTank->mControl.mRotation.z - gTank->mControlBefore.mRotation.z;
    if (*flags & kThrownIn) {
        at->mPlace.x = gTank->mParts[12]->mMatrix.mRow[3].x;
        at->mPlace.y = gTank->mParts[12]->mMatrix.mRow[3].y;
        at->mPlace.z = gTank->mParts[12]->mMatrix.mRow[3].z;
    }
    switch (*part) {
    case 4:
        MatrixApply(&gTank->mParts[4]->mMatrix, local, &at->mPlace);
        at->mStep = lbl_7F493220;
        return 1;
    case 2:
        MatrixApply(&gTank->mParts[1]->mMatrix, local, &at->mPlace);
        at->mStep = lbl_7F493220;
        return 1;
    case 3:
        MatrixApply(&gTank->mParts[2]->mMatrix, local, &at->mPlace);
        at->mStep = lbl_7F493220;
        return 1;
    }
    if (LiesOn(at, gTank->mFloorsBefore[2][1], gTank->mFloors[2][1], &moved, &turn) == 1) {
        MatrixInvert(&gTank->mParts[4]->mMatrix, &inverse);
        at->mPlace.w = 1.0f;
        MatrixApply(&inverse, &at->mPlace, local);
        at->mPlace.w = 0.0f;
        *part = 4;
        return 1;
    }
    if (LiesOn(at, gTank->mFloorsBefore[0][1], gTank->mFloors[0][1], &moved, &turn) == 1) {
        MatrixInvert(&gTank->mParts[1]->mMatrix, &inverse);
        at->mPlace.w = 1.0f;
        MatrixApply(&inverse, &at->mPlace, local);
        *part = 2;
        at->mPlace.w = 0.0f;
        return 1;
    }
    if (LiesOn(at, gTank->mFloorsBefore[1][1], gTank->mFloors[1][1], &moved, &turn) == 1) {
        MatrixInvert(&gTank->mParts[2]->mMatrix, &inverse);
        at->mPlace.w = 1.0f;
        MatrixApply(&inverse, &at->mPlace, local);
        *part = 3;
        at->mPlace.w = 0.0f;
        return 1;
    }
    if (*flags & kThrownHitMan) {
        return 0;
    }
    x = (gTank->mParts[12]->mMatrix.mRow[3].x - gSnakeControl->mPosition.x) / 4.0f;
    z = (gTank->mParts[12]->mMatrix.mRow[3].z - gSnakeControl->mPosition.z) / 4.0f;
    memset(&turn, 0, sizeof(Angles));
    turn.y = YawOf(x, z);
    while (turn.y < -0x800) turn.y += 0x1000;
    while (turn.y > 0x800) turn.y -= 0x1000;
    distance = 4.0f * SqrtAbs(x * x + z * z);
    if (gTank->mLife <= 0) {
        return 0;
    }
    if (!(*flags & kThrownSeen)) {
        *flags |= kThrownSeen;
        if ((gSnakeStatus & 0x200) || (gSnakeStatus & 0x400) || gSnakePosition.y < -10.0f) {
            return 0;
        }
        if (gSnakeStatus & 1) {
            TransformSet(&gChannels[kChannelMain].mCamera);
            TransformPoints(&gTank->mParts[12]->mMatrix.mRow[3], &seen, 1);
            angle = Atan2F(seen.y, seen.z);
            if (angle > 3.0f || angle < 2.0f) {
                return 0;
            }
        }
        switch (gState->mDifficulty) {
        default:
        case 10:
            reach = 1.15f * gTank->mThrowDistance;
            break;
        case 20:
            reach = 1.1f * gTank->mThrowDistance;
            break;
        case 30:
            reach = gTank->mThrowDistance;
            break;
        case 40:
            reach = 0.9f * gTank->mThrowDistance;
            break;
        case 50:
            reach = 0.85f * gTank->mThrowDistance;
            break;
        }
        if (distance > reach) {
            return 0;
        }
        angle = -(gSnakeControl->mRotation.y - turn.y);
        while (angle < -2048.0f) angle += 4096.0f;
        while (angle > 2048.0f) angle -= 4096.0f;
        limit = gTank->mThrowAngle;
        switch (gState->mDifficulty) {
        case 10:
            limit = 796;
            break;
        case 20:
            limit = 682;
            break;
        case 30:
            limit = 568;
            break;
        case 40:
            limit = 455;
            break;
        case 50:
            limit = 341;
            break;
        }
        if (angle < -limit || angle > limit) {
            return 0;
        }
        if (angle < -(limit >> 1) || angle > (limit >> 1)) {
            aside = 1;
        }
        goal = at->mPlace;
        if (aside) {
            switch (gFrames & 3) {
            case 0:
                goal.x += 500.0f;
                break;
            case 1:
                goal.x -= 500.0f;
                break;
            case 2:
                goal.z += 500.0f;
                break;
            case 3:
                goal.z -= 500.0f;
                break;
            }
        }
        PSVEC4Subtract(&gTank->mParts[12]->mMatrix.mRow[3], &goal, &way);
        length = SqrtAbs(way.x * way.x + way.z * way.z);
        time = 60.0f * sThrowTime;
        time *= length / reach;
        time = MAX(time, 45.0f);
        switch (gState->mDifficulty) {
        case 10:
            spread = 5;
            break;
        case 20:
            spread = 8;
            break;
        case 30:
            spread = 12;
            break;
        case 40:
            spread = 16;
            break;
        case 50:
            spread = 20;
            break;
        }
        SqrtAbs(way.x * way.x + way.z * way.z);
        if (gTank->mMan != NULL) {
            up = (gTank->xdd0_.y - gSnakeControl->mPosition.y - 0.5f * sGravity * (time * time)) / time;
        } else {
            up = (gTank->mParts[12]->mMatrix.mRow[3].y - gSnakeControl->mPosition.y - 0.5f * sGravity * (time * time)) / time;
        }
        spread += gTank->mSpeed < 0 ? -gTank->mSpeed : gTank->mSpeed;
        if (spread != 0) {
            time += rand() % spread - spread / 2;
            time = MAX(time, 10.0f);
        }
        step = lbl_7F493220;
        step.x = way.x / time;
        step.z = way.z / time;
        at->mStep = step;
        at->mStep.y = up;
        *flags |= kThrownHelped;
    } else {
        if (!(*flags & kThrownHelped)) {
            return 0;
        }
        if ((gSnakeStatus & 0x200) || (gSnakeStatus & 0x400)) {
            return 0;
        }
        if (gTank->xe9c_[1] <= 0 && gTank->mHatchTime == 0 && at->mStep.y < 0.0f && gTank->mHatchShown == 0) {
            Matrix* hatch = &gTank->mParts[12]->mMatrix;

            x = at->mPlace.x - hatch->mRow[3].x;
            up = at->mPlace.y - hatch->mRow[3].y;
            z = at->mPlace.z - hatch->mRow[3].z;
            if (x * x + up * up + z * z < 262144.0f) {
                gTank->mHatchTime = 60;
                gTank->mHatchShown = 1;
                *flags |= kThrownIn;
            }
        }
        return 0;
    }
    return 0;
}

s32 TankGrenadeHitMan(Vec4* at, s16* flags) {
    f32 x, y, z, size;
    ModelPart* model;

    if (gTank->mMan == NULL) {
        return 0;
    }
    model = gTank->mParts[10]->mModel;
    x = gTank->mParts[12]->mMatrix.mRow[3].x;
    x -= at->x;
    y = gTank->mParts[12]->mMatrix.mRow[3].y;
    y -= at->y;
    z = gTank->mParts[12]->mMatrix.mRow[3].z;
    z -= at->z;
    size = model->mMax.x - model->mMin.x;
    size = (size + (model->mMax.z - model->mMin.z)) / 4.0f;
    if (SqrtAbs(x * x + y * y + z * z) < size * gTank->xd00_) {
        SoundPlayVolume(&gTank->mMan->mPlace, 0x5F5, gTank->mVolume);
        *flags |= kThrownHitMan;
        return 1;
    }
    return 0;
}

enum { kStrips = 4, kStripPoints = 16 };

/* color: alpha at the head end, blue, green, red. */
static void TrailColor(PrimVertex* vertex, s32 strips, s32 points, u32 color) {
    u32 r = color & 0xFF;
    u32 g = (color >> 8) & 0xFF;
    u32 b = (color >> 16) & 0xFF;
    u32 a = color >> 24;
    s32 i;

    while (--strips >= 0) {
        for (i = 0; i < points; i++) {
            vertex->mFlags = i != 0 ? 0xFFF : 0x8FFF;
            vertex->r = r;
            vertex->g = g;
            vertex->b = b;
            vertex->a = a * i / points;
            vertex++;
        }
    }
}

Prim* GrenadeTrailNew(Matrix* at) {
    Prim* prim = PrimNew(0x80001, kStrips, kStripPoints, 0);
    Vec4* point;
    s32 i;

    if (prim != NULL) {
        TrailColor(prim->mVertices[0], kStrips, kStripPoints, 0x30202A20);
        TrailColor(prim->mVertices[1], kStrips, kStripPoints, 0x30202A20);
        prim->mFlags |= 0x3000;
        prim->mAlpha = 0x48;
        point = prim->mPoints[0];
        i = kStrips * kStripPoints;
        while (--i >= 0) {
            *point++ = at->mRow[3];
        }
        point = prim->mPoints[1];
        i = kStrips * kStripPoints;
        while (--i >= 0) {
            *point++ = at->mRow[3];
        }
    }
    return prim;
}

void GrenadeTrailUpdate(Prim* prim, Matrix* matrix, Vec4* offsets, f32 grows) {
    s32 strips;
    Vec4* point;
    s32 i;

    prim->mBuffer ^= 1;
    point = prim->mPoints[prim->mBuffer];
    if (point[0].x == point[kStripPoints - 1].x && point[0].y == point[kStripPoints - 1].y
        && point[0].z == point[kStripPoints - 1].z) {
        prim->mFlags |= 0x3000;
    }
    strips = kStrips;
    while (--strips >= 0) {
        i = kStripPoints;
        while (--i > 0) {
            point[0] = point[1];
            point++;
        }
        if (0.0f != grows) {
            Matrix turn = *matrix;
            Vec4 offset;

            turn.mRow[3] = lbl_7F493220;
            MatrixApply(&turn, offsets++, &offset);
            PSVEC4Add(&offset, &matrix->mRow[3], point);
        }
        point++;
    }
    prim->mFlags &= ~0x3000;
}
