#include "Engine/GameState.h"
#include "Game/Jeep.h"
#include "Game/JeepChase.h"
#include "Game/JeepLiquid.h"

/* What Liquid in his jeep is to do (JeepLiquid.mOrders): he looks where Snake is, aims there, shoots three times, and takes cover. */

enum {                              /* JeepLiquid.x5d0_[2] */
    kStepLook = 0,
    kStepAim = 1,
    kStepAimRight = 2,
    kStepAimLeft = 3,
    kStepReload = 4
};

#define PLAN(self) ((self)->x5d0_[1])       /* 0: he fights, 1: he only takes cover */
#define STEP(self) ((self)->x5d0_[2])

enum { kMotionAim = 1, kMotionAimLeft = 2, kMotionAimRight = 3, kMotionHurt = 20 };       /* as in Game/JeepLiquid.c */

enum {                              /* JeepChase.mLiquid */
    kLiquidIsThrown = 2,            /* his jeep ran into Snake's */
    kLiquidWaits = 0x1000,          /* his jeep turns or comes near */
    kLiquidGoesOn = 0x2000,         /* it is where it wanted to be */
    kLiquidStoops = 0x8000,         /* a guess */
    kLiquidPeaceful = 0x10000000
};

static s16 sPauses[5] = {16, 16, 16, 12, 5};        /* by difficulty: half the frames until he shoots, less 6 */

static s32 sPause;                  /* 805592B8 */

/* What doesn't wait for the end of a step. 1: that is all for now. */
static s32 DecideAtOnce(JeepLiquid* self) {
    s32 told = gJeepChase.mLiquid;

    if (told & kLiquidWaits) {
        STEP(self) = kStepReload;
        self->mDecideTime = 0;
        self->mOrders |= kLiquidReloads;
        return 1;
    }
    if (told & kLiquidIsThrown) {
        self->mOrders |= kLiquidFalls;
    } else if (told & kLiquidStoops) {
        self->mOrders = kLiquidDucks;
        return 1;
    } else if (self->mMotion == kMotionHurt) {
        STEP(self) = kStepReload;
        self->mDecideTime = 0;
        self->mOrders |= kLiquidReloads;
        return 1;
    }
    return 0;
}

static void DecideLook(JeepLiquid* self) {
    if (DecideAtOnce(self)) {
        return;
    }
    if (self->mSnakeDistance < 4000 || self->mIsHurried != 0) {
        if (self->mSnakeYaw > 0x600 && self->mSnakeYaw < 0xA00) {
            STEP(self) = kStepAim;
            self->mDecideTime = 0;
            return;
        }
        if (self->mSnakeYaw > 0x200 && self->mSnakeYaw < 0x600) {
            STEP(self) = kStepAimLeft;
            self->mDecideTime = 0;
            return;
        }
        if (self->mSnakeYaw > 0xA00 && self->mSnakeYaw < 0xE00) {
            STEP(self) = kStepAimRight;
            self->mDecideTime = 0;
            return;
        }
    }
    self->mDecideTime++;
}

static void DecideAim(JeepLiquid* self) {
    if (DecideAtOnce(self)) {
        return;
    }
    if (self->mMotion != kMotionAim) {
        self->mDecideTime = 0;
    }
    if (self->mDecideTime > 150) {
        STEP(self) = kStepLook;
        self->mDecideTime = 0;
        return;
    }
    if (self->mDecideTime == (sPause + 6) * 2 || self->mDecideTime == (sPause + 9) * 2 || self->mDecideTime == (sPause + 12) * 2) {
        self->mOrders |= kLiquidShoots;
    }
    self->mOrders |= kLiquidAims;
    self->x5c8_ = self->mSnakeYaw;
    self->mDecideTime++;
}

static void DecideAimRight(JeepLiquid* self) {
    if (DecideAtOnce(self)) {
        return;
    }
    if (self->mMotion != kMotionAimRight) {
        self->mDecideTime = 0;
    }
    if (self->mDecideTime > 150) {
        STEP(self) = kStepLook;
        self->mDecideTime = 0;
        return;
    }
    if (self->mDecideTime == (sPause + 6) * 2 || self->mDecideTime == (sPause + 9) * 2 || self->mDecideTime == (sPause + 12) * 2) {
        self->mOrders |= kLiquidShoots;
    }
    self->mOrders |= kLiquidAimsRight;
    self->x5c8_ = self->mSnakeYaw;
    self->mDecideTime++;
}

static void DecideAimLeft(JeepLiquid* self) {
    if (DecideAtOnce(self)) {
        return;
    }
    if (self->mMotion != kMotionAimLeft) {
        self->mDecideTime = 0;
    }
    if (self->mDecideTime > 150) {
        STEP(self) = kStepLook;
        self->mDecideTime = 0;
        return;
    }
    if (self->mDecideTime == (sPause + 6) * 2 || self->mDecideTime == (sPause + 9) * 2 || self->mDecideTime == (sPause + 12) * 2) {
        self->mOrders |= kLiquidShoots;
    }
    self->mOrders |= kLiquidAimsLeft;
    self->x5c8_ = self->mSnakeYaw;
    self->mDecideTime++;
}

static void DecideReload(JeepLiquid* self) {
    s32 told = gJeepChase.mLiquid;

    self->mOrders |= kLiquidReloads;
    if (self->mDecideTime > 120 || told & kLiquidGoesOn) {
        self->mIsHurried = 1;
        STEP(self) = kStepLook;
    }
    if (told & kLiquidIsThrown) {
        self->mOrders |= kLiquidFalls;
        STEP(self) = kStepAim;
    }
    self->mDecideTime++;
}

static void CoverStand(JeepLiquid* self) {
    if (gJeepChase.mLiquid & kLiquidWaits) {
        STEP(self) = kStepReload;
        self->mDecideTime = 0;
        self->mOrders |= kLiquidReloads;
        return;
    }
    self->mDecideTime++;
}

static void CoverReload(JeepLiquid* self) {
    s32 told = gJeepChase.mLiquid;

    self->mOrders |= kLiquidReloads;
    if (told & kLiquidGoesOn) {
        STEP(self) = kStepLook;
    }
    self->mDecideTime++;
}

static void PlanFight(JeepLiquid* self) {
    switch (STEP(self)) {
    case kStepLook:
        DecideLook(self);
        break;
    case kStepAim:
        DecideAim(self);
        break;
    case kStepAimRight:
        DecideAimRight(self);
        break;
    case kStepAimLeft:
        DecideAimLeft(self);
        break;
    case kStepReload:
        DecideReload(self);
        break;
    }
}

static void PlanCover(JeepLiquid* self) {
    switch (STEP(self)) {
    case kStepLook:
        CoverStand(self);
        break;
    case kStepReload:
        CoverReload(self);
        break;
    }
}

static void Decide(JeepLiquid* self) {
    switch (PLAN(self)) {
    case 0:
        PlanFight(self);
        break;
    case 1:
        PlanCover(self);
        break;
    }
    if (gJeepChase.mLiquid & kLiquidPeaceful) {
        PLAN(self) = 1;
    } else {
        PLAN(self) = 0;
    }
}

void fn_7F09C088(JeepLiquid* self) {
    self->x5c8_ = -1;
    self->mOrders = 0;
    switch (gState->mDifficulty) {
    case 10:
        sPause = sPauses[0];
        break;
    case 20:
        sPause = sPauses[1];
        break;
    case 30:
        sPause = sPauses[2];
        break;
    case 40:
        sPause = sPauses[3];
        break;
    case 50:
        sPause = sPauses[4];
        break;
    }
    switch (self->x5d0_[0]) {
    case 0:
        Decide(self);
        break;
    }
    gJeepChase.mLiquid &= ~0xFFFF;
    self->x5e4_++;
}
