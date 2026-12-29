#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Scratchpad.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/HitEffects.h"
#include "Game/Rex.h"
#include "Runtime/String.h"

/* What Rex does to Snake: which weapon it takes, by how far away he is and at what angle, and the frames of its ray and its guns. */

#define PART(n) (&self->mBody.mObject->mParts[n].mMatrix)

/* What RexShootRay lays out in the scratchpad. */
typedef struct RayWork {
    Matrix mAim;                    /* 0x00  how the ray's part has to point */
    u8 x40_[0x30];
    Matrix mBack;                   /* 0x70  part 0 the other way round */
    Matrix mTurned;                 /* 0xB0  mAim as part 0 sees it */
} RayWork;


static Vec4 sFeet[2] = {{4000.0f, 0.0f, 6500.0f, 0.0f}, {-4000.0f, 0.0f, 6500.0f, 0.0f}};   /* where each foot comes down (a guess) */
static f32 sRayStart = 4000.0f;     /* the ray begins so far beside Snake, */
static f32 sRaySpeed = 100.0f;      /* and comes nearer so fast */
static f32 sRayFaster = 10.0f;
static f32 sRayFasterHard = 10.0f;
static f32 sRayMost = 150.0f;
static f32 sRayMostHard = 150.0f;
static Vec4 sRayTurns = {0.0f, -505.0f, 0.0f, 0.0f};        /* what the ray turns about, seen from part 14, */
static Vec4 sRayMuzzle = {0.0f, -750.0f, 1600.0f, 0.0f};    /* and where it comes out */
static Vec4 sGun = {3163.0f, 212.0f, 863.0f, 0.0f};         /* its guns, seen from part 2 */
static Vec4 sGun2 = {-3163.0f, 212.0f, 863.0f, 0.0f};
static f32 sGunsMiss = 1500.0f;     /* they shoot so far beside, */
static f32 sGunsMissHard = 400.0f;  /* and in the harder games */
static f32 sGunRest = 2.0f;

static s32 sRayWait;                /* frames before the ray moves */

/* Chooses. x1b10_ says what goes on: 2: nothing, 3: missiles, 4: the ray, 5: the guns, 6: a foot. -1: it can't now */
s32 fn_7F069670(Rex* self) {
    Vec4 seen;
    Vec4 feet[2];
    Vec4 at, way;
    s32 steps;
    s32 first, second;

    if (self->x2ae4_ == 0) {
        seen = gSnakePosition;
    } else {
        seen = self->x2cd4_;
    }
    at = seen;
    if (self->x2a79_ != 1) {
        return -1;
    }
    if (self->xd38_ == 1) {
        return -1;
    }
    if (self->x1b10_ == 3 || self->x1b10_ == 4 || self->x1b10_ == 5 || self->x1b10_ == 6) {
        return -1;
    }
    steps = 0;
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    TransformPoints(sFeet, feet, 2);
    way.x = ((s32)at.x - feet[0].x) / 4.0f;
    way.z = ((s32)at.z - feet[0].z) / 4.0f;
    way.y = 0.0f;
    first = 4.0f * VecLength(&way);
    way.x = ((s32)at.x - feet[1].x) / 4.0f;
    way.z = ((s32)at.z - feet[1].z) / 4.0f;
    way.y = 0.0f;
    second = 4.0f * VecLength(&way);
    if (first < 2500 || second < 2500) {
        if (first < second) {
            if (fn_7F071314(self, 7, 0) == 1) {
                RexSetTask(self, 7);
                steps = 1;
            }
        } else {
            if (fn_7F071314(self, 8, 0) == 1) {
                RexSetTask(self, 8);
                steps = 1;
            }
        }
        if (steps == 1) {
            self->mSide = 0;
            self->x2d1c_ = 52;
            self->x1b14_ = 4;
            self->x1b10_ = 6;
            return 0;
        }
    }
    if (self->x1b70_[3] == 0 && self->mIsNear == 0 && self->x176c_ <= 0) {
        s32 turn = self->x2ce8_;
        s32 range, isAhead, isBehind;

        isAhead = 0;
        range = self->x2ce4_;
        isBehind = 0;
        if (turn <= 0x155 && turn >= -0x155) {
            isAhead = 1;
        }
        if (turn >= 0x6AB || turn <= -0x6AB) {
            isBehind = 1;
        }
        if ((range > 3000 && range < 15000 && AbsF(turn) < 113.0f)
            || (range <= 10000 && (isAhead == 1 || isBehind == 1) && self->x2f58_ == 1)) {
            if (fn_7F071314(self, 5, 0) == 1) {
                RexSetTask(self, 5);
                self->mSide = 0;
                self->x2d1c_ = gState->mDifficulty <= 20 ? 50 : 50;
                if (self->x1674_ == 2) {
                    self->x2d1c_ /= 2;
                }
                self->x1b14_ = 2;
                self->x1b10_ = 4;
                return 0;
            }
        }
    }
    if (self->x1b70_[1] == 0 && self->mIsNear == 0) {
        s32 range = self->x2ce4_;
        s32 turn = self->x2ce8_;

        if (range > 13000 && range < 20000 && AbsF(turn) < 113.0f) {
            if (fn_7F071314(self, 6, 0) == 1) {
                RexSetTask(self, 6);
                self->mSide = 0;
                self->x2d1c_ = self->mGunShots * 2;
                self->x1b14_ = 1;
                self->x1b10_ = 5;
                return 0;
            }
        }
    }
    if (self->x1b80_ == 0 || self->mIsNear != 0) {
        s32 range = self->x2ce4_;
        s32 turn = self->x2ce8_;

        if (range > 15000 && range < 25000 && AbsF(turn) < 227.0f) {
            if (fn_7F071314(self, 4, 0) == 1) {
                RexSetTask(self, 4);
                self->mSide = 0;
                self->x2d1c_ = 240;
                self->x1b14_ = 3;
                self->x1b10_ = 3;
                return 0;
            }
        }
    }
    self->x1b10_ = 2;
    return 0;
}

/* A foot comes down on him. -1: it is over */
s32 fn_7F069C20(Rex* self) {
    if (self->mTask.mNext != 7 && self->mTask.mNext != 8) {
        return -1;
    }
    if ((self->mTaskKept != 7 && self->mTaskKept != 8) || self->x2a79_ != 1) {
        if (self->mSide == 0) {
            if (self->mBody.mMotion->mLayers->mNumber == 2) {
                self->xd50_.mFlags &= ~4;
            } else if (self->mBody.mMotion->mLayers->mNumber == 2) {   /* asks for the same again, so never */
                self->xe10_.mFlags &= ~4;
            }
            return 0;
        }
        self->x1b10_ = 2;
        fn_7F071314(self, 0, 0);
        RexSetTask(self, 0);
        return -1;
    }
    if (self->mSide == 0) {
        self->mSide = 1;
    }
    return 0;
}

/* A frame of the ray: it begins beside Snake and moves over to him. -1: it is over */
s32 fn_7F069D10(Rex* self) {
    Mtx mtx;
    Matrix from;
    Mtx turnMtx;
    Vec4 at, side, muzzle;
    s32 pitch, yaw;

    at = self->x2cd4_;
    at.y = 0.0f;
    if (self->mSide == 0) {
        side = lbl_7F493220;
        TransformMake(&at, &self->mControl.mRotation);
        if (self->x2ce8_ > 0) {
            side.x = -sRayStart;
            side.z = 0.0f;
            self->x2d30_ = sRaySpeed;
            self->x2d34_ = self->x2cec_ + 0x400;
        } else {
            side.x = sRayStart;
            side.z = 0.0f;
            self->x2d30_ = sRaySpeed;
            self->x2d34_ = self->x2cec_ - 0x400;
        }
        TransformPoints(&side, &self->x2d20_, 1);
        self->mRay = NULL;
        switch (gState->mDifficulty) {
        case 10:
            sRayWait = 120;
            break;
        case 20:
            sRayWait = 90;
            break;
        case 30:
            sRayWait = 60;
            break;
        case 40:
            sRayWait = 45;
            break;
        case 50:
            sRayWait = 30;
            break;
        }
        self->mRayTime = 120;
        self->mSide = 1;
    }
    {                               /* turns it to x2d20_ */
        Vec to, dir;
        Vec4 turn, now, sum;
        Vec up = {0.0f, 1.0f, 0.0f};
        Vec4 out;
        RayWork* work = (RayWork*)gScratchpad;

        TransformSet(PART(14));
        TransformPoints(&sRayMuzzle, &muzzle, 1);
        TransformMove(&sRayTurns);
        TransformGet2(&from);
        to.x = self->x2d20_.x - from.mRow[3].x;
        to.y = self->x2d20_.y - from.mRow[3].y;
        to.z = self->x2d20_.z - from.mRow[3].z;
        PSVEC4Subtract(&sRayMuzzle, &sRayTurns, &out);
        VecNormalize(&out, &out);
        dir.x = out.x;
        dir.y = out.y;
        dir.z = out.z;
        fn_7F115334(&dir, &to, &up, &turn);
        MatrixToMtx(&kIdentity, mtx);
        C_QUATMtx(&now, mtx);
        fn_7F114D04(&turn, &now, &sum);
        PSMTXQuat(mtx, &sum);
        fn_7F114E84(mtx, &work->mAim);
        work->mAim.mRow[3] = from.mRow[3];
        {
            Vec ahead = {0.0f, 0.0f, 1.0f};
            Vec way, axis;
            Vec4 q;
            f32 length, along;

            work->mTurned = kIdentity;
            work->mBack = *PART(0);
            fn_7F0A1C24(&work->mBack, &work->mBack);
            fn_7F06E824(&work->mBack, &work->mAim, &work->mTurned);
            fn_7F06B69C((s32)work->mAim.mRow[2].x, (s32)work->mAim.mRow[2].z);
            way.x = self->x2d20_.x - work->mAim.mRow[3].x;
            way.y = self->x2d20_.y - work->mAim.mRow[3].y;
            way.z = self->x2d20_.z - work->mAim.mRow[3].z;
            PSVECNormalize(&way, &way);
            PSVECCrossProduct(&ahead, &way, &axis);
            length = PSVECMag(&axis);
            PSVECNormalize(&axis, &axis);
            along = PSVECDotProduct(&ahead, &way);
            fn_7F115048(&axis, &q, Atan2F(length, along));
            PSMTXQuat(turnMtx, &q);
            fn_7F114E84(turnMtx, &self->mRayMatrix);
            self->mRayMatrix.mRow[3] = muzzle;
            yaw = fn_7F06B69C(way.x, way.z);
            pitch = -fn_7F06B69C(way.y, SqrtAbs(way.x * way.x + way.z * way.z));
        }
    }
    yaw -= self->mControl.mTurn.y;
    if (pitch > 0x800) {
        pitch -= 0x1000;
    }
    if (yaw > 0x800) {
        yaw -= 0x1000;
    }
    if (pitch < -0x800) {
        pitch += 0x1000;
    }
    if (yaw < -0x800) {
        yaw += 0x1000;
    }
    self->x1bbc_.x = pitch;
    self->x1bbc_.y = yaw;
    self->x1bbc_.z = 0;
    if (self->x2d1c_ <= 0) {
        if (self->mRayTime-- > 0 && self->x1674_ == 2) {
            fn_7F06F120(self, -1);
            return 0;
        }
        self->x1b10_ = 2;
        self->x1bbc_.x = 0;
        self->x1bbc_.y = 0;
        self->x1bbc_.z = 0;
        self->x1b70_[3] = self->mRayRest;
        self->x1bbc_.w = 0;
        return -1;
    }
    if (self->mTaskKept != 5 || self->x2a79_ != 1) {
        if (self->mSide == 1) {
            self->x2d34_ = YawOf((s32)self->x2cd4_.x - self->x2d20_.x, (s32)self->x2cd4_.z - self->x2d20_.z);
            return 0;
        }
        self->x1b10_ = 2;
        self->x1bbc_.x = 0;
        self->x1bbc_.y = 0;
        self->x1bbc_.z = 0;
        self->x1b70_[3] = self->mRayRest;
        self->x1bbc_.w = 0;
        return -1;
    }
    self->mSide = 2;
    if (sRayWait <= 0) {
        f32 speed = self->x2d30_;
        s32 angle = (f32)self->x2d34_;

        self->x2d20_.x += speed * AngleSin(angle) / 4096.0f;
        self->x2d20_.z += speed * AngleCos(angle) / 4096.0f;
        self->x1bbc_.w = 1;
        if (gState->mDifficulty <= 20) {
            self->x2d30_ = EaseFStep(self->x2d30_, sRayMost, sRayFaster);
        } else {
            self->x2d30_ = EaseFStep(self->x2d30_, sRayMostHard, sRayFasterHard);
        }
    } else {
        sRayWait--;
    }
    if (self->mRay == NULL && AbsF(self->x2af0_.x - self->x1bbc_.x) < 30.0f && AbsF(self->x2af0_.y - self->x1bbc_.y) < 30.0f) {
        self->mRay = fn_7F0CC314(self->mRayGlow, &self->mRayMatrix, 1, self->mRayForce, self->x2d1c_ - 1 + sRayWait);
    }
    if (sRayWait <= 0) {
        self->x2d1c_--;
    }
    return 0;
}

/* A frame of the guns: they shoot at a place that goes over the ground towards Snake. -1: it is over */
s32 fn_7F06A5D4(Rex* self) {
    if (self->x2d1c_ <= 1) {
        self->x1b10_ = 2;
        self->x1b70_[1] = self->mGunRest;
        return -1;
    }
    if (self->mTaskKept != 6 || self->x2a79_ != 1) {
        if (self->mSide == 0) {
            return 0;
        }
        self->x1b10_ = 2;
        self->x1b70_[1] = self->mGunRest;
        return -1;
    }
    if (self->mSide == 0) {
        Vec4 before;
        Angles angles = gNoAngles;

        angles.y = self->x2ce8_ + self->x2cec_;
        TransformMake(&self->mControl.mPosition, &angles);
        before = lbl_7F493220;
        before.z = self->x2ce4_ - 5000;
        TransformPoints(&before, &self->x2d20_, 1);
        self->x2d30_ = gState->mDifficulty <= 20 ? 200 : 400;
        self->x2d34_ = angles.y;
        self->x2d20_.y = self->x2cd4_.y;
        self->mGunAngles[2] = self->x1ea0_.y;
        self->mSide = 1;
        self->mGunAge = 0.0f;
        self->mNextShot = sGunRest;
    }
    if (self->mSide == 1) {
        Mtx mtx;
        Vec way, ahead;
        Vec4 turn, now, sum;
        Vec up = {0.0f, 1.0f, 0.0f};
        Matrix matrix = kIdentity;
        Vec4 muzzle, goal;
        s32 isSpark = 0;
        s32 yaw, speed;
        s32 dx, dz;

        self->mGunAge += 1.0f;
        if (self->mGunAge >= self->mNextShot) {
            self->mNextShot += sGunRest;
        } else {
            return 0;
        }
        TransformSet(PART(2));
        if (self->x2d1c_ & 1) {
            TransformPoints(&sGun, &muzzle, 1);
            goal = lbl_7F493220;
            goal.x = gState->mDifficulty <= 20 ? sGunsMiss : sGunsMissHard;
            if (self->x180c_ == 2) {
                isSpark = 1;
            }
        } else {
            TransformPoints(&sGun2, &muzzle, 1);
            goal = lbl_7F493220;
            goal.x = gState->mDifficulty <= 20 ? -sGunsMiss : -sGunsMissHard;
            if (self->x1810_ == 2) {
                isSpark = 1;
            }
        }
        if (self->x2d20_.y < 600.0f) {
            goal.x *= 0.5f;
        }
        TransformMake(&self->x2d20_, &self->mControl.mRotation);
        TransformPoints(&goal, &goal, 1);
        way.x = goal.x - muzzle.x;
        way.y = goal.y - muzzle.y;
        way.z = goal.z - muzzle.z;
        ahead.x = 0.0f;
        ahead.y = 0.0f;
        ahead.z = 1.0f;
        fn_7F115334(&ahead, &way, &up, &turn);
        MatrixToMtx(&kIdentity, mtx);
        C_QUATMtx(&now, mtx);
        fn_7F114D04(&turn, &now, &sum);
        PSMTXQuat(mtx, &sum);
        fn_7F114E84(mtx, &matrix);
        matrix.mRow[3] = muzzle;
        rand();
        if (isSpark == 1 && self->x2d1c_ % 5 != 0) {
            fn_7F1E088C(&matrix);
        } else {
            Matrix bullet = matrix;
            Vec4 flash;

            fn_7F27727C(&bullet, 0x1123, 1, self->x17fc_, self->x1800_, self->mGunRange, self->mGunSpeed, 0x3F);
            flash = lbl_7F493220;
            fn_7F266570(&matrix, &flash, 1.5f);
        }
        self->x2d1c_--;
        speed = self->x2d30_;
        yaw = self->x2d34_;
        self->x2d20_.x += speed * AngleSin(yaw) / 4096;
        self->x2d20_.z += speed * AngleCos(yaw) / 4096;
        dx = gSnakePosition.x - self->x2d20_.x;
        dz = gSnakePosition.z - self->x2d20_.z;
        if (AbsF(dx) < 5000.0f && AbsF(dz) < 5000.0f) {
            lbl_80558E94 = 45;
        }
    }
    if (++self->mSide >= (self->mGunFrames + 1) / 2) {
        self->mSide = 1;
    }
    return 0;
}
