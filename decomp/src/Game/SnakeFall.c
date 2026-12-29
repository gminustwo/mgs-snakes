#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Game/GameTask.h"
#include "Game/HudFlags.h"
#include "Game/Items.h"
#include "Game/Map.h"
#include "Game/Situation.h"
#include "Game/SnakeOrder.h"
#include "Game/SnakeWork.h"
#include "Game/SoundPlace.h"

/* Snake falls from a height because a script tells him to: number 16 of what it can (Game/SnakeOrder.h). Most falls are the end of the
 * play. */

enum {
    kFallOrder = 16
};

enum {                              /* sFlags; the lower ones come with the message */
    kFallLives = 1,                 /* he gets up again; without it the play is over */
    kFallClearsF50 = 2,
    kFallAtOnce = 4,                /* doesn't wait for the end of the first motion */
    kFallSilent = 8,
    kFallOverSoon = 0x10,           /* the "game over" screen doesn't wait */
    kFallRuns = 0x8000
};

static s32 sBeginScript;            /* 805804F0  <= 0: none */
static s32 sEndScript;              /* 805804F4  when he is below sLowest, and when he lies */
static s32 sFlags;                  /* 805804F8 */
static f32 sLowest;                 /* 805804FC */
static s32 sMotions[3];             /* 80580500  he slips, falls, lies there */
static SnakeTrigger sTrigger;       /* 8058050C */
static SnakeOrder sOrder;           /* 80580514 */

static void FallAct(SnakeActor* self, s32 time);
static void FallLandAct(SnakeActor* self, s32 time);

static void FallSlipAct(SnakeActor* self, s32 time) {
    SnakeOwnSet(0x362);
    if (time == 0) {
        if (sBeginScript > 0) {
            GameScriptCallInPlay(sBeginScript, NULL);
        }
        if (!(sFlags & kFallLives)) {
            PlayOver(self);
            SnakeSharedSet(0x8000);
        }
        SnakeSetMotionFile(self, lbl_805808D8->mMotionFile);
        SnakeSetMotion(self, sMotions[0], 0, 0);
        self->mControl.mFlags |= 2;
        SnakeEyesOff(self);
        SnakeOwnSet(0x10000040000LL);
    }
    if (sFlags & kFallClearsF50) {
        self->xf50_ = 0;
    }
    SnakeFindGround(self);
    self->mControl.mStep.y = 0.0f;
    if ((self->mBody.mMotion->mLayers->mFlags & 4) || (sFlags & kFallAtOnce)) {
        SnakeBeginAct(self, FallAct);
    }
}

static void FallAct(SnakeActor* self, s32 time) {
    if (gItemFlags[SnakeItemInUse()] & 8) {
        SnakeSharedSet(0x4000);
    }
    SnakeOwnSet(0x362);
    if (time == 0) {
        SnakeSetMotion(self, sMotions[1], 0, 0);
        self->mControl.mFlags |= 2;
        self->mControl.mOnGround = 0;
        self->mFallStep = -64.0f;
        self->mFallTop = self->mControl.mPosition.y;
        if (!(sFlags & kFallSilent)) {
            SoundPlayAt(0x55, &self->mControl.mPosition, 1);
        }
    }
    if (self->mFallTop - self->mControl.mPosition.y > 1500.0f) {
        self->mControl.mFlags &= ~2;
    } else {
        SnakeOwnSet(0x40000);
    }
    if (sFlags & kFallClearsF50) {
        self->xf50_ = 0;
    }
    if (self->mControl.mPosition.y > lbl_80556DEC - 1000.0f) {
        self->mFallStep -= 8.0f;
    } else {
        self->mFallStep = -64.0f;       /* in the water */
    }
    if (time == 0) {
        if (self->mFallStep < self->mControl.mStep.y) {
            self->mControl.mStep.y = self->mFallStep;
        } else {
            self->mFallStep = self->mControl.mStep.y;
        }
    } else {
        self->mControl.mStep.y = self->mFallStep;
    }
    if (self->mFallTop - self->mControl.mPosition.y > 1500.0f) {
        Vec4 size;

        size.y = size.x = size.z = 150.0f;
        TargetInit(&self->mBlow, 0x1000001, 0, 2, &size, &lbl_7F493220);
        TargetSetKind(&self->mBlow, 0x1000000000000LL);
        TargetSetMatrixPlace(&self->mBlow, SnakePartMatrix(self, 15), gCurrentMap);
        TargetAdd(&self->mBlow);
    }
    if (self->xa70_ == 0) {
        if (self->mControl.mPosition.y < sLowest) {
            if (sEndScript > 0) {
                GameScriptCallInPlay(sEndScript, NULL);
            }
            self->xa70_ = 1;
        }
        if (self->mControl.mOnGround & 1) {
            SnakeBeginAct(self, FallLandAct);
        }
    } else if (self->xa70_ == 1) {
        if (++self->xa74_ > 90 || (sFlags & kFallOverSoon)) {
            PlayOverContinue(self);
        }
    }
}

static void FallLandAct(SnakeActor* self, s32 time) {
    SnakeOwnSet(0x362);
    if (time == 0) {
        if ((sFlags & kFallLives) && SnakeSharedHas(0x8000)) {
            SnakeSetMotionFile(self, self->xf80_);
            SnakeSetMotion(self, lbl_805808DC->mMore[12], 0, 6);
            sFlags &= ~kFallLives;
        } else {
            SnakeSetMotion(self, sMotions[2], 0, 0);
        }
        self->mControl.mFlags &= ~2;
        self->mBody.mMotion->x44_ = self->mControl.mHeight;
        self->mBody.mMotion->x4c_ = self->mControl.mHeight;
    }
    if (sFlags & kFallClearsF50) {
        self->xf50_ = 0;
    }
    if (self->mBody.mMotion->mLayers->mFlags & 4) {
        if (sEndScript > 0) {
            GameScriptCallInPlay(sEndScript, NULL);
        }
        if (!(sFlags & kFallLives)) {
            fn_7F290FB0(self, 0);
            PlayOverContinue(self);
        } else {
            HudFlagsClear(3);
            fn_7F290F68(self);
            SnakeSharedClear(0x2000);
            SnakeEndUnhurt(self);
            SnakeFindPlace(self);
            SnakeBeginAct(self, lbl_7F485D9C[0]);
            self->mControl.xb4_ &= ~0x2000000;
            sFlags &= ~kFallRuns;
        }
    }
}

/* The message's words: the number, sMotions, sLowest, sFlags, sBeginScript, sEndScript. */
static s32 FallOrder(SnakeActor* self, Message* message, s32 count) {
    message->mWordCount = count;
    sFlags = 0;
    if ((self->mActName == 0x841DBA && SnakeFrame(self) > 73) || self->mActName == 0x2C5D78 || self->mActName == 0x2C765) {
        SnakeOwnClear(0x40000000040LL);
        SnakeSharedClear(0x1000);
        fn_7F290FD0(self, 0);
        if (self->mActName == 0x2C765) {
            if ((lbl_805808D4->x12_ & 4) || gState->mLife <= 0) {
                sFlags |= kFallSilent;
            }
        }
    }
    SnakeOwnClear(0x80);
    sMotions[0] = message->mWords[1];
    sMotions[1] = message->mWords[2];
    sMotions[2] = message->mWords[3];
    sLowest = message->mWords[4];
    sFlags |= message->mWords[5];
    sBeginScript = message->mWords[6];
    sEndScript = message->mWords[7];
    SnakeLeanReset(self);
    SnakeSetUnhurt(self, 0);
    SnakeEyesOff(self);
    SnakeLetGo(self);
    fn_7F29E1C4();
    SnakeOwnClear(0x80);
    SnakeSharedClear(0x200);
    SnakeOwnSet(0x342);
    SnakeSharedSet(0x2000);
    HudFlagsSet(3);
    self->mControl.xb4_ |= 0x2000000;
    self->mWeaponState = 3;
    SnakeBeginUpperAct(self, NULL);
    SnakeBeginAct(self, FallSlipAct);
    message->mWordCount = 0;
    sFlags |= kFallRuns;
    return 1;
}

/* The message may be among those he has kept, */
static s32 FallFindKept(SnakeActor* self) {
    s32 count = self->mMessageCount;
    Message* message = self->mMessages;

    while (--count >= 0) {
        if (message->mWords[0] == kFallOrder) {
            if (FallOrder(self, message, message->mWordCount)) {
                return 1;
            }
        }
        message++;
    }
    return 0;
}

/* or among those of this frame. */
static s32 FallFindNew(SnakeActor* self) {
    Message* message;
    s32 count = MessagesFor(self->mControl.mName, &message);

    while (--count >= 0) {
        if (message->mWords[0] == kFallOrder) {
            if (FallOrder(self, message, message->mWordCount)) {
                return 1;
            }
        }
        message++;
    }
    return 0;
}

/* When he is dead he follows no orders any more, but he still falls (a guess). */
static s32 FallAsk(SnakeActor* self) {
    if (SnakeSharedHas(0x8000) && !(sFlags & kFallRuns)) {
        if (FallFindKept(self)) {
            return 1;
        }
        if (FallFindNew(self)) {
            return 1;
        }
    }
    return 0;
}

/* A script's command: from now on he knows the number. */
s32 SnakeFallCommand(void) {
    SnakeOrderAdd(&sOrder, kFallOrder, FallOrder, NULL);
    SnakeTriggerAdd(&sTrigger, FallAsk);
    sEndScript = 0;
    sBeginScript = 0;
    sFlags = 0;
    return 0;
}
