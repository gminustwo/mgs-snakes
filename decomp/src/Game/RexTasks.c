#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Pad.h"
#include "Engine/Transform.h"
#include "Game/Camera.h"
#include "Game/Effects.h"
#include "Game/HitEffects.h"
#include "Game/Motion.h"
#include "Game/Rex.h"
#include "Game/RexMissile.h"
#include "Game/SoundPlace.h"

/* What Rex does with its whole body: stand, walk, tread on Snake, fire its missiles. A task has a function that begins it, one that runs each
 * frame and one that says whether it may end (-1: not yet). */

#define PI 3.1415927f

/* The parts whose places are used here. */
enum { kLaunchers = 15, kLaunchers2 = 31, kFoot2 = 25, kSole2 = 26, kToe2 = 28, kHeel2 = 30, kFoot = 41, kSole = 42, kToe = 44, kHeel = 46 };

enum { kMissilesAtOnce = 3 };

extern s32 lbl_80558F20;            /* missiles fired this time */
extern s32 lbl_80558F24;            /* which of the foot's two edges sparks */
extern TargetDamage lbl_80558F30;   /* what a tread does */
extern Target lbl_80558F50;
extern s32 lbl_80559010;            /* the flags of the motions for this side */
extern Vec4* lbl_80559014;          /* the side that fires: how the missiles are turned, */
extern Vec4* lbl_80559018;          /* where they come from, */
extern Matrix* lbl_8055901C;        /* and the part they are in */

f32 fn_7F087ED0(Body* body, s32 layer);

/* the lids of the launchers, in the order they are used: the middle one first */
static s32 sLids[3] = {0xC1A9C3, 0xC1A9C4, 0xC1A9C5};
static s32 sLids2[3] = {0xCDA9C3, 0xCDA9C4, 0xCDA9C5};
static Vec4 sMissileTurns[2] = {{-1.04617488f, 0.153398082f, 0.0f, 0.0f}, {-1.04617488f, -0.153398082f, 0.0f, 0.0f}};
static Vec4 sMissileFrom[3] = {{63.0f, 72.0f, 5133.0f, 0.0f}, {943.0f, -304.0f, 5398.0f, 0.0f}, {63.0f, -644.0f, 5698.0f, 0.0f}};
static Vec4 sMissileFrom2[3] = {{-63.0f, 72.0f, 5133.0f, 0.0f}, {-943.0f, -304.0f, 5398.0f, 0.0f}, {-63.0f, -644.0f, 5698.0f, 0.0f}};
static Vec4 sEdge = {0.0f, -2017.0f, 700.0f, 0.0f};
static Vec4 sEdge2 = {0.0f, -2035.0f, 714.0f, 0.0f};

static s32 RexStandBegin(Rex* self, RexTask* task);
static s32 RexWalkBegin(Rex* self, RexTask* task);
static s32 RexFireBegin(Rex* self, RexTask* task);
static s32 fn_7F08603C(Rex* self, RexTask* task);
static s32 fn_7F086150(Rex* self, RexTask* task);
static s32 RexTreadBegin(Rex* self, RexTask* task);
static s32 fn_7F085CF4(Rex* self, RexTask* task);
static s32 RexTestBegin(Rex* self, RexTask* task);
static RexTaskFunc sTasks[15] = {
    RexStandBegin, RexWalkBegin, RexStandBegin, RexStandBegin, RexFireBegin, fn_7F08603C, fn_7F086150, RexTreadBegin, RexTreadBegin,
    RexStandBegin, RexStandBegin, RexStandBegin, fn_7F085CF4, RexStandBegin, RexTestBegin
};
static s32 sMissilesAtOnce = kMissilesAtOnce;
static Vec4 sScrapeFrom = {0.0f, -1447.0f, 559.0f, 1.0f};
static Vec4 sScrapeTo = {0.0f, -2127.0f, 698.0f, 1.0f};
static f32 sShakeNear = 1000.0f;
static f32 sShakeFar = 15000.0f;
static s32 sShakeLeast = 100;
static s32 sShakeMost = 1024;
static Vec4 sTreadSize = {6500.0f, 1000.0f, 6500.0f, 0.0f};

void RexTasksInit(Rex* self) {
    RexTaskInit(self, &self->mTask, sTasks);
}

s32 RexSetTask(Rex* self, s32 task) {
    RexTaskWant(self, &self->mTask, task, 0);
    self->mWanted = task;
    self->xc08_ = 0;
    return 0;
}

static s32 fn_7F085C18(Rex* self, RexTask* task) {
    switch (task->mStep) {
    case 0:
        RexSetMotion(self, 10, 0x8000);
        break;
    case 1:
        if (RexSetMotion(self, 9, 0) != -1) {
            task->mStep++;
        }
        break;
    case 2:
        if (RexSetMotion(self, 1, 0) != -1) {
            task->mStep++;
        }
        break;
    }
    return 0;
}

static s32 fn_7F085CC4(Rex* self, RexTask* task) {
    if (task->mStep == 0) {
        task->mStep = 1;
    }
    if (task->mStep != 3) {
        return -1;
    }
    return 0;
}

static s32 fn_7F085CF4(Rex* self, RexTask* task) {
    task->mRun = fn_7F085C18;
    task->mEnd = fn_7F085CC4;
    return 0;
}

static s32 RexStand(Rex* self, RexTask* task) {
    s32 motion = self->x2a84_ == 5 ? 14 : 1;

    if (RexSetMotion(self, motion, 0) != -1) {
        if (self->x2adc_ == 2) {
            self->x1b10_ = 2;
        } else {
            self->x1b10_ = 1;
        }
    }
    return 0;
}

static s32 RexStandEnd(Rex* self, RexTask* task) {
    return 0;
}

static s32 RexStandBegin(Rex* self, RexTask* task) {
    task->mRun = RexStand;
    task->mEnd = RexStandEnd;
    return 0;
}

static s32 RexWalk(Rex* self, RexTask* task) {
    switch (task->mStep) {
    case 0:
        if (RexWalkSet(self, 6) != -1) {
            task->mStep++;
        }
        break;
    case 1:
        break;
    case 2:
        if (self->mWalk.mNow != 6) {
            self->mStops = 0;
        }
        break;
    }
    RexTaskRun(self, &self->mWalk);
    return 0;
}

static s32 RexWalkEnd(Rex* self, RexTask* task) {
    self->xb08_ = self->mGoal;
    self->mBody.mMotion->mLayers[0].mFlags &= ~2;
    return 0;
}

static s32 RexWalkBegin(Rex* self, RexTask* task) {
    task->mRun = RexWalk;
    task->mEnd = RexWalkEnd;
    self->xb08_ = gSnakePosition;
    self->xb18_ = gSnakePosition;
    self->mNoTurn = 0;
    return 0;
}

static s32 fn_7F085EF0(Rex* self, RexTask* task) {
    Body* body = &self->mBody;

    switch (task->mStep) {
    case 0:
        if (RexSetMotion(self, 3, 0) == -1) {
            break;
        }
        self->mLegBends[0] = 1;
        self->mLegBends[1] = 1;
        task->mStep++;
    case 1:
        fn_7F087ED0(body, 0);
        task->mTime += 5;
        if (RexSetMotion(self, 4, 0) != -1) {
            task->mStep++;
            task->mTime = 0;
        }
        break;
    case 2:
        fn_7F069D10(self);
        if (self->x2d1c_ <= 0) {
            if (RexSetMotion(self, 5, 0x8000) != -1) {
                task->mStep++;
            }
        }
        break;
    case 3:
        self->xc20_ = 1;
        if (fn_7F071314(self, 0, 0) == 1) {
            RexSetTask(self, 0);
            self->x1b10_ = 2;
        }
        break;
    }
    return 0;
}

static s32 fn_7F086034(Rex* self, RexTask* task) {
    return 0;
}

static s32 fn_7F08603C(Rex* self, RexTask* task) {
    task->mRun = fn_7F085EF0;
    task->mEnd = fn_7F086034;
    self->xc20_ = 0;
    return 0;
}

static s32 fn_7F086064(Rex* self, RexTask* task) {
    switch (task->mStep) {
    case 0:
        if (RexSetMotion(self, 11, 0) != -1) {
            task->mStep++;
        }
        break;
    case 1:
        if (RexSetMotion(self, 1, 0) != -1) {
            task->mStep++;
        }
        break;
    case 2:
        fn_7F06A5D4(self);
        if (self->x2d1c_ <= 0) {
            task->mStep++;
        }
        break;
    case 3:
        fn_7F071314(self, 0, 1);
        RexSetTask(self, 0);
        self->x2a79_ = 1;
        break;
    }
    return 0;
}

static s32 fn_7F086148(Rex* self, RexTask* task) {
    return 0;
}

static s32 fn_7F086150(Rex* self, RexTask* task) {
    s32 motion;

    task->mRun = fn_7F086064;
    task->mEnd = fn_7F086148;
    motion = self->mBody.mMotion->mLayers->mNumber;
    if (motion == 1) {
        task->mStep = 2;
    } else if (motion == 11 || motion == 2 || motion == 5 || motion == 8) {
        task->mStep = 1;
    } else {
        task->mStep = 0;
    }
    self->x1b10_ = 5;
    return 0;
}

/* A lid flies off, and the missile under it is there no more. */
static void RexOpenLid(Rex* self, Vec4* turn, Matrix* part, Vec4* from) {
    s32 lid;
    Matrix at;
    Matrix matrix;
    f32 angles[4];

    if (self->mSide == 1) {
        if (self->mShots[0] >= 3) {
            return;
        }
        switch (self->mShots[0]) {
        case 0:
            lid = 1;
            break;
        case 1:
            lid = 0;
            break;
        case 2:
            lid = 2;
            break;
        }
        fn_7F042AAC(&self->mMissiles[self->mShots[0]]);
        *(Vec4*)angles = *turn;
        if (self->mShots[0] == 0) {
            angles[1] = 0.6135923f;
        } else {
            angles[1] = -0.6135923f;
        }
        angles[0] = -0.3926991f;
        MatrixTurnZ(&kIdentity, &matrix, angles[2]);
        MatrixTurnY(&matrix, &matrix, angles[1]);
        MatrixTurnX(&matrix, &matrix, angles[0]);
        TransformSet(part);
        TransformMove(from);
        TransformGet(&at);
        PSMTX44Concat(&matrix, &at, &at);
        fn_7F0E1564(&at, sLids[lid]);
        SoundPlayAt(0x83B, &at.mRow[3], 1);
        self->mShots[0]++;
    } else {
        if (self->mShots[1] >= 3) {
            return;
        }
        switch (self->mShots[1]) {
        case 0:
            lid = 1;
            break;
        case 1:
            lid = 0;
            break;
        case 2:
            lid = 2;
            break;
        }
        fn_7F042AAC(&self->mMissiles2[self->mShots[1]]);
        *(Vec4*)angles = *turn;
        if (self->mShots[1] == 0) {
            angles[1] = -0.6135923f;
        } else {
            angles[1] = 0.6135923f;
        }
        angles[0] = -0.3926991f;
        MatrixTurnZ(&kIdentity, &matrix, angles[2]);
        MatrixTurnY(&matrix, &matrix, angles[1]);
        MatrixTurnX(&matrix, &matrix, angles[0]);
        TransformSet(part);
        TransformMove(from);
        TransformGet(&at);
        PSMTX44Concat(&matrix, &at, &at);
        fn_7F0E1564(&at, sLids2[lid]);
        SoundPlayAt(0x83B, &at.mRow[3], 1);
        self->mShots[1]++;
    }
}

static s32 RexFire(Rex* self, RexTask* task) {
    Matrix at;
    Matrix matrix;

    if (self->x2d1c_ == 0) {
        self->x1b10_ = 2;
        self->x1b80_ = 120;
    }
    if (self->x2a79_ != 1) {
        if (self->mSide == 0) {
            return 0;
        }
        self->x1b10_ = 2;
        self->x1b80_ = 120;
        return -1;
    }
    switch (task->mStep) {
    case 0:
        lbl_80559010 = self->x2ce8_ > 0 ? 3 : 0;
        if (RexSetMotion(self, 6, lbl_80559010) == -1) {
            break;
        }
        if (self->mSide == 0) {
            self->x2d20_ = self->x2cd4_;
            if (self->x2ce8_ > 0) {
                self->mSide = 1;
                if (++self->mAims[0] > 2) {
                    self->mAims[0] = 0;
                }
            } else {
                self->mSide = 2;
                if (++self->mAims[1] > 2) {
                    self->mAims[1] = 0;
                }
            }
        }
        if (self->mSide == 1) {
            lbl_8055901C = &self->mBody.mObject->mParts[kLaunchers].mMatrix;
            lbl_80559018 = &sMissileFrom[self->mAims[0]];
            lbl_80559014 = &sMissileTurns[0];
        } else {
            lbl_8055901C = &self->mBody.mObject->mParts[kLaunchers2].mMatrix;
            lbl_80559018 = &sMissileFrom2[self->mAims[1]];
            lbl_80559014 = &sMissileTurns[1];
        }
        task->mStep++;
    case 1:
        self->mLegBends[0] = 1;
        self->mLegBends[1] = 1;
        task->mTime += 5;
        if (RexSetMotion(self, 7, lbl_80559010) != -1) {
            task->mStep++;
            self->mBody.mMotion->mLayers[0].mFlags |= 2;
            lbl_80558F20 = 0;
        }
        break;
    case 2:
        if (self->mBody.mMotion->mLayers[0].mFlags & 1) {
            self->mBody.mMotion->mLayers[0].mFlags |= 2;
        }
        if (self->x2d1c_ == 240) {
            RexOpenLid(self, lbl_80559014, lbl_8055901C, lbl_80559018);
        } else if (self->x2d1c_ == 220 || self->x2d1c_ == 200 || self->x2d1c_ == 160) {
            fn_7F110BF4(self->mBody.mMotion, 15.0f);
            self->mBody.mMotion->mLayers[0].mFlags &= ~2;
        }
        if (!(self->mBody.mMotion->mLayers[0].mFlags & 2)) {
            if (MotionPassed(self->mBody.mMotion->mLayers, 5)) {
                MatrixTurnZ(&kIdentity, &matrix, lbl_80559014->z);
                MatrixTurnY(&matrix, &matrix, lbl_80559014->y);
                MatrixTurnX(&matrix, &matrix, lbl_80559014->x);
                TransformSet(lbl_8055901C);
                TransformMove(lbl_80559018);
                TransformGet(&at);
                PSMTX44Concat(&matrix, &at, &at);
                if (lbl_80558F20 < sMissilesAtOnce) {
                    NewRexMissile(&at, &self->x2cd4_, 1, self->x1a38_);
                }
                self->x2a88_ = at;
                self->x2ac8_ = self->mSide;
                lbl_80558F20++;
            }
        }
        self->x2d1c_--;
        if (lbl_80558F20 >= kMissilesAtOnce && self->x2d1c_ <= 0) {
            if (RexSetMotion(self, 8, lbl_80559010) != -1) {
                fn_7F110BF4(self->mBody.mMotion, -1.0f);
                self->mBody.mMotion->mLayers[0].mFlags &= ~2;
                task->mStep++;
            }
        }
        break;
    case 3:
        task->mTime += 5;
        if (fn_7F071314(self, 0, 1) == 1) {
            RexSetTask(self, 0);
        }
        self->x2a79_ = 1;
        break;
    }
    return 0;
}

static s32 RexFireEnd(Rex* self, RexTask* task) {
    fn_7F110BF4(self->mBody.mMotion, -1.0f);
    self->mBody.mMotion->mLayers[0].mFlags &= ~2;
    return 0;
}

static s32 RexFireBegin(Rex* self, RexTask* task) {
    task->mRun = RexFire;
    task->mEnd = RexFireEnd;
    task->mStep = 0;
    return 0;
}

/* Splinters where a foot that is held slanting touches the ground. */
void fn_7F0869C8(const Matrix* foot) {
    Vec4 from, to, way;
    Matrix at;

    MatrixApply(foot, &sScrapeFrom, &from);
    MatrixApply(foot, &sScrapeTo, &to);
    PSVEC4Subtract(&to, &from, &way);
    VecNormalize(&way, &way);
    PSVEC4Scale(&way, &way, -(from.y / way.y));
    PSVEC4Add(&way, &from, &way);
    at = kIdentity;
    at.mRow[3] = way;
    fn_7F1E088C(&at);
}

#define DISTANCE(way) sqrt((way).x * (way).x + (way).z * (way).z)

/* The picture shakes, more if Snake is near. */
static void RexShake(Vec4* at) {
    Vec4 way;
    f32 distance, part;
    s32 strength;

    PSVEC4Subtract(at, &gSnakePosition, &way);
    distance = DISTANCE(way);
    if (distance <= sShakeNear) {
        strength = sShakeMost;
    } else if (distance >= sShakeFar) {
        strength = sShakeLeast;
    } else {
        part = (distance - sShakeNear) / sShakeFar;
        strength = part * sShakeLeast + (1.0f - part) * sShakeMost;
    }
    fn_7F1C7B2C(0, strength, 15, &ViewGet(0)->mEye);
}

/* What is near the foot that came down is hit. */
static void RexTreadOn(Rex* self, Vec4* at) {
    Vec4 way;
    f32 distance;

    PSVEC4Subtract(at, &gSnakePosition, &way);
    distance = DISTANCE(way);
    if (distance <= 6500.0f) {
        TargetInit(&lbl_80558F50, kTargetAttacks | 0x21, self->mMap, 1, &sTreadSize, &lbl_7F493220);
        TargetSetDamage(&lbl_80558F50, &lbl_80558F30, 0, 0xFFFF, 0, 10, &lbl_7F493220);
        TargetSetKind(&lbl_80558F50, 0x23000203E0LL);
        TargetSetPlace(&lbl_80558F50, at, gCurrentMap);
        TargetAdd(&lbl_80558F50);
    }
}

/* Sparks at one edge of the foot. */
#define SPARK_AT(part, edge)                                    \
    TransformSet(&self->mBody.mObject->mParts[part].mMatrix);   \
    TransformMove(&edge)
#define SPARK(angle)                                            \
    TransformGet(&at);                                          \
    tilt = kIdentity;                                           \
    MatrixTurnX(&tilt, &tilt, angle);                           \
    PSMTX44Concat(&tilt, &at, &at);                             \
    fn_7F1E088C(&at)

/* The first steps (0 to 5) are for the leg of parts 38 to 43, those from 16 on for the other. */
static s32 RexTread(Rex* self, RexTask* task) {
    f32 time, part;
    Matrix tilt;
    Matrix at;
    Matrix dust;

    time = self->mBody.mMotion->mLayers[0].mTime;
    if (task->mStep == 0 || task->mStep == 16) {
        if (self->x2ce8_ > 0) {
            task->mStep = 16;
        } else {
            task->mStep = 0;
        }
    }
    switch (task->mStep) {
    case 0:
        if (RexSetMotion(self, 2, 0x4000) == -1) {
            break;
        }
        task->mStep++;
        {
            Vec4 step = {0.0f, 0.0f, 5000.0f, 0.0f};
            Matrix turn;

            self->mFootStart = self->mFeet[0];
            self->mFoot = self->mFeet[0];
            self->mFootFrom = self->mFeet[0];
            self->mFootLeaves.x = 0.0f;
            self->mFootLeaves.y = 0.0f;
            self->mFootLeaves.z = 0.0f;
            self->mFootLeaves.w = 1.0f;
            self->mFootArrives.x = 0.0f;
            self->mFootArrives.y = 0.0f;
            self->mFootArrives.z = 0.0f;
            self->mFootArrives.w = 1.0f;
            MatrixTurnY(&kIdentity, &turn, PI * self->mControl.mRotation.y / 2048.0f);
            MatrixApply(&turn, &step, &step);
            PSVEC4Add(&self->mBody.mObject->mParts[kFoot].mMatrix.mRow[3], &step, &self->mFootTo);
        }
    case 1:
        if (self->xd38_ == 1) {
            fn_7F042C94(&self->mBody, 1, 15, 0, 0xB59B9F7800LL, 0);
            self->mBody.mMotion->mLayers[1].mFlags |= 2;
            self->mBody.mMotion->mLayers[0].mFlags |= 2;
            self->x2d1c_ = -1;
            task->mStep = 5;
            break;
        }
        part = time / 450.0f;
        if (part > 1.0f) {
            part = 1.0f;
        }
        self->mLegBends[0] = 2;
        self->mLegBends[1] = 1;
        fn_7F10F018(&self->mFoot, &self->mFootFrom, &self->mFootTo, &self->mFootLeaves, &self->mFootArrives, part);
        if (MotionPassed(self->mBody.mMotion->mLayers, 450)) {
            SPARK_AT(kHeel, sEdge2);
            SPARK(-1.2271847f);
            SPARK_AT(kToe, sEdge);
            SPARK(-1.2271847f);
            dust = kIdentity;
            dust.mRow[3].x = self->mBody.mObject->mParts[kSole].mMatrix.mRow[3].x;
            dust.mRow[3].z = self->mBody.mObject->mParts[kSole].mMatrix.mRow[3].z;
            fn_7F0CB0B0(&dust, 4000);
            RexTreadOn(self, &self->mBody.mObject->mParts[kSole].mMatrix.mRow[3]);
            RexShake(&dust.mRow[3]);
            task->mStep++;
            self->mLegBends[0] = 1;
            self->mLegBends[1] = 1;
        }
        break;
    case 2:
        if (RexSetMotion(self, 12, 0x4000) == -1) {
            break;
        }
        task->mStep++;
        self->mLegBends[0] = 2;
        self->mLegBends[1] = 1;
        self->mFootFrom = self->mFootTo;
        self->mFootTo = self->mFootStart;
        lbl_80558F24 = 0;
        SoundPlay(0x20, 0x3F, 0x85B);
        break;
    case 3:
        time /= 165.0f;
        if (time > 1.0f) {
            time = 1.0f;
        }
        lbl_80558F24 = (lbl_80558F24 + 1) & 1;
        if (lbl_80558F24 == 1) {
            SPARK_AT(kHeel, sEdge2);
        } else {
            SPARK_AT(kToe, sEdge);
        }
        SPARK(-0.30679616f);
        self->mLegBends[0] = 4;
        self->mLegBends[1] = 1;
        fn_7F10F018(&self->mFoot, &self->mFootFrom, &self->mFootTo, &self->mFootLeaves, &self->mFootArrives, time);
        task->mTime += 5;
        if (MotionPassed(self->mBody.mMotion->mLayers, 330)) {
            break;
        }
        if (MotionPassed(self->mBody.mMotion->mLayers, 165)) {
            task->mStep++;
            self->mFoot = self->mFootTo;
            self->mLegBends[0] = 1;
            self->mLegBends[1] = 1;
        }
        break;
    case 4:
        if (fn_7F071314(self, 0, 0) == 1) {
            RexSetTask(self, 0);
        }
        break;
    case 5:            /* on the ground with the motion of a foot that struggles, now and then */
        if (self->mBody.mMotion->mLayers[1].mFlags & 1) {
            self->mBody.mMotion->mLayers[1].mFlags |= 2;
        }
        self->x2d1c_--;
        if (!(self->mBody.mMotion->mLayers[1].mFlags & 2)) {
            if (self->mBody.mMotion->mLayers[1].mTime == 25.0f) {
                fn_7F0869C8(&self->mBody.mObject->mParts[kHeel].mMatrix);
            }
            if (self->mBody.mMotion->mLayers[1].mTime == 65.0f) {
                fn_7F0869C8(&self->mBody.mObject->mParts[kToe].mMatrix);
            }
        }
        if (self->x2d1c_ == -40 || self->x2d1c_ == -120 || self->x2d1c_ == -140) {
            self->mBody.mMotion->mLayers[1].mFlags &= ~2;
        }
        break;
    case 16:
        if (RexSetMotion(self, 2, 0x4003) == -1) {
            break;
        }
        task->mStep++;
        {
            Vec4 step = {0.0f, 0.0f, 5000.0f, 0.0f};
            Matrix turn;

            self->mFootStart = self->mFeet[1];
            self->mFoot = self->mFeet[1];
            self->mFootFrom = self->mFeet[1];
            self->mFootLeaves.x = 0.0f;
            self->mFootLeaves.y = 0.0f;
            self->mFootLeaves.z = 0.0f;
            self->mFootLeaves.w = 1.0f;
            self->mFootArrives.x = 0.0f;
            self->mFootArrives.y = 0.0f;
            self->mFootArrives.z = 0.0f;
            self->mFootArrives.w = 1.0f;
            MatrixTurnY(&kIdentity, &turn, PI * self->mControl.mRotation.y / 2048.0f);
            MatrixApply(&turn, &step, &step);
            PSVEC4Add(&self->mBody.mObject->mParts[kFoot2].mMatrix.mRow[3], &step, &self->mFootTo);
        }
    case 17:
        if (self->xd38_ == 1) {
            self->mBody.mMotion->mFlags |= 0x200;
            fn_7F042C94(&self->mBody, 1, 15, 0, 0xB59B9F7800LL, 2);
            self->mBody.mMotion->mLayers[0].mFlags |= 2;
            self->mBody.mMotion->mLayers[1].mFlags |= 2;
            self->x2d1c_ = -1;
            task->mStep = 21;
            break;
        }
        part = time / 450.0f;
        if (part > 1.0f) {
            part = 1.0f;
        }
        self->mLegBends[0] = 1;
        self->mLegBends[1] = 2;
        fn_7F10F018(&self->mFoot, &self->mFootFrom, &self->mFootTo, &self->mFootLeaves, &self->mFootArrives, part);
        if (MotionPassed(self->mBody.mMotion->mLayers, 450)) {
            SPARK_AT(kHeel2, sEdge);
            SPARK(-1.2271847f);
            SPARK_AT(kToe2, sEdge2);
            SPARK(-1.2271847f);
            dust = kIdentity;
            dust.mRow[3].x = self->mBody.mObject->mParts[kSole2].mMatrix.mRow[3].x;
            dust.mRow[3].z = self->mBody.mObject->mParts[kSole2].mMatrix.mRow[3].z;
            fn_7F0CB0B0(&dust, 4000);
            RexTreadOn(self, &self->mBody.mObject->mParts[kSole2].mMatrix.mRow[3]);
            RexShake(&dust.mRow[3]);
            task->mStep++;
            self->mLegBends[0] = 1;
            self->mLegBends[1] = 1;
            {
                Vec4 way;

                self->xd10_ = self->mFoot;
                self->xd10_.y = 0.0f;
                PSVEC4Subtract(&self->xd10_, &gSnakePosition, &way);
                way.y = 0.0f;
                if (SqrtAbs(PSVECDotProduct(&way, &way)) < 6000.0f) {
                    self->xd20_ = 1;
                }
                self->xd24_ = 1;
            }
        }
        break;
    case 18:
        if (RexSetMotion(self, 12, 0x4002) == -1) {
            break;
        }
        task->mStep++;
        self->mLegBends[0] = 1;
        self->mLegBends[1] = 2;
        self->mFootFrom = self->mFootTo;
        self->mFootTo = self->mFootStart;
        lbl_80558F24 = 0;
        SoundPlay(0x20, 0x3F, 0x85B);
        break;
    case 19:
        time /= 165.0f;
        if (time > 1.0f) {
            time = 1.0f;
        }
        lbl_80558F24 = (lbl_80558F24 + 1) & 1;
        if (lbl_80558F24 == 1) {
            SPARK_AT(kHeel2, sEdge);
        } else {
            SPARK_AT(kToe2, sEdge2);
        }
        SPARK(-0.30679616f);
        self->mLegBends[0] = 1;
        self->mLegBends[1] = 4;
        fn_7F10F018(&self->mFoot, &self->mFootFrom, &self->mFootTo, &self->mFootLeaves, &self->mFootArrives, time);
        task->mTime += 5;
        if (MotionPassed(self->mBody.mMotion->mLayers, 165)) {
            task->mStep++;
            self->mFoot = self->mFootTo;
            self->mLegBends[0] = 1;
            self->mLegBends[1] = 1;
        }
        break;
    case 20:
        if (fn_7F071314(self, 0, 0) == 1) {
            RexSetTask(self, 0);
        }
        break;
    case 21:            /* on the ground with the motion of a foot that struggles, now and then */
        if (self->mBody.mMotion->mLayers[1].mFlags & 1) {
            self->mBody.mMotion->mLayers[1].mFlags |= 2;
        }
        self->x2d1c_--;
        if (!(self->mBody.mMotion->mLayers[1].mFlags & 2)) {
            if (self->mBody.mMotion->mLayers[1].mTime == 65.0f) {
                fn_7F0869C8(&self->mBody.mObject->mParts[kHeel2].mMatrix);
            }
            if (self->mBody.mMotion->mLayers[1].mTime == 25.0f) {
                fn_7F0869C8(&self->mBody.mObject->mParts[kToe2].mMatrix);
            }
        }
        if (self->x2d1c_ == -40 || self->x2d1c_ == -120 || self->x2d1c_ == -140) {
            self->mBody.mMotion->mLayers[1].mFlags &= ~2;
        }
        break;
    }
    return 0;
}

static s32 RexTreadEnd(Rex* self, RexTask* task) {
    return 0;
}

static s32 RexTreadBegin(Rex* self, RexTask* task) {
    task->mRun = RexTread;
    task->mEnd = RexTreadEnd;
    return 0;
}

/* Left from the making of it: a foot moved by hand with the third controller. */
static s32 RexTest(Rex* self, RexTask* task) {
    Vec4 min = {-50.0f, -50.0f, -50.0f, 0.0f};
    Vec4 max = {50.0f, 50.0f, 50.0f, 0.0f};
    Vec4 foot;
    Matrix at;
    u32 buttons;

    if (self->x1670_ == 0) {
        fn_7F07072C(self);
    }
    if (self->x1670_ == 1) {
        Vec4 place;

        MatrixApply(&self->mBody.mObject->mParts[8].mMatrix, &lbl_7F493220, &place);
        TargetSetMatrix(&self->x1260_, &self->mBody.mObject->mParts[8].mMatrix, gCurrentMap);
        self->x10d0_.mPosition = place;
        if (self->x2a80_ > 0) {
            self->x1260_.mFlags &= ~0x200;
            self->x2a80_--;
        } else {
            self->x1260_.mFlags |= 0x211;
        }
    }
    if (self->x1674_ == 0) {
        fn_7F070CDC(self);
    } else if (self->x1674_ == 1) {
        Vec4 place;

        MatrixApply(&self->mBody.mObject->mParts[14].mMatrix, &lbl_7F493220, &place);
        TargetSetMatrix(&self->x1680_, &self->mBody.mObject->mParts[14].mMatrix, gCurrentMap);
    }
    if (self->x1810_ == 0) {
        fn_7F070F30(self);
    } else if (self->x1810_ == 1) {
        Vec4 place;

        MatrixApply(&self->mBody.mObject->mParts[2].mMatrix, &lbl_7F493220, &place);
        TargetSetMatrix(&self->x18e0_, &self->mBody.mObject->mParts[2].mMatrix, gCurrentMap);
    }
    if (self->x180c_ == 0) {
        fn_7F07102C(self);
    } else if (self->x180c_ == 1) {
        Vec4 place;

        MatrixApply(&self->mBody.mObject->mParts[2].mMatrix, &lbl_7F493220, &place);
        TargetSetMatrix(&self->x1820_, &self->mBody.mObject->mParts[2].mMatrix, gCurrentMap);
    }
    self->mLegBends[0] = 0;
    self->mLegBends[1] = 0;
    foot = self->mFoot;
    buttons = gPads[2].mButtons;
    if (buttons & 0x1000) {
        foot.y += 25.0f;
    }
    if (buttons & 0x4000) {
        foot.y -= 25.0f;
    }
    self->mFoot = foot;
    MatrixApply(&self->mBody.mObject->mMatrix, &foot, &foot);
    at = kIdentity;
    at.mRow[3] = foot;
    fn_7F2CE284(&at, &max, &min, 0xFFFFFF);
    fn_7F2CE284(&self->mBody.mObject->mParts[kFoot].mMatrix, &max, &min, 0xFFFF);
    fn_7F024B28(0x23E133, 0);
    return 0;
}

static s32 RexTestEnd(Rex* self, RexTask* task) {
    return 0;
}

static s32 RexTestBegin(Rex* self, RexTask* task) {
    task->mRun = RexTest;
    task->mEnd = RexTestEnd;
    RexSetMotion(self, 1, 0x4000);
    return 0;
}

/* How much of a motion is over, 0 to 1. */
f32 fn_7F087ED0(Body* body, s32 layer) {
    f32 part = body->mMotion->mLayers[layer].mTime / body->mMotion->mLayers[layer].mLength;

    if (body->mMotion->mLayers[layer].x20_ == 0) {
        return part;
    }
    return 1.0f;
}
