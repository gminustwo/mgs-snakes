#include "Engine/Actor.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/Tank.h"
#include "Game/Walls.h"
#include "Runtime/String.h"

/* How the tank stands on the ground and leans when it starts and stops, and what of it others hit and run into. */

#ifdef __MWERKS__
#define ABS(x) __abs(x)
#else
#define ABS(x) __builtin_abs(x)
#endif


/* Looks up the ground under five of ten points every other time, those of one track, and takes its height and rotation from all. */
void TankStandOnGround(Tank* self) {
    Vec4 points[10];
    s16 middle[4][4];
    Vec4 at;
    f32 heights[2];
    Angles angles;
    s16 x, y, z;
    s32 i;

    at = self->mControl.mPosition;
    at.y += self->mBody.mObject->mModel->mMax.y;
    angles.x = 0;
    angles.y = self->mControl.mTurn.y;
    angles.z = 0;
    TransformMake(&at, &angles);
    TankTrackPoints(self->mLeft, self->mRight, points, 1);
    TransformPoints(points, points, 10);
    if (gFrames % 4 == 0) {
        points[0].y = self->mGround[0][1];
        points[1].y = self->mGround[1][1];
        points[2].y = self->mGround[2][1];
        points[3].y = self->mGround[3][1];
        points[4].y = self->mGround[4][1];
    } else {
        if (self->mState != 6) {
            if (fn_7F106A30(self->mControl.mMap, &points[0], 1, 0) != 1) {
                points[0].y = 0.0f;
            } else {
                fn_7F106FC0(heights);
                points[0].y = heights[0];
            }
            if (fn_7F106A30(self->mControl.mMap, &points[1], 1, 0) != 1) {
                points[1].y = 0.0f;
            } else {
                fn_7F106FC0(heights);
                points[1].y = heights[0];
            }
            if (fn_7F106A30(self->mControl.mMap, &points[3], 1, 0) != 1) {
                points[3].y = 0.0f;
            } else {
                fn_7F106FC0(heights);
                points[3].y = heights[0];
            }
            if (fn_7F106A30(self->mControl.mMap, &points[4], 1, 0) != 1) {
                points[4].y = 0.0f;
            } else {
                fn_7F106FC0(heights);
                points[4].y = heights[0];
            }
        }
        self->mGround[0][1] = points[0].y;
        self->mGround[1][1] = points[1].y;
        self->mGround[2][1] = points[2].y;
        self->mGround[3][1] = points[3].y;
        self->mGround[4][1] = points[4].y;
    }
    if (gFrames % 4 != 0) {
        points[5].y = self->mGround[5][1];
        points[6].y = self->mGround[6][1];
        points[7].y = self->mGround[7][1];
        points[8].y = self->mGround[8][1];
        points[9].y = self->mGround[9][1];
    } else {
        if (fn_7F106A30(self->mControl.mMap, &points[5], 1, 0) != 1) {
            points[5].y = 0.0f;
        } else {
            fn_7F106FC0(heights);
            points[5].y = heights[0];
        }
        if (fn_7F106A30(self->mControl.mMap, &points[6], 1, 0) != 1) {
            points[6].y = 0.0f;
        } else {
            fn_7F106FC0(heights);
            points[6].y = heights[0];
        }
        if (fn_7F106A30(self->mControl.mMap, &points[8], 1, 0) != 1) {
            points[8].y = 0.0f;
        } else {
            fn_7F106FC0(heights);
            points[8].y = heights[0];
        }
        if (fn_7F106A30(self->mControl.mMap, &points[9], 1, 0) != 1) {
            points[9].y = 0.0f;
        } else {
            fn_7F106FC0(heights);
            points[9].y = heights[0];
        }
        self->mGround[5][1] = points[5].y;
        self->mGround[6][1] = points[6].y;
        self->mGround[7][1] = points[7].y;
        self->mGround[8][1] = points[8].y;
        self->mGround[9][1] = points[9].y;
    }
    middle[0][0] = (s16)(points[0].x + points[1].x) >> 1;
    middle[0][1] = (s16)(points[0].y + points[1].y) >> 1;
    middle[0][2] = (s16)(points[0].z + points[1].z) >> 1;
    middle[1][0] = (s16)(points[3].x + points[4].x) >> 1;
    middle[1][1] = (s16)(points[3].y + points[4].y) >> 1;
    middle[1][2] = (s16)(points[3].z + points[4].z) >> 1;
    middle[2][0] = (s16)(points[5].x + points[6].x) >> 1;
    middle[2][1] = (s16)(points[5].y + points[6].y) >> 1;
    middle[2][2] = (s16)(points[5].z + points[6].z) >> 1;
    middle[3][0] = (s16)(points[8].x + points[9].x) >> 1;
    middle[3][1] = (s16)(points[8].y + points[9].y) >> 1;
    middle[3][2] = (s16)(points[8].z + points[9].z) >> 1;
    self->mControl.mPosition.y = 0.0f;
    for (i = 0; i < 4; i++) {
        self->mControl.mPosition.y += middle[i][1];
    }
    self->mControl.mPosition.y *= 0.25f;
    x = middle[1][0] + middle[3][0] - (middle[0][0] + middle[2][0]);
    y = middle[1][1] + middle[3][1] - (middle[0][1] + middle[2][1]);
    z = middle[1][2] + middle[3][2] - (middle[0][2] + middle[2][2]);
    self->mControl.mTurn.x = YawOf(y, SqrtAbs(x * x + z * z));
    x = middle[0][0] + middle[1][0] - (middle[2][0] + middle[3][0]);
    y = middle[0][1] + middle[1][1] - (middle[2][1] + middle[3][1]);
    z = middle[0][2] + middle[1][2] - (middle[2][2] + middle[3][2]);
    self->mControl.mTurn.z = YawOf(y, SqrtAbs(x * x + z * z));
}

void TankLean(Tank* self) {
    Vec4 at;
    Angles tilt, lean;
    s32 time;
    s32 way;

    if (self->mMove == 0 && self->mSpeed > 0) {
        time = self->mTiltTime - 10;
        if (time >= 0) {
            self->mTilt = self->mTilt * time / 5;
        } else if (time >= -5) {
            self->mTilt = time * 17 / 5;
        }
    } else if (self->mSpeed > 0) {
        time = self->mTiltTime - 10;
        if (time >= 0) {
            self->mTilt = (5 - time) * 17 / 5;
        }
    } else if (self->mSpeed <= 0) {
        time = self->mTiltTime - 5;
        if (time >= 0) {
            self->mTilt = self->mTilt * time / 10;
        }
    }
    memset(&lean, 0, sizeof(lean));
    lean.y = YawOf(self->mVelocity.x, self->mVelocity.z) - self->mControl.mTurn.y;
    memset(&tilt, 0, sizeof(tilt));
    tilt.x = self->mTilt;
    TransformMake(&lbl_7F493220, &tilt);
    TransformTurn(&lean);
    at = lbl_7F493220;
    at.z = 100.0f;
    TransformPoints(&at, &at, 1);
    lean.x = YawOf(at.y, SqrtAbs(at.x * at.x + at.z * at.z));
    lean.z = ABS(self->mTilt) - ABS(lean.x);
    way = lean.y;
    while (way < 0) {
        way += 0x1000;
    }
    while (way > 0x1000) {
        way -= 0x1000;
    }
    if (way > 0x800) {
        lean.z = -lean.z;
    }
    self->mLean.x += lean.x;
    self->mLean.z += lean.z;
    TransformMake(&lbl_7F493220, &lean);
    at = lbl_7F493220;
    at.z = self->mBoxes[0][1].z;
    TransformPoints(&at, &at, 1);
    self->mSink -= fn_80011520(at.y) >> 1;
}

void TankTargetsUpdate(Tank* self) {
    ObjectPart* track = self->mLeft[0].mObject->mParts;
    ObjectPart* body = self->mParts[0];

    if (self->mState != 6) {
        TargetSetMatrix(&self->mTargets[6].mTarget, track, gCurrentMap);
        TargetSetMatrix(&self->mTargets[4].mTarget, track, gCurrentMap);
        TargetSetMatrix(&self->mTargets[5].mTarget, track, gCurrentMap);
        TargetSetMatrix(&self->mTargets[3].mTarget, body, gCurrentMap);
        TargetSetMatrix(&self->mTargets[2].mTarget, body, gCurrentMap);
    }
}

/* The four walls between two corners. */
static void TankBoxWalls(TankPoint* a, TankPoint* b, s32* middle, void* matrix, s32* by, void** walls) {
    TankPoint from, to;

    from.x = a->x;
    from.y = a->y;
    from.z = a->z;
    from.w = b->y - a->y;
    to.x = a->x;
    to.y = a->y;
    to.z = b->z;
    to.w = b->y - a->y;
    fn_7F10BB20(walls[0], &from.x, &to.x);
    fn_7F10B9D8(walls[0]);
    fn_7F10BF44(walls[0], middle, matrix);
    fn_7F10B9D8(walls[0]);
    fn_7F10C154(walls[0], by);
    from.x = b->x;
    from.z = b->z;
    fn_7F10BB20(walls[1], &from.x, &to.x);
    fn_7F10B9D8(walls[1]);
    fn_7F10BF44(walls[1], middle, matrix);
    fn_7F10B9D8(walls[1]);
    fn_7F10C154(walls[1], by);
    to.x = b->x;
    to.z = a->z;
    fn_7F10BB20(walls[2], &from.x, &to.x);
    fn_7F10B9D8(walls[2]);
    fn_7F10BF44(walls[2], middle, matrix);
    fn_7F10B9D8(walls[2]);
    fn_7F10C154(walls[2], by);
    from.x = a->x;
    from.z = a->z;
    fn_7F10BB20(walls[3], &from.x, &to.x);
    fn_7F10B9D8(walls[3]);
    fn_7F10BF44(walls[3], middle, matrix);
    fn_7F10B9D8(walls[3]);
    fn_7F10C154(walls[3], by);
}

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

/* Its top and bottom, made anew each frame. The ones of the last frame stay until the next. */
static void TankBoxFloors(s32 map, TankPoint* a, TankPoint* b, s32* middle, void* matrix, s32* by, void** floors, void** before) {
    TankPoint first, second, third, fourth;
    s32 low, high;

    fn_7F10D51C(before[0]);
    fn_7F10D51C(before[1]);
    before[0] = floors[0];
    before[1] = floors[1];
    low = MIN(a->y, b->y);
    high = MAX(a->y, b->y);
    first.x = a->x;
    first.y = high;
    first.z = a->z;
    first.w = 0;
    second.x = a->x;
    second.y = high;
    second.z = b->z;
    second.w = 0;
    third.x = b->x;
    third.y = high;
    third.z = b->z;
    third.w = 0;
    fourth.x = b->x;
    fourth.y = high;
    fourth.z = a->z;
    fourth.w = 0;
    floors[1] = fn_7F10D22C(map, &first.x, &second.x, &third.x, &fourth.x, 4, 0x3FFE0);
    fn_7F10C8AC(floors[1]);
    fn_7F10CF70(floors[1], middle, matrix);
    fn_7F10C8AC(floors[1]);
    fn_7F10D198(floors[1], by);
    first.y = low;
    second.y = low;
    third.y = low;
    fourth.y = low;
    floors[0] = fn_7F10D22C(map, &first.x, &second.x, &third.x, &fourth.x, 4, 0x3FFE0);
    fn_7F10C8AC(floors[0]);
    fn_7F10CF70(floors[0], middle, matrix);
    fn_7F10C8AC(floors[0]);
    fn_7F10D198(floors[0], by);
}

void TankWallsUpdate(Tank* self) {
    s32 middle[4];
    s32 at[4];

    middle[0] = 0;
    middle[1] = 0;
    middle[2] = 0;
    middle[3] = 0;
    at[0] = self->mControl.mPosition.x;
    at[1] = self->mControl.mPosition.y;
    at[2] = self->mControl.mPosition.z;
    at[3] = self->mControl.mPosition.w;
    if (self->mState == 6) {
        at[1] = 400;
    }
    TankBoxWalls(&self->mBoxes[1][0], &self->mBoxes[0][1], middle, self->mParts[0], at, self->mWalls[0]);
    TankBoxWalls(&self->mBoxes[2][0], &self->mBoxes[2][1], middle, self->mParts[0], at, self->mWalls[1]);
    TankBoxWalls(&self->mBoxes[3][0], &self->mBoxes[3][1], middle, self->mParts[0], at, self->mWalls[2]);
    TankBoxWalls(&self->mBoxes[4][0], &self->mBoxes[4][1], middle, self->mParts[3], at, self->mWalls[3]);
    TankBoxFloors(self->mControl.mMap, &self->mBoxes[0][0], &self->mBoxes[0][1], middle, self->mParts[0], at, self->mFloors[0],
                  self->mFloorsBefore[0]);
    TankBoxFloors(self->mControl.mMap, &self->mBoxes[1][0], &self->mBoxes[1][1], middle, self->mParts[0], at, self->mFloors[1],
                  self->mFloorsBefore[1]);
    TankBoxFloors(self->mControl.mMap, &self->mBoxes[4][0], &self->mBoxes[4][1], middle, self->mParts[3], at, self->mFloors[2],
                  self->mFloorsBefore[2]);
    TankBoxFloors(self->mControl.mMap, &self->mBoxes[2][0], &self->mBoxes[2][1], middle, self->mParts[0], at, self->mFloors[3],
                  self->mFloorsBefore[3]);
    TankBoxFloors(self->mControl.mMap, &self->mBoxes[3][0], &self->mBoxes[3][1], middle, self->mParts[0], at, self->mFloors[4],
                  self->mFloorsBefore[4]);
}
