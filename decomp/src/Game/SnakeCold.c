#include "Engine/GameState.h"
#include "Engine/Script.h"
#include "Game/GunFume.h"
#include "Game/Situation.h"
#include "Game/SnakeOrder.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/StatusSet.h"
#include "Game/MerylAlly.h"

/* Snake has caught a cold: when he has stood still for a while he sneezes, and the guards hear it. A script gives him the cold, medicine
 * (Game/ItemWindow.c) takes it away. */

#define kHasCold 0x800000000000000LL        /* of gSnakeStatus */

enum {                              /* SnakeActor.mActName, when he can sneeze (guesses) */
    kActStands = 0x42D644,
    kActCrouches = 0x1E7764,
    kActWall = 0xA5D059
};

static s32 sSneezes;                /* 805806B0 */
static s32 sTime;                   /* 805806B4  frames since the last one */
static s32 sMotion;                 /* 805806B8 */
static SnakeTrigger sTrigger;       /* 805806BC */

void SnakeCatchCold(void);

static void SnakeSneezeAct(SnakeActor* self, s32 time) {
    if (time == 0) {
        SnakeSetMotion(self, sMotion, 0, 6);
    }
    SnakeOwnSet(0x300);
    SnakeSharedSet(0x6000000);
    if (SnakeFramePassed(self, 14) && !fn_7F2BBBE0() && fn_7F2BBB3C()) {
        ActorLink(self, NewGunFumes(&self->mBody.mObject->mParts[12].mMatrix));
        SoundPlayAt(0x512, &self->mControl.mPosition, 1);
        self->xa70_ = 1;
    }
    if (self->xa70_ > 0 && !fn_7F2BBBE0() && fn_7F2BBB3C()) {
        if (++self->xa70_ >= 60) {
            NoiseMake(6, &self->mControl.mPosition, self->mControl.mMapBit);
            self->xa70_ = 0;
        }
    }
    if ((self->mBody.mMotion->mLayers->mFlags & 4) || fn_7F2BBBE0() || !fn_7F2BBB3C()) {
        if ((self->mBody.mMotion->mLayers->mFlags & 4) && self->xa70_ != 0) {
            NoiseMake(6, &self->mControl.mPosition, self->mControl.mMapBit);
        }
        if (SnakeSharedHas(0x40)) {
            SnakeBeginAct(self, SnakeLeanAct);
        } else {
            SnakeBeginAct(self, lbl_7F485D9C[self->xf40_]);
        }
        sSneezes = 0;
        sTime = 0;
    }
}

static s32 SnakeSneezeAsk(SnakeActor* self) {
    s32 act;
    SnakeMotions* motions;
    s32 motion;

    if (gState->mHasCold == 1 && !SnakeSharedHas(kHasCold)) {
        SnakeCatchCold();
    }
    if (sSneezes == 1 && self->mAct != SnakeSneezeAct) {
        sSneezes = 0;
        sTime = 0;
        return 0;
    }
    if ((!SnakeSharedHas(kHasCold) && !SnakeStatus(0, 0x8000000000000080LL)) || sSneezes == 1) {
        return 0;
    }
    if (self->mUpperAct != NULL) {
        sSneezes = 0;
        sTime = 0;
        return 0;
    }
    if (gState->x13e_ == 1) {
        sSneezes = 0;
        sTime = 0;
        return 0;
    }
    act = self->mActName;
    if (act != kActStands && act != kActCrouches && act != kActWall) {
        sSneezes = 0;
        sTime = 0;
        return 0;
    }
    if (GameStatus(0x78000000)) {
        sSneezes = 0;
        sTime = 0;
        return 0;
    }
    motions = lbl_805808DC;
    if (act == kActStands && self->mLowMotion != motions->mMotions[0]) {
        sSneezes = 0;
        sTime = 0;
        return 0;
    }
    if (sSneezes == 0 && ++sTime >= gState->x12e_) {
        SnakeOwnSet(0x300);
        SnakeSharedSet(0x6000000);
        if (act == kActWall) {
            motion = motions->mMore[62];
        } else {
            motion = motions->mMore[self->xf40_ + 59];
        }
        sMotion = motion;
        self->mWeaponState = 3;
        SnakeBeginUpperAct(self, NULL);
        SnakeBeginAct(self, SnakeSneezeAct);
        sSneezes = 1;
        return 1;
    }
    return 0;
}

/* The script's command 0x94D09E. */
s32 SnakeColdCommand(void) {
    SnakeTriggerAdd(&sTrigger, SnakeSneezeAsk);
    sSneezes = 0;
    sTime = 0;
    return 0;
}

void SnakeCatchCold(void) {
    fn_7F07AA5C(kHasCold, 0);
    if (gState->mHasCold == 0) {
        gState->mColdSince = gState->mFrames;
    }
    gState->mHasCold = 1;
}

/* The script's command 0xB508B7; "t": seconds between the sneezes. */
s32 SnakeCatchColdCommand(void) {
    if (ScriptFind('t')) {
        gState->x12e_ = ScriptNextNumber() * 60;
    }
    SnakeCatchCold();
    return 0;
}

s32 fn_7F28C97C(void) {
    SnakeStatusClear(kHasCold, 0);
    gState->mHasCold = 0;
    gState->x130_ = 0;
    return 0;
}
