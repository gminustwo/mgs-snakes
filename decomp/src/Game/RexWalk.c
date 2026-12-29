#include "Engine/Matrix.h"
#include "Engine/Transform.h"
#include "Game/Motion.h"
#include "Game/Rex.h"
#include "Runtime/String.h"

/* Rex walks: one leg after the other goes in a curve to where it belongs beside the goal, while its body turns halfway between the two. Both
 * feet stay on the ground wherever the motion would have them. */

static s32 RexStepBegin(Rex* self, RexTask* task);
static s32 RexStepNothing(Rex* self, RexTask* task);

static RexTaskFunc sSteps[8] = {NULL, NULL, NULL, NULL, NULL, NULL, RexStepBegin, RexStepNothing};
static s32 sFollowsFeet = 1;

#define kGround 230.2f              /* how high part 25 or 41 is when the foot stands */

/* where the feet go in this frame */
#define FOOT(i, part)                                                       \
    y = self->mBody.mObject->mParts[part].mMatrix.mRow[3].y;                \
    switch (self->mLegBends[i]) {                                           \
    case 0:             /* as the motion has it */                          \
        self->mFeet[i] = self->mBody.mObject->mParts[part].mMatrix.mRow[3]; \
        self->mFall[i] = 0.0f;                                              \
        break;                                                              \
    case 1:             /* on the ground */                                 \
        self->mFeet[i].y = kGround;                                         \
        self->mFall[i] = 0.0f;                                              \
        break;                                                              \
    case 2:             /* at mFoot, as high as the motion has it */        \
        self->mFeet[i].y = y;                                               \
        self->mFeet[i].x = self->mFoot.x;                                   \
        self->mFeet[i].z = self->mFoot.z;                                   \
        self->mFall[i] = 0.0f;                                              \
        break;                                                              \
    case 3:             /* falls */                                         \
        self->mFall[i] += 10.0f;                                            \
        self->mFeet[i].y -= self->mFall[i];                                 \
        if (self->mFeet[i].y < y) {                                         \
            self->mFeet[i].y = y;                                           \
            self->mLegBends[i] = 1;                                         \
        }                                                                   \
        break;                                                              \
    case 4:             /* on the ground at mFoot */                        \
        self->mFeet[i].y = kGround;                                         \
        self->mFeet[i].x = self->mFoot.x;                                   \
        self->mFeet[i].z = self->mFoot.z;                                   \
        self->mFall[i] = 0.0f;                                              \
        break;                                                              \
    case 5:                                                                 \
        break;                                                              \
    }

void RexFeet(Rex* self) {
    f32 y;

    FOOT(0, 41)
    FOOT(1, 25)
    if (sFollowsFeet == 1 && self->xd38_ == 0) {
        /* the body stays above the middle between the feet */
        Vec4 middle, way;

        PSVEC4Add(&self->mBody.mObject->mParts[41].mMatrix.mRow[3], &self->mBody.mObject->mParts[25].mMatrix.mRow[3], &middle);
        PSVEC4Scale(&middle, &middle, 0.5f);
        PSVEC4Subtract(&self->mBody.mObject->mMatrix.mRow[3], &middle, &way);
        PSVEC4Add(&self->mFeet[0], &self->mFeet[1], &middle);
        PSVEC4Scale(&middle, &middle, 0.5f);
        self->mControl.mPosition.x = middle.x + way.x;
        self->mControl.mPosition.z = middle.z + way.z;
        self->mBody.mObject->mMatrix.mRow[3].x = self->mControl.mPosition.x;
        self->mBody.mObject->mMatrix.mRow[3].z = self->mControl.mPosition.z;
        self->mBody.mObject->mParts[0].mMatrix.mRow[3].x = self->mControl.mPosition.x;
        self->mBody.mObject->mParts[0].mMatrix.mRow[3].z = self->mControl.mPosition.z;
    }
}

/* flags: 1, 2: Motion.mFlags 0x100, 0x200; 0x2000: at once; 0x4000: even if it plays already; 0x8000: doesn't wait for the end of the one
 * before. Returns -1: it has to wait, 0: it plays already, 1: it begins. */
s32 RexSetMotion(Rex* self, s32 motion, s32 flags) {
    Body* body = &self->mBody;
    s32 kept = flags & ~0xF000;
    s32 i;

    if (!(flags & 0x4000) && self->mMotion == motion && self->mMotionFlags == kept) {
        return 0;
    }
    if (self->mMotion != 1 && !(flags & 0x8000) && !(body->mMotion->mLayers[0].mFlags & 1)) {
        return -1;
    }
    if (!(flags & 0x2000)) {
        fn_7F042C94(body, 0, motion, 0, -1, 20);
    } else {
        fn_7F042C94(body, 0, motion, 0, -1, 0);
    }
    if (kept & 1) {
        body->mMotion->mFlags |= 0x100;
    } else {
        body->mMotion->mFlags &= ~0x100;
    }
    if (kept & 2) {
        body->mMotion->mFlags |= 0x200;
    } else {
        body->mMotion->mFlags &= ~0x200;
    }
    self->mMotion = motion;
    self->mMotionFlags = kept;
    for (i = 0; i < kRexParts; i++) {
        body->mMotion->x38_[i] = self->mPose[i];
    }
    return 1;
}

/* an angle's twelve bits, with their sign */
#define WRAP(angle) ((s16)((u16)(angle) << 4) >> 4)
#define LOWER(a, b) ((a) < (b) ? (a) : (b))
#define HIGHER(a, b) ((a) > (b) ? (a) : (b))

static s32 RexTurnGoal(Rex* self, f32 most) {
    f32 way = self->mWantedYaw - self->x2cec_;

    if (way > 2048.0f) {
        way -= 4096.0f;
    } else if (way < -2048.0f) {
        way += 4096.0f;
    }
    way = HIGHER(LOWER(way, most), -most);
    self->mGoalTurn.y = WRAP((s32)(self->x2cec_ + way));
    self->mGoal = self->mWantedPlace;
    return 0;
}

void RexWalkInit(Rex* self) {
    RexTaskInit(self, &self->mWalk, sSteps);
}

s32 RexWalkSet(Rex* self, s32 step) {
    RexTaskWant(self, &self->mWalk, step, 0);
    self->mWalk.mNow = -1;
    self->mWalk.mNext = step;
    self->mWalk.mEnd = NULL;
    return 0;
}

static s32 RexStep(Rex* self, RexTask* task) {
    Body* body = &self->mBody;
    s32 still;
    s32 moves;
    s32 yaw;
    f32 time;
    Matrix at;

    if (self->xd38_ == 1) {
        if (self->mBody.mMotion->mLayers[0].mFlags & 4 && self->x2d1c_ >= 0) {
            fn_7F042C94(body, 1, 15, 0, 0xB59B9F7800LL, 0);
            self->mBody.mMotion->mLayers[0].mFlags |= 2;
            self->mBody.mMotion->mLayers[1].mFlags |= 2;
            self->x2d1c_ = -1;
            if (self->mLegBends[0] == 2) {
                task->mStep = 2;
            } else {
                task->mStep = 18;
            }
            self->mLegBends[0] = 1;
            self->mLegBends[1] = 1;
        }
    } else if (self->x2adc_ != 2) {
        /* a rest after some steps */
        if (self->mWait == -1
            && (self->mBody.mMotion->mLayers[0].mNumber == 12 || self->mBody.mMotion->mLayers[0].mNumber == 11
                || self->mBody.mMotion->mLayers[0].mNumber == 0)
            && self->mBody.mMotion->mLayers[0].mFlags & 4) {
            self->mWait = (rand() % 4 + 1) * 15;
            if (self->mWaitBefore == 0 && self->mWait == 0) {
                self->mWait += 15;
            }
            self->mWaitBefore = self->mWait;
            self->mBody.mMotion->mLayers[0].mFlags |= 2;
        }
        if (self->mWait != -1) {
            self->mWait--;
            if (self->mWait <= 0) {
                self->mWait = -1;
                self->mBody.mMotion->mLayers[0].mFlags &= ~2;
            } else {
                return 0;
            }
        }
    } else {
        self->mWait = -1;
        self->mBody.mMotion->mLayers[0].mFlags &= ~2;
    }
    still = 0;
    moves = 1;
    if (task->mStep == -1) {
        moves = 0;
    }
    if (task->mStep == -1) {
        moves = 0;
        self->mGoal = self->mControl.mPosition;
        self->mGoalTurn = self->mControl.mRotation;
    }
    if (self->mStops != 0) {
        moves = 0;
        still = 1;
    }
    if (moves && self->mNoTurn == 0) {
        still = RexTurnGoal(self, self->mTurnSpeed);
    }
    TransformMake(&self->mGoal, &self->mGoalTurn);
    TransformGet2(&at);
    time = body->mMotion->mLayers[0].mTime;
    switch (task->mStep) {
    case -1:
        if (RexSetMotion(self, self->mStandMotion, 0) == -1) {
            break;
        }
        if (self->mSecondLeg == 0) {
            task->mStep = 16;
        } else {
            task->mStep = 0;
        }
        self->mYaw = self->mGoalTurn.y;
        self->mYaw2 = self->mGoalTurn.y;
        self->mYawBefore = self->mGoalTurn.y;
        self->mYawBefore2 = self->mGoalTurn.y;
        self->xc08_ = 1;
        break;
    case 0:
        if (RexSetMotion(self, self->mWalkMotion, 0) == -1) {
            break;
        }
        task->mStep++;
        self->mLegBends[0] = 2;
        self->mLegBends[1] = 1;
        self->mSecondLeg = 0;
        TransformSet(&at);
        TransformPoints(&self->mStride[0], &self->mFootTo, 1);
        if (still == 0) {
            if (self->x2a84_ == 1 && self->x17a4_ <= 0 || self->x2a84_ == 3 && self->x17ac_ <= 0) {
                Vec4 near = self->mStride[0];

                near.x *= 0.6f;
                TransformPoints(&near, &self->mFootTo, 1);
            }
        }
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
        self->mSteppedTo[0] = self->mGoal;
        self->mSteppedTurn[0] = self->mGoalTurn;
        self->mYaw = self->mGoalTurn.y;
        self->mYawWay = WRAP(self->mYaw - self->mYawBefore);
        if (still) {
            task->mTime++;
        }
    case 1:
        time /= self->mStepFrames;
        self->mLegBends[0] = 2;
        self->mLegBends[1] = 1;
        fn_7F10F018(&self->mFoot, &self->mFootFrom, &self->mFootTo, &self->mFootLeaves, &self->mFootArrives, time);
        yaw = self->mYawBefore + (s32)(time * self->mYawWay);
        self->mControl.mRotation.y = WRAP(self->mYawBefore2 + WRAP(yaw - self->mYawBefore2) / 2);
        self->mControl.mTurn.y = self->mControl.mRotation.y;
        if (MotionPassed(body->mMotion->mLayers, self->mStepFrames)) {
            self->mFoot = self->mFootTo;
            self->mYawBefore = self->mYaw;
            task->mStep = 16;
            if (self->mSteppedTo[0].x == self->mSteppedTo[1].x && self->mSteppedTo[0].z == self->mSteppedTo[1].z
                && self->mSteppedTurn[0].y == self->mSteppedTurn[1].y) {
                task->mStep = 32;
            }
        }
        break;
    case 2:            /* a foot that struggles, as in RexTasks.c */
        if (self->mBody.mMotion->mLayers[1].mFlags & 1) {
            self->mBody.mMotion->mLayers[1].mFlags |= 2;
        }
        self->x2d1c_--;
        if (!(self->mBody.mMotion->mLayers[1].mFlags & 2)) {
            if (self->mBody.mMotion->mLayers[1].mTime == 25.0f) {
                fn_7F0869C8(&self->mBody.mObject->mParts[46].mMatrix);
            }
            if (self->mBody.mMotion->mLayers[1].mTime == 65.0f) {
                fn_7F0869C8(&self->mBody.mObject->mParts[44].mMatrix);
            }
        }
        if (self->x2d1c_ == -40 || self->x2d1c_ == -120 || self->x2d1c_ == -140) {
            self->mBody.mMotion->mLayers[1].mFlags &= ~2;
        }
        break;
    case 16:
        if (RexSetMotion(self, self->mWalkMotion, 3) == -1) {
            break;
        }
        task->mStep++;
        self->mLegBends[0] = 2;         /* the wrong leg, until the next step */
        self->mLegBends[1] = 1;
        self->mSecondLeg = 1;
        TransformSet(&at);
        TransformPoints(&self->mStride[1], &self->mFootTo, 1);
        if (still == 0) {
            if (self->x2a84_ == 1 && self->x17a4_ <= 0 || self->x2a84_ == 3 && self->x17ac_ <= 0) {
                Vec4 near = self->mStride[1];

                near.x *= 0.6f;
                TransformPoints(&near, &self->mFootTo, 1);
            }
        }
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
        self->mSteppedTo[1] = self->mGoal;
        self->mSteppedTurn[1] = self->mGoalTurn;
        self->mYaw2 = self->mGoalTurn.y;
        self->mYawWay2 = WRAP(self->mYaw2 - self->mYawBefore2);
        if (still) {
            task->mTime++;
        }
    case 17:
        time /= self->mStepFrames;
        self->mLegBends[0] = 1;
        self->mLegBends[1] = 2;
        fn_7F10F018(&self->mFoot, &self->mFootFrom, &self->mFootTo, &self->mFootLeaves, &self->mFootArrives, time);
        yaw = self->mYawBefore2 + (s32)(time * self->mYawWay2);
        self->mControl.mRotation.y = WRAP(yaw + WRAP(self->mYawBefore - yaw) / 2);
        self->mControl.mTurn.y = self->mControl.mRotation.y;
        if (MotionPassed(body->mMotion->mLayers, self->mStepFrames)) {
            self->mFoot = self->mFootTo;
            self->mYawBefore2 = self->mYaw2;
            task->mStep = 0;
            if (self->mSteppedTo[0].x == self->mSteppedTo[1].x && self->mSteppedTo[0].z == self->mSteppedTo[1].z
                && self->mSteppedTurn[0].y == self->mSteppedTurn[1].y) {
                task->mStep = 32;
            }
        }
        break;
    case 18:            /* a foot that struggles, as in RexTasks.c */
        if (self->mBody.mMotion->mLayers[1].mFlags & 1) {
            self->mBody.mMotion->mLayers[1].mFlags |= 2;
        }
        self->x2d1c_--;
        if (!(self->mBody.mMotion->mLayers[1].mFlags & 2)) {
            if (self->mBody.mMotion->mLayers[1].mTime == 65.0f) {
                fn_7F0869C8(&self->mBody.mObject->mParts[30].mMatrix);
            }
            if (self->mBody.mMotion->mLayers[1].mTime == 25.0f) {
                fn_7F0869C8(&self->mBody.mObject->mParts[28].mMatrix);
            }
        }
        if (self->x2d1c_ == -40 || self->x2d1c_ == -120 || self->x2d1c_ == -140) {
            self->mBody.mMotion->mLayers[1].mFlags &= ~2;
        }
        break;
    case 32:
        if (RexSetMotion(self, self->mStopMotion, 0) != -1) {
            task->mStep++;
        }
        break;
    case 33:
        fn_7F071314(self, 0, 0);
        RexSetTask(self, 0);
        self->mWalk.mNow = 0;
        return -1;
    }
    return 0;
}

static s32 RexStepEnd(Rex* self, RexTask* task) {
    fn_7F071314(self, 0, 1);
    RexSetTask(self, 0);
    self->xc08_ = 0;
    return task->mStep < 33 ? -1 : 0;
}

static s32 RexStepBegin(Rex* self, RexTask* task) {
    task->mRun = RexStep;
    task->mEnd = RexStepEnd;
    task->mStep = -1;
    self->mSteppedTo[0].x = 1e10f;
    self->mSteppedTo[0].z = 1e10f;
    self->mSteppedTo[1].x = -1e10f;
    self->mSteppedTo[1].z = -1e10f;
    self->xb94_ = 30;
    self->mTurnSpeed = 300;
    self->mStandMotion = 0;
    self->mWalkMotion = 12;
    self->mStopMotion = 11;
    self->mStepFrames = 165;
    return 0;
}

static s32 RexStepNothing(Rex* self, RexTask* task) {
    return 0;
}
