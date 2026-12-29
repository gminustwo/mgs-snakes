#include "Engine/System.h"
#include "Engine/Vector.h"
#include "Game/Raven.h"
#include "Game/SoundPlace.h"
#include "Game/Walker.h"

/* What a walker does: stands, walks or plays the motion of an action, with the sounds that belong to it. */

static s16 sMotions[15] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14};

static void WalkerRun(Walker* self);
static void WalkerMotion(Walker* self, s32 motion, s32 frames);
static void WalkerSet(Walker* self, WalkerFunc update);
static void WalkerStand(Walker* self, s32 time);
static void WalkerWalk(Walker* self, s32 time);
static void WalkerAct(Walker* self, s32 time);

void WalkerStartActing(Walker* self) {
    WalkerSet(self, WalkerAct);
}

static void WalkerLookForSnake(Walker* self) {
    Vec4 way;

    VecSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
    way.y = 0.0f;
    self->mSnakeYaw = VecYaw(&way);
    self->mSnakeDistance = VecLength(&way);
}

void WalkerFrame(Walker* self) {
    WalkerLookForSnake(self);
    WalkerThink(self);
    WalkerRun(self);
}

static void WalkerMotion(Walker* self, s32 motion, s32 frames) {
    s32 number = sMotions[motion];

    self->mMotion = motion;
    fn_7F042C94(&self->mBody, 0, number, 0, 0xFFFFFF, frames);
    if (number == self->mFastMotion) {
        fn_7F110BF4(self->mBody.mMotion, 10.0f);
    } else {
        fn_7F110BF4(self->mBody.mMotion, 5.0f);
    }
    self->mBody.mMotion->mLayers->mFlags |= 0x80000000;
}

static void WalkerSet(Walker* self, WalkerFunc update) {
    self->mUpdate = update;
    self->mTime = 0;
    self->mControl.mTurn.x = self->mControl.mTurn.z = 0;
}

static s32 WalkerActs(Walker* self) {
    if (self->mOrders & kWalkerActions) {
        WalkerSet(self, WalkerAct);
        return 1;
    }
    return 0;
}

static void WalkerNothing(Walker* self) {
}

static void WalkerStand(Walker* self, s32 time) {
    if (time == 0) {
        WalkerMotion(self, 0, 4);
    }
    if (WalkerActs(self)) {
        if (self->mGoalYaw >= 0) {
            self->mControl.mTurn.y = self->mGoalYaw;
        }
        return;
    }
    if (self->mGoalYaw >= 0) {
        WalkerSet(self, WalkerWalk);
        self->mControl.mTurn.y = self->mGoalYaw;
    }
    self->mControl.mStep = lbl_7F493220;
}

/* The sounds of this frame of the motion. */
#define PLAY_SOUNDS(self, i, list)                                                                                                  \
    list = &self->mSounds[self->mMotion];                                                                                           \
    for (i = 0; i < list->mCount; i++) {                                                                                            \
        if (list->mSounds[i].mFrame == self->mBody.mMotion->mLayers->mFrame) {                                                      \
            if (self->mHasSounds) {                                                                                                 \
                SoundPlayAt(list->mSounds[i].mSound, &self->mControl.mPosition, list->mSounds[i].mKind);                            \
            }                                                                                                                       \
            if (list->mSounds[i].mDust) {                                                                                           \
                self->mDust = list->mSounds[i].mDust;                                                                               \
            }                                                                                                                       \
        }                                                                                                                           \
    }

static void WalkerWalk(Walker* self, s32 time) {
    s32 i;
    s32 yaw = self->mGoalYaw;
    WalkerSounds* list;

    if (time == 0) {
        if (!self->mIsRunning) {
            WalkerMotion(self, 1, 4);
        } else if (self->mRunMotion < 0) {
            WalkerMotion(self, 1, 4);
        } else {
            WalkerMotion(self, self->mRunMotion + 1, 4);
        }
    }
    if (self->mMotion == 1) {
        if (self->mIsRunning) {
            WalkerMotion(self, self->mRunMotion + 1, 4);
        }
    } else if (!self->mIsRunning) {
        WalkerMotion(self, 1, 4);
    }
    if (yaw < 0) {
        WalkerSet(self, WalkerStand);
        return;
    }
    self->mControl.mTurn.y = yaw;
    PLAY_SOUNDS(self, i, list)
}

/* The motion for the lowest bit of the orders, -1: none. */
static s32 MotionForOrders(s32 orders) {
    s32 motion = -1;

    if (orders & 1) {
        motion = 2;
    } else if (orders & 2) {
        motion = 3;
    } else if (orders & 4) {
        motion = 4;
    } else if (orders & 8) {
        motion = 5;
    } else if (orders & 0x10) {
        motion = 6;
    } else if (orders & 0x20) {
        motion = 7;
    } else if (orders & 0x40) {
        motion = 8;
    } else if (orders & 0x80) {
        motion = 9;
    } else if (orders & 0x100) {
        motion = 10;
    } else if (orders & 0x200) {
        motion = 11;
    } else if (orders & 0x400) {
        motion = 12;
    } else if (orders & 0x800) {
        motion = 13;
    } else if (orders & 0x1000) {
        motion = 14;
    }
    return motion;
}

static void WalkerAct(Walker* self, s32 time) {
    s32 i;
    s32 orders = self->mOrders;
    s32 motion = MotionForOrders(orders);
    WalkerSounds* list;

    if (motion > 0 && motion != self->mMotion) {
        WalkerMotion(self, motion, 4);
    }
    if (!(orders & kWalkerActions)) {
        WalkerMotion(self, 0, 4);
        WalkerSet(self, WalkerStand);
    }
    if (self->mBody.mMotion->mLayers->mFlags & 4) {
        self->mHasEnded = 1;
        return;
    }
    PLAY_SOUNDS(self, i, list)
}

static void WalkerRun(Walker* self) {
    WalkerFunc update;
    s32 time;

    self->mHasEnded = 0;
    self->mDust = 0;
    update = self->mUpdate;
    time = self->mTime++;
    if (update == NULL) {
        update = self->mUpdate = WalkerStand;
    }
    update(self, time);
    WalkerNothing(self);
    if (self->mBreathTime && gFrames % 64 == self->mBreathTime * 16) {
        fn_7F0688AC(&self->mBody.mObject->mParts[self->mBreathPart].mMatrix);
    }
    self->mControl.mHeight = self->mBody.mHeight;
    self->mControl.x40_ = 0;
    if (self->mFall < 0 && self->mControl.mOnGround) {
        self->mFall = 0;
    }
    self->mFall -= 16;
    self->mControl.mStep.y = self->mFall;
}
