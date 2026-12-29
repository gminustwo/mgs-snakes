#include "Engine/GameState.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Game/BigExplosion.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/HudFlags.h"
#include "Game/Ninja.h"
#include "Game/Status.h"
#include "Game/StatusSet.h"
#include "Game/StreamPlayer.h"
#include "Game/TankCamera.h"
#include "Sound/Voice.h"

/* What the ninja does next. His fight has phases (mPhase), a phase has states (mState) and a state steps (mStep); there is a function for
 * every state of every phase. It runs the step's own function (NinjaSteps.c), and when that is over picks the next step, or state, or
 * phase: by his life, how far Snake is, and what hit him. */


/* Kinds of weapons in mHit and mLastHit, as MerylAlly.c tells them apart. */
#define HIT_BLOWS 0x0000030310000000LL
#define HIT_KNOCK 0x0000000200000000LL
#define HIT_OTHERS 0x203E0LL        /* not known */
#define HIT_BULLETS 0x000800000004801CLL

#define PLAY_GOES_ON() (gPlayStopWait == 0 && gState->mLife > 0)

#define NEXT_STEP(step)        \
    self->mStep = step;        \
    self->mStepTime = 0

#define NEXT_STATE(state, step) \
    self->mState = state;       \
    self->mStep = step

#define NEXT_PHASE(phase, state, step) \
    self->mPhase = phase;              \
    self->mState = state;              \
    self->mStep = step

#define SAY(text, sound)                                               \
    self->mStream = StreamPlayVoice(self->mTexts[text], 0, 0x10);      \
    self->mVoice = fn_800501FC(sound, 100, &self->mControl.mPosition, 0, 0, 0, 11, 0, 0, 0x20)

/* A scene: Snake stands still. */
#define SCENE_BEGIN()          \
    HudFlagsSet(0xB);          \
    GameStatusSet(0x20000000); \
    gPads[0].mFlags |= kPadOffInPause | kPadOffByScript | kPadOff

#define SCENE_END()                                                    \
    gGameStatus &= ~0x40;                                              \
    fn_7F02D178(1);                                                    \
    HudFlagsClear(0xB);                                                \
    GameStatusClear(0x20000000);                                       \
    gPads[0].mFlags &= ~(kPadOffInPause | kPadOffByScript | kPadOff);  \
    NinjaGiveThings(self)

/* Scenes. 1: over */

static s32 NinjaSceneStands(Ninja* self) {
    s32 time = self->mStepTime;

    if (time == 20 && PLAY_GOES_ON()) {
        SAY(3, 0x154A);
    }
    if (time > 60 && (self->mBody.mMotion->mLayers->mFlags & 4) && fn_80051BB0(self->mVoice, 0, 0) == 0) {
        NinjaSetFilm(2);
        SCENE_END();
        return 1;
    }
    self->mTurnTo = self->mSnakeYaw;
    if (time == 0) {
        self->mAction = 10;
    }
    self->mStepTime++;
    return 0;
}

static s32 NinjaScenePhase3(Ninja* self) {
    if (self->mStepTime == 0) {
        if (fn_80051BB0(self->mVoice, 0, 0) == 0 && PLAY_GOES_ON()) {
            SAY(1, 0x1546);
        }
        if (self->mPhaseScript >= 0) {
            ScriptCall(self->mPhaseScript, NULL);
        }
    }
    if (self->mStepTime > 2) {
        return 1;
    }
    self->mTurnTo = self->mSnakeYaw;
    self->mAction = 8;
    self->mStepTime++;
    return 0;
}

static s32 NinjaSceneStealth(Ninja* self) {
    if (self->mStepTime == 0 && PLAY_GOES_ON()) {
        gGameStatus |= 0x40;
        NinjaSetFilm(7);
    }
    if (self->mStepTime == 60 && fn_80051BB0(self->mVoice, 0, 0) == 0 && PLAY_GOES_ON()) {
        SAY(12, 0x155C);
    }
    self->mAction = 0x17;
    if (self->mStepTime > 60 && fn_80051BB0(self->mVoice, 0, 0) == 0) {
        return 1;
    }
    self->mStepTime++;
    return 0;
}

static s32 NinjaSceneStealth2(Ninja* self) {
    if (self->mStepTime == 0 && fn_80051BB0(self->mVoice, 0, 0) == 0 && PLAY_GOES_ON()) {
        SAY(14, 0x1560);
    }
    self->mAction = 0x17;
    if (self->mStepTime == 270) {
        return 1;
    }
    self->mStepTime++;
    return 0;
}

static s32 NinjaSceneStealth3(Ninja* self) {
    self->mFlags |= 2;
    if (self->mStepTime == 0) {
        NinjaGoalHide(self);
        self->mAction = 5;
    }
    if (self->mStepTime == 60 && PLAY_GOES_ON()) {
        NinjaSetFilm(6);
    }
    if (self->mStepTime > 260 && fn_80051BB0(self->mVoice, 0, 0) == 0) {
        NinjaSetFilm(1);
        SCENE_END();
        return 1;
    }
    self->mStepTime++;
    return 0;
}

static s32 NinjaScenePhase0(Ninja* self) {
    if (self->mStepTime == 0 && PLAY_GOES_ON()) {
        gGameStatus |= 0x40;
        NinjaSetFilm(8);
    }
    if (self->mStepTime == 60 && fn_80051BB0(self->mVoice, 0, 0) == 0 && PLAY_GOES_ON()) {
        SAY(5, 0x154E);
    }
    if (self->mStepTime == 260 && fn_80051BB0(self->mVoice, 0, 0) == 0 && PLAY_GOES_ON()) {
        SAY(10, 0x1553);
    }
    self->mTurnTo = self->mSnakeYaw;
    self->mAction = 0x18;
    if ((self->mBody.mMotion->mLayers->mFlags & 4) && fn_80051BB0(self->mVoice, 0, 0) == 0) {
        NinjaSetFilm(1);
        SCENE_END();
        return 1;
    }
    self->mStepTime++;
    return 0;
}

/* State 0, how each phase begins */

static void NinjaBegin0(Ninja* self) {
    switch (self->mStep) {
    case 0:
        NinjaStepScene(self);
        break;
    case 1:
        NinjaStepScene2(self);
        break;
    }
}

static void NinjaBegin1(Ninja* self) {
    switch (self->mStep) {
    case 0x18:
        NinjaStepWaitNear(self);
        break;
    case 7:
        if (NinjaStepJumpAside(self)) {
            self->mStep = 0x18;
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    case 0x20:
        NinjaStepSeesWeapon(self);
        break;
    }
}

static void NinjaBegin3(Ninja* self) {
    switch (self->mStep) {
    case 0:
        if (NinjaStepNone2(self)) {
            NEXT_STATE(7, 0x18);
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    case 0x18:
        NinjaStepWaitNear2(self);
        break;
    case 0x24:
        if (NinjaStepSay(self)) {
            NEXT_STEP(0x18);
        }
        if (NinjaIsHit4(self)) {
            self->mStepTime = 0;
            self->mStateTime = 0;
            self->x27d4_ = 1;
        }
        break;
    case 5:
        if (NinjaStepVanishToSnake(self)) {
            NEXT_STEP(0x18);
        }
        break;
    case 7:
        if (NinjaStepJumpAside(self)) {
            self->mStep = 0x18;
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    }
}

static void NinjaBegin2(Ninja* self) {
    switch (self->mStep) {
    case 0:
        if (NinjaStepNone(self)) {
            NinjaGoalMiddle(self);
            NEXT_STEP(5);
        }
        break;
    case 5:
        if (NinjaStepVanish2(self)) {
            self->mStep = 0x17;
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    case 0x17:
        if (NinjaStepWait(self) > 300) {
            NEXT_STATE(4, 10);
            self->mStateTime = 0;
            self->mStepTime = 0;
        } else {
            self->mAction = 0x16;
        }
        break;
    }
}

static void NinjaBegin4(Ninja* self) {
    switch (self->mStep) {
    case 5:
        if (NinjaStepVanishFar(self)) {
            NEXT_STEP(0x17);
        }
        break;
    case 0x17:
        if (NinjaStepWait(self) > 300 || self->mSnakeDistance < 3000) {
            self->mStep = 0;
            self->mStepTime = 0;
            return;
        }
        self->mAction = 0x16;
        break;
    case 0:
        if (NinjaStepCopies(self)) {
            lbl_805618CC = 1;
            NinjaGoalCopy(self);
            NEXT_STEP(3);
            return;
        }
        break;
    case 3:
        self->mFlags |= 4;
        if (NinjaStepVanish(self)) {
            NEXT_STATE(2, 8);
            self->mStepTime = 0;
        }
        break;
    }
    if (self->mHit != 0) {
        NEXT_STATE(7, 0x1F);
        if (self->mActors[0] != NULL) {
            ActorEnd(self->mActors[0]);
            self->mActors[0] = NULL;
        }
        if (self->mActors[1] != NULL) {
            ActorEnd(self->mActors[1]);
            self->mActors[1] = NULL;
        }
        self->mStepTime = 0;
        self->mStateTime = 0;
    }
}

static void NinjaBegin6(Ninja* self) {
    switch (self->mStep) {
    case 0:
        if (fn_7F0C4E18(self)) {
            NEXT_STATE(1, 6);
            self->mStepTime = 0;
            self->mPlaces = 0;
        }
        break;
    }
}

/* State 7, he was hit */

static void NinjaHurt0(Ninja* self) {
    switch (self->mStep) {
    case 0x17:
        if (NinjaStepHurt(self)) {
            if (self->mLastHit == HIT_BULLETS) {
                if (self->mSnakeDistance < 1400) {
                    NEXT_STATE(5, 5);
                } else {
                    NEXT_STATE(3, 8);
                }
            } else if (self->mLife <= 0) {
                NEXT_PHASE(7, 0, 0);
            } else {
                self->mStep = 0x23;
            }
            self->mStepTime = 0;
        }
        break;
    case 0x1C:
        if (fn_7F0C55EC(self)) {
            NEXT_STEP(0x23);
        }
        break;
    case 0x23:
        if (NinjaStepTease(self)) {
            if (self->mSnakeDistance < 1400) {
                NEXT_STATE(5, 5);
            } else {
                NEXT_STATE(3, 8);
            }
            self->mStepTime = 0;
        } else {
            self->mAction = 0x16;
        }
        break;
    case 5:
        if (NinjaStepVanish2(self)) {
            NEXT_STATE(3, 8);
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    }
}

/* State 9, he is stunned (a guess) */

static void NinjaStunned0(Ninja* self) {
    switch (self->mStep) {
    case 0x17:
        self->x2824_ = 1;
        if (NinjaStepHurt(self)) {
            if (self->mLife <= 0) {
                NEXT_PHASE(7, 0, 0);
            } else {
                self->mStep = 0x1C;
            }
            self->mStepTime = 0;
        }
        break;
    case 0x1D:
        self->x2824_ = 1;
        if (NinjaStepStunned(self)) {
            self->mStepTime = 0;
        }
        break;
    case 0x1C:
        if (NinjaStepRecover(self)) {
            if (self->mSnakeDistance < 1400) {
                NEXT_STATE(5, 5);
            } else {
                NEXT_STATE(3, 8);
            }
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    }
}

static void NinjaStunned1(Ninja* self) {
    switch (self->mStep) {
    case 0x17:
        self->x2824_ = 1;
        if (NinjaStepHurt(self)) {
            if (self->mLife <= 0) {
                NEXT_PHASE(7, 0, 0);
            } else {
                self->mStep = 0x1C;
            }
            self->mStepTime = 0;
        }
        break;
    case 0x1D:
        self->x2824_ = 1;
        if (NinjaStepStunned(self)) {
            self->mStepTime = 0;
        }
        break;
    case 0x1C:
        if (NinjaStepRecover(self)) {
            if (self->mLife <= 120) {
                NinjaGoalFarther(self);
                NEXT_PHASE(2, 8, 5);
            } else {
                NinjaGoalAnyPoint(self);
                NEXT_STATE(1, 0x1A);
            }
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    }
}

static void NinjaStunned2(Ninja* self) {
    switch (self->mStep) {
    case 0x17:
        self->x2824_ = 1;
        if (NinjaStepHurt(self)) {
            if (self->mLife <= 0) {
                NEXT_PHASE(7, 0, 0);
            } else {
                self->mStep = 0x1C;
            }
            self->mStepTime = 0;
        }
        break;
    case 0x1D:
        self->x2824_ = 1;
        switch (NinjaStepStunned(self)) {
        case 2:
            self->mCount++;
            self->mStepTime = 0;
            break;
        case 1:
            self->mStepTime = 0;
            break;
        default:
            self->mFlags |= 2;
            break;
        }
        break;
    case 0x1C:
        if (NinjaStepRecover(self)) {
            if (self->mCount >= 3) {
                NinjaGoalFarther(self);
                NEXT_PHASE(0, 8, 5);
            } else {
                NEXT_STATE(4, 10);
            }
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    }
}

static void NinjaHurt1(Ninja* self) {
    s32 often;

    switch (self->mStep) {
    case 0x17:
        if (NinjaStepHurt(self)) {
            if (self->mLife <= 0) {
                NEXT_PHASE(7, 0, 0);
            } else if (gGameStatus & 0x10) {
                NEXT_STATE(9, 0x1C);
            } else if (self->mLastHit == HIT_BLOWS) {
                if (self->mFalls == 0) {
                    self->mFalls = 2;
                    NinjaGoalFarther(self);
                    NEXT_STATE(8, 5);
                } else if (self->mLife <= 120) {
                    NinjaGoalFarther(self);
                    NEXT_PHASE(2, 8, 5);
                } else {
                    self->mCount++;
                    switch (gState->mDifficulty) {
                    case 30:
                        often = 3;
                        break;
                    case 40:
                    case 50:
                        often = 2;
                        break;
                    default:
                        often = 4;
                        break;
                    }
                    if (self->mCount % often == 0) {
                        NEXT_STATE(6, 0x13);
                    } else {
                        self->mStep = 7;
                    }
                }
            } else {
                NinjaGoalAnyPoint(self);
                NEXT_STATE(1, 0x1A);
            }
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    case 0x22:
        if (NinjaStepHurt(self)) {
            self->mStep = 7;
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    case 7:
        if (NinjaStepJumpAside(self)) {
            if (self->mSnakeDistance < 1000) {
                NEXT_STATE(6, 0xF);
            } else if (self->mSnakeDistance < 5000) {
                NEXT_STATE(6, 0x10);
            } else if (self->x2828_) {
                NinjaGoalAnyPoint(self);
                NEXT_STATE(1, 0x1A);
            } else {
                NEXT_STATE(0, 0x18);
            }
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    case 5:
        if (NinjaStepVanish2(self)) {
            NinjaGoalAnyPoint(self);
            NEXT_STATE(1, 0x1A);
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    case 6:
        break;
    }
}

static void NinjaHurt2(Ninja* self) {
    switch (self->mStep) {
    case 0x17:
        if (NinjaStepHurt(self)) {
            if (self->mLastHit == HIT_BLOWS) {
                self->mCount++;
            }
            if (self->mLife <= 0) {
                NEXT_PHASE(7, 0, 0);
            } else if (self->mCount >= 3) {
                NinjaGoalFarther(self);
                NEXT_PHASE(0, 8, 5);
            } else {
                NEXT_STATE(4, 10);
            }
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    case 0x22:
        if (NinjaStepHurt(self)) {
            NEXT_STATE(4, 10);
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    case 0x1C:
        if (fn_7F0C55A8(self)) {
            NEXT_PHASE(0, 3, 8);
            self->mStepTime = 0;
        }
        break;
    case 0x19:
        if (NinjaStepJumpAway(self)) {
            if (self->mLife <= 90) {
                NEXT_PHASE(4, 0, 0);
            } else {
                NEXT_STATE(1, 6);
            }
            self->mStepTime = 0;
        }
        break;
    }
}

static void NinjaStunned3(Ninja* self) {
    switch (self->mStep) {
    case 0x17:
        self->x2824_ = 1;
        if (NinjaStepHurt(self)) {
            self->mStep = 0x1C;
            self->mStateTime = 0;
            self->mStepTime = 0;
        } else {
            self->x2824_ = 1;
        }
        break;
    case 0x1D:
        self->x2824_ = 1;
        switch (NinjaStepStunned(self)) {
        case 1:
            self->mFalls = 0;
            self->mStateTime = 0;
            self->mStepTime = 0;
            break;
        case 2:
            self->mFalls++;
            self->mStateTime = 0;
            self->mStepTime = 0;
            break;
        }
        break;
    case 0x1C:
        if (NinjaStepRecover(self)) {
            if (self->mFalls < 2) {
                NEXT_STATE(8, 0x26);
            } else {
                NinjaGoalFarther(self);
                NEXT_STATE(8, 5);
            }
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    }
}

static void NinjaHurt3(Ninja* self) {
    switch (self->mStep) {
    case 0x17:
        if (NinjaStepHurt(self)) {
            if (gGameStatus & 0x10) {
                NEXT_STATE(9, 0x1C);
            } else if (self->mFalls < 2) {
                self->mStep = 7;
            } else {
                NinjaGoalFarther(self);
                NEXT_STATE(8, 5);
            }
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    case 0x22:
        if (NinjaStepHurt(self)) {
            NEXT_STATE(0, 0x18);
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    case 5:
        if (NinjaStepVanish2(self)) {
            NEXT_STATE(8, 0x26);
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    case 7:
        if (NinjaStepJumpAside(self)) {
            if (self->mFalls == 0) {
                NEXT_STATE(8, 0x26);
            } else {
                NEXT_STATE(0, 0x24);
            }
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    case 6:
        break;
    }
}

static void NinjaHurt4(Ninja* self) {
    switch (self->mStep) {
    case 0x17:
        if (NinjaStepWait(self) > 60) {
            NEXT_STATE(0, 5);
            self->mStepTime = 0;
        } else {
            self->mAction = 0x17;
            if (self->mHit != 0) {
                NEXT_STATE(7, 0x19);
                self->mStepTime = 0;
                self->mStateTime = 0;
            }
        }
        break;
    case 0x19:
        if (NinjaStepJumpAway(self)) {
            if (self->mLife <= 60) {
                NEXT_PHASE(0, 3, 8);
            } else {
                NEXT_STATE(0, 5);
            }
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    case 0x1D:
        if (fn_7F0C5788(self)) {
            ActorEnd(self);
        }
        break;
    case 0x1F:
        if (NinjaStepStand2(self)) {
            NEXT_STATE(6, 0xE);
            self->mStepTime = 0;
        }
        break;
    }
}

static void NinjaHurt6(Ninja* self) {
    switch (self->mStep) {
    case 0x17:
        if (NinjaStepAwaitEnd(self)) {
            NEXT_STEP(0x1D);
        }
        break;
    case 0x1D:
        if (fn_7F0C5788(self)) {
            ActorEnd(self);
        }
        break;
    }
}

/* State 8, the scene before the next phase */

static void NinjaScene3(Ninja* self) {
    switch (self->mStep) {
    case 5:
        SCENE_BEGIN();
        if (NinjaStepVanishScene(self)) {
            self->mStep = 0x24;
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    case 0x24:
        SCENE_BEGIN();
        if (NinjaSceneStands(self)) {
            NEXT_PHASE(1, 2, 8);
            self->mCount = 0;
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    case 0x26:
        if (NinjaScenePhase3(self)) {
            NEXT_PHASE(3, 0, 0x18);
            self->x2828_ = 1;
            self->mCount = 0;
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    }
}

static void NinjaScene2(Ninja* self) {
    SCENE_BEGIN();
    switch (self->mStep) {
    case 5:
        if (NinjaStepVanishScene(self)) {
            self->mStep = 0x24;
            self->mStateTime = 0;
            self->mStepTime = 0;
            self->mCount = 0;
        }
        break;
    case 0x24:
        if (NinjaSceneStealth(self)) {
            self->mStep = 0x25;
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    case 0x25:
        if (NinjaSceneStealth2(self)) {
            self->mStep = 0x26;
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    case 0x26:
        if (NinjaSceneStealth3(self)) {
            NEXT_STATE(4, 0xB);
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    }
}

static void NinjaScene1(Ninja* self) {
    SCENE_BEGIN();
    switch (self->mStep) {
    case 5:
        if (NinjaStepVanishScene(self)) {
            self->mStep = 0x24;
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    case 0x24:
        if (NinjaSceneStands(self)) {
            NEXT_STATE(2, 8);
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    }
}

static void NinjaScene0(Ninja* self) {
    SCENE_BEGIN();
    switch (self->mStep) {
    case 5:
        if (NinjaStepVanishScene(self)) {
            self->mStep = 0x24;
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    case 0x24:
        if (NinjaScenePhase0(self)) {
            NEXT_STATE(3, 8);
            self->mCount = 0;
            self->mStateTime = 0;
            self->mStepTime = 0;
        }
        break;
    }
}

static void NinjaBegin5(Ninja* self) {
    switch (self->mStep) {
    case 0:
        if (NinjaStepAside(self)) {
            NinjaGoalCopy(self);
            NEXT_STEP(5);
        }
        break;
    case 5:
        self->mFlags |= 4;
        if (NinjaStepVanish(self)) {
            NEXT_STATE(2, 8);
            self->mStepTime = 0;
        }
        break;
    }
}

/* State 1, he goes along his way */

static void NinjaWay0(Ninja* self) {
    switch (self->mStep) {
    case 0x1A:
        switch (NinjaStepGo(self)) {
        case 1:
            NEXT_STEP(0x1B);
            break;
        case 2:
            NinjaGoalNextZone(self);
            NEXT_STEP(3);
            break;
        }
        break;
    case 0x1B:
        if (NinjaStepGoStraight(self)) {
            NEXT_STEP(0x18);
        }
        break;
    case 0x18:
        if (NinjaStepAwaitSnake(self)) {
            if (NinjaGoalToward(self, lbl_80580B20) < 0) {
                NinjaGoalFar(self);
                self->mStep = 5;
            } else {
                self->mStep = 0x19;
            }
            self->mAction = -1;
            self->mStepTime = 0;
        }
        break;
    case 0x19:
        switch (NinjaStepGoToward(self)) {
        case 1:
            NEXT_STEP(0x18);
            break;
        case 2:
            NinjaGoalNextZone(self);
            NEXT_STEP(4);
            break;
        }
        break;
    case 3:
        if (NinjaStepJump(self)) {
            NinjaGoalKept(self);
            NEXT_STEP(0x1A);
        }
        break;
    case 4:
        if (NinjaStepJump(self)) {
            NEXT_STEP(0x18);
        }
        break;
    case 5:
        if (NinjaStepVanish(self)) {
            NEXT_STEP(0x18);
        }
        break;
    }
    if (self->mHit & HIT_OTHERS) {
        NinjaGoalFar(self);
        self->mStep = 5;
        self->mAction = -1;
        self->mStepTime = 0;
    } else if (self->mHit == HIT_BLOWS || self->mHit == HIT_KNOCK) {
        NEXT_STATE(7, 0x17);
        self->mStepTime = 0;
    }
}

static void NinjaNextPoint(Ninja* self) {
    if (self->mStateTime > 300 && gState->mWeapon == 0) {
        NEXT_STATE(2, 8);
        self->mAction = -1;
        self->mStateTime = 0;
        self->mStepTime = 0;
    } else {
        NinjaChangeRoute(self);
        switch (NinjaPointCommand(self)) {
        case 0:
            self->mStep = 2;
            break;
        case 1:
            self->mStep = 3;
            break;
        case 5:
            self->mStep = 5;
            break;
        }
        NinjaGoalNextPoint(self);
        NinjaTurnToGoal(self, 500);
        self->mStepTime = 0;
    }
}

static void NinjaWay1(Ninja* self) {
    switch (self->mStep) {
    case 0x1A:
        switch (NinjaStepGo(self)) {
        case 1:
            NEXT_STEP(2);
            break;
        case 2:
            NinjaGoalNextZone(self);
            NEXT_STEP(4);
            break;
        }
        break;
    case 4:
        if (NinjaStepJump(self)) {
            NinjaGoalKept(self);
            NEXT_STEP(0x1A);
        }
        break;
    case 2:
        if (NinjaStepWalk(self)) {
            NinjaNextPoint(self);
            self->mTaunts++;
            if (self->mTaunts == 20) {
                NinjaSay(self, self->mTexts[2]);
                self->mVoice = fn_800501FC(0x1547, 100, &self->mControl.mPosition, 0, 0, 0, 11, 0, 0, 0x20);
            } else if (self->mTaunts == 40) {
                NinjaSay(self, self->mTexts[1]);
                self->mVoice = fn_800501FC(0x1546, 100, &self->mControl.mPosition, 0, 0, 0, 11, 0, 0, 0x20);
                self->mTaunts = 0;
            }
        }
        if (self->mStateTime > 900) {
            NEXT_STATE(5, 8);
            self->mStepTime = 0;
        } else if (self->mStateTime > 300 && self->mSnakeDistance < 3000 && self->x27c8_ == 1 && gState->mWeapon != 0) {
            self->mState = 6;
            if (self->mSnakeDistance < 1500) {
                self->mStep = 0xE;
            } else {
                self->mStep = 0xD;
            }
            self->mStepTime = 0;
        }
        break;
    case 3:
        if (NinjaStepJump(self)) {
            NinjaNextPoint(self);
        }
        break;
    }
    if (NinjaIsHit2(self)) {
        if (self->mLastHit == HIT_BLOWS) {
            self->x2828_ = 0;
            self->mStepTime = 0;
        } else if (self->mLastHit == HIT_BULLETS) {
            self->mStepTime = 1;
        } else {
            self->mStepTime = 0;
        }
        self->mAction = -1;
    }
}

static void NinjaWay2(Ninja* self) {
    switch (self->mStep) {
    case 2:
        if (NinjaStepWalk(self)) {
            NEXT_STEP(6);
        }
        break;
    case 3:
        if (NinjaStepJump(self)) {
            NEXT_STEP(6);
        }
        break;
    case 5:
        if (NinjaStepVanish2(self)) {
            NEXT_STEP(6);
        }
        break;
    case 6:
        if (self->mStateTime > 600) {
            NEXT_STATE(4, 10);
            self->mStateTime = 0;
            return;
        }
        switch (NinjaPointCommand(self)) {
        case 0:
            self->mStep = 2;
            break;
        case 1:
            self->mStep = 3;
            break;
        case 5:
            self->mStep = 5;
            break;
        }
        NinjaChangeRoute(self);
        NinjaGoalNextPoint(self);
        self->mStepTime = 0;
        break;
    case 4:
        break;
    }
    if (self->mHit == HIT_BLOWS || self->mHit == HIT_KNOCK) {
        NEXT_STATE(7, 0x19);
        self->mStepTime = 0;
        self->mStateTime = 0;
    }
}

static Vec4 sCorners[4] = {
    {4000.0f, 1000.0f, 6000.0f, 0.0f},
    {3000.0f, 1000.0f, -1000.0f, 0.0f},
    {-7500.0f, 1000.0f, 6500.0f, 0.0f},
    {-7500.0f, 1000.0f, -1500.0f, 0.0f}
};

/* mGoal: the corner of the room that Snake is in. */
static void NinjaGoalNearSnake(Ninja* self) {
    if (gSnakePosition.x > -2000.0f) {
        if (gSnakePosition.z > 2500.0f) {
            self->mGoal = sCorners[0];
            self->mGoalZone = 0x2828;
        } else {
            self->mGoal = sCorners[1];
            self->mGoalZone = 0x1F1F;
        }
    } else {
        if (gSnakePosition.z > 2500.0f) {
            self->mGoal = sCorners[2];
            self->mGoalZone = 0x202;
        } else {
            self->mGoal = sCorners[3];
            self->mGoalZone = 0x4040;
        }
    }
}

static void NinjaWay3(Ninja* self) {
    NinjaGoalNearSnake(self);
    switch (self->mStep) {
    case 0x1A:
        switch (NinjaStepGo(self)) {
        case 1:
            NEXT_STEP(0x1B);
            break;
        case 2:
            NinjaGoalNextZone(self);
            NEXT_STEP(3);
            break;
        }
        break;
    case 0x1B:
        if (NinjaStepGoStraight(self)) {
            NEXT_STEP(0x18);
        }
        break;
    case 0x18:
        if (self->mSnakeDistance < 3000) {
            NEXT_STEP(0x1A);
        }
        break;
    case 3:
        if (NinjaStepJump(self)) {
            NinjaGoalKept(self);
            NEXT_STEP(0x1A);
        }
        break;
    case 0x19:
        break;
    }
}

static void NinjaWay6(Ninja* self) {
    switch (self->mStep) {
    case 5:
        if (NinjaStepVanish2(self)) {
            NEXT_STEP(6);
        }
        break;
    case 6:
        if (NinjaGoalPlace(self)) {
            NEXT_STATE(6, 0x15);
        } else {
            self->mStep = 5;
        }
        self->mStepTime = 0;
        break;
    }
}

/* States 2, 3 and 5: he comes after Snake */

static void NinjaChase(Ninja* self) {
    switch (self->mStep) {
    case 8:
        switch (NinjaStepChase(self)) {
        case 1:
            NEXT_STEP(9);
            break;
        case 2:
            NinjaGoalNextZone(self);
            NEXT_STEP(3);
            break;
        }
        break;
    case 9:
        if (NinjaStepRunAtSnake(self)) {
            NEXT_STEP(8);
        }
        break;
    case 3:
        if (NinjaStepJump(self)) {
            NEXT_STEP(8);
        }
        break;
    }
}

static void NinjaChase0(Ninja* self) {
    if (NinjaIsHit(self)) {
        self->mStepTime = 0;
        self->mStateTime = 0;
        self->x27d4_ = 1;
    } else {
        NinjaChase(self);
        self->x27d4_ = 0;
        if (self->mSnakeDistance < 1400) {
            NEXT_STATE(5, 5);
            self->x27d4_ = 1;
            self->mStepTime = 0;
        }
    }
}

static void NinjaChase1(Ninja* self) {
    if (NinjaIsHit2(self)) {
        self->mStepTime = 0;
        self->mStateTime = 0;
        self->x27d4_ = 1;
    } else {
        NinjaChase(self);
        if (self->mSnakeDistance < 3000 && self->mStep != 3 && self->x27c8_ == 1) {
            NEXT_STATE(0, 0x18);
            self->mStepTime = 0;
            self->mStateTime = 0;
        }
    }
}

static void NinjaLongChase1(Ninja* self) {
    if (NinjaIsHit2(self)) {
        self->mStepTime = 0;
        self->mStateTime = 0;
        self->x27d4_ = 1;
    } else {
        NinjaChase(self);
        if (self->mSnakeDistance < 3000 && self->mStep != 3 && self->x27c8_ == 1) {
            if (gState->mWeapon != 0) {
                if ((self->mTaunts > 5 && self->mTaunts < 15) || (self->mTaunts > 25 && self->mTaunts < 35)) {
                    NinjaSay(self, self->mTexts[11]);
                    self->mVoice = fn_800501FC(0x155B, 100, &self->mControl.mPosition, 0, 0, 0, 11, 0, 0, 0x20);
                }
                self->mState = 6;
                if (self->mSnakeDistance < 1500) {
                    self->mStep = 0xE;
                } else {
                    self->mStep = 0xD;
                }
            } else {
                NEXT_STATE(0, 0x18);
            }
            self->mStepTime = 0;
            self->mStateTime = 0;
        }
    }
}

static void NinjaChase2(Ninja* self) {
    s32 near;

    if (NinjaIsHit3(self)) {
        self->mFlags &= ~2;
        self->mStepTime = 0;
        self->mStateTime = 0;
        self->x27d4_ = 1;
    } else {
        NinjaChase(self);
        self->mFlags |= 2;
        switch (gState->mDifficulty) {
        case 30:
        case 40:
        case 50:
            near = 2000;
            break;
        default:
            near = 3000;
            break;
        }
        if (self->mSnakeDistance < near && self->mStep != 3 && self->x27c8_ == 1) {
            self->mState = 6;
            if (self->mSnakeDistance < 1500) {
                self->mStep = 0xE;
            } else {
                self->mStep = 0xD;
            }
            self->mStepTime = 0;
            self->mStateTime = 0;
        }
    }
}

static void NinjaChaseBack2(Ninja* self) {
    NinjaChase(self);
    if (self->mSnakeDistance < 2000 && self->mStep != 3) {
        NEXT_STATE(4, 10);
        self->mStepTime = 0;
        self->mStateTime = 0;
        self->x27d4_ = 1;
    } else if (self->mHit & HIT_OTHERS) {
        NEXT_STATE(4, 10);
        self->mStepTime = 0;
        self->mStateTime = 0;
        self->x27d4_ = 1;
    } else if (self->mHit == HIT_BLOWS || self->mHit == HIT_KNOCK) {
        NEXT_STATE(7, 0x17);
        self->mStepTime = 0;
        self->x27d4_ = 1;
    }
}

static void NinjaChase3(Ninja* self) {
    if (NinjaIsHit4(self)) {
        self->mStepTime = 0;
        self->mStateTime = 0;
        self->x27d4_ = 1;
    } else {
        NinjaChase(self);
        self->x27d4_ = 0;
        if (self->mSnakeDistance < 2000 && self->x27c8_ == 1 && self->mStep != 3) {
            NEXT_STATE(0, 0x18);
            self->mStepTime = 0;
            self->x27d4_ = 1;
        } else if (self->mSnakeDistance > 6000 && self->mStep != 3) {
            NEXT_STATE(0, 5);
            self->mStepTime = 0;
            self->x27d4_ = 1;
        }
    }
}

static void NinjaChase4(Ninja* self) {
    s32 attack;

    NinjaChase(self);
    if (self->mStep != 3 && (attack = NinjaPickAttack(self)) != 0) {
        self->mState = 6;
        switch (attack) {
        case 0xC:
            self->mStep = 0xD;
            break;
        case 0xD:
            self->mStep = 0xE;
            break;
        case 0x10:
            self->mStep = 0x11;
            break;
        case 0x11:
            self->mStep = 0x12;
            break;
        default:
            self->mStep = 0x13;
            break;
        }
        self->mStepTime = 0;
        self->mStateTime = 0;
        return;
    }
    self->mFlags |= 4;
    if (self->mHit != 0) {
        NEXT_STATE(7, 0x19);
        if (self->mActors[0] != NULL) {
            ActorEnd(self->mActors[0]);
            self->mActors[0] = NULL;
        }
        if (self->mActors[1] != NULL) {
            ActorEnd(self->mActors[1]);
            self->mActors[1] = NULL;
        }
        self->mStepTime = 0;
        self->mStateTime = 0;
    }
}

static void NinjaChase5(Ninja* self) {
    s32 attack;

    NinjaChase(self);
    if (self->mStep != 3 && (attack = NinjaPickAttack(self)) != 0) {
        self->mState = 6;
        switch (attack) {
        case 0xC:
            self->mStep = 0xD;
            break;
        case 0xD:
            self->mStep = 0xE;
            break;
        case 0x10:
            self->mStep = 0x11;
            break;
        case 0x11:
            self->mStep = 0x12;
            break;
        default:
            self->mStep = 0x13;
            break;
        }
        self->mStepTime = 0;
        self->mStateTime = 0;
    }
}

static void NinjaWait2(Ninja* self) {
    switch (self->mStep) {
    case 10:
        if (NinjaStepHide(self)) {
            NEXT_STEP(11);
        }
        break;
    case 11:
        if (NinjaStepHidden(self)) {
            NEXT_STATE(2, 8);
            self->mStepTime = 0;
            self->mStateTime = 0;
        }
        if (self->mSnakeDistance < 1000) {
            NEXT_STEP(12);
            self->mStateTime = 0;
        }
        break;
    case 12:
        if (NinjaStepFace(self)) {
            NEXT_STATE(6, 0xE);
            self->mStepTime = 0;
            self->mStateTime = 0;
        }
        break;
    }
    if (NinjaIsHit3(self)) {
        self->mFlags &= ~2;
        self->mStepTime = 0;
        self->mStateTime = 0;
        self->x27d4_ = 1;
    }
}

/* State 6, an attack, then a short wait. 1: over */

#define THEN_WAIT()      \
    self->mAction = -1;  \
    NEXT_STEP(0x17)

static s32 NinjaAttack(Ninja* self) {
    switch (self->mStep) {
    case 0xD:
        if (NinjaStepStrike(self)) {
            THEN_WAIT();
        }
        break;
    case 0xE:
        if (NinjaStepStrike2(self)) {
            THEN_WAIT();
        }
        break;
    case 0xF:
        if (NinjaStepStrike3(self)) {
            THEN_WAIT();
        }
        break;
    case 0x10:
        if (NinjaStepStrike4(self)) {
            THEN_WAIT();
        }
        break;
    case 0x11:
        if (NinjaStepStrike5(self)) {
            THEN_WAIT();
        }
        break;
    case 0x12:
        if (NinjaStepStrike6(self)) {
            THEN_WAIT();
        }
        break;
    case 0x13:
        if (NinjaStepStrikeJump(self)) {
            THEN_WAIT();
        }
        break;
    case 0x17:
        if (NinjaStepWait(self) > 10) {
            self->mStepTime = 0;
            return 1;
        }
        self->mAction = 8;
        break;
    }
    return 0;
}

static void NinjaAttack1(Ninja* self) {
    if (NinjaIsHit2(self)) {
        self->mStepTime = 0;
        self->mStateTime = 0;
        self->x27d4_ = 1;
    } else if (NinjaAttack(self)) {
        if (self->x2828_) {
            NinjaGoalAnyPoint(self);
            NEXT_STATE(1, 0x1A);
        } else {
            NEXT_STATE(0, 7);
        }
        self->mStepTime = 0;
        self->mStateTime = 0;
    }
}

static void NinjaAttack2(Ninja* self) {
    if (NinjaIsHit3(self)) {
        self->mFlags &= ~2;
        self->mStepTime = 0;
        self->mStateTime = 0;
        self->x27d4_ = 1;
    } else if (NinjaAttack(self)) {
        NEXT_STATE(4, 10);
        self->mStepTime = 0;
        self->mStateTime = 0;
    }
}

static void NinjaAttack3(Ninja* self) {
    if (NinjaIsHit4(self)) {
        self->mStepTime = 0;
        self->mStateTime = 0;
        self->x27d4_ = 1;
    } else if (NinjaAttack(self)) {
        NEXT_STATE(0, 7);
        self->mStepTime = 0;
        self->mStateTime = 0;
    }
}

static void NinjaAttack4(Ninja* self) {
    if (NinjaAttack(self)) {
        lbl_805618CC = 0;
        NEXT_STATE(7, 0x17);
        if (self->mActors[0] != NULL) {
            ActorEnd(self->mActors[0]);
            self->mActors[0] = NULL;
        }
        if (self->mActors[1] != NULL) {
            ActorEnd(self->mActors[1]);
            self->mActors[1] = NULL;
        }
        self->mBody.mObject->mFlags &= ~0x3000;
        self->mStepTime = 0;
    } else if (self->mHit != 0) {
        NEXT_STATE(7, 0x19);
        if (self->mActors[0] != NULL) {
            ActorEnd(self->mActors[0]);
            self->mActors[0] = NULL;
        }
        if (self->mActors[1] != NULL) {
            ActorEnd(self->mActors[1]);
            self->mActors[1] = NULL;
        }
        self->mStepTime = 0;
        self->mStateTime = 0;
        self->mBody.mObject->mFlags &= ~0x3000;
    } else {
        self->mFlags |= 4;
    }
}

static void NinjaAttack5(Ninja* self) {
    if (NinjaAttack(self)) {
        ActorEnd(self);
        self->mStepTime = 0;
    }
    if (self->mStepTime > 60) {
        ActorEnd(self);
    }
}

static void NinjaClose0(Ninja* self) {
    switch (self->mStep) {
    case 0x18:
        NinjaStepPause(self);
        break;
    case 5:
        NinjaStepAppear(self);
        break;
    case 0x20:
        NinjaStepStand(self);
        break;
    case 0x14:
        if (NinjaStepStrike7(self)) {
            THEN_WAIT();
        }
        break;
    case 0xD:
        if (NinjaStepStrike(self)) {
            THEN_WAIT();
        }
        break;
    case 0x11:
        if (NinjaStepStrike5(self)) {
            THEN_WAIT();
        }
        break;
    case 0x10:
        if (NinjaStepStrike4(self)) {
            THEN_WAIT();
        }
        break;
    case 0x13:
        if (NinjaStepStrikeJump(self)) {
            THEN_WAIT();
        }
        break;
    case 0x17:
        NinjaStepReady(self);
        break;
    }
    if (NinjaIsHit(self)) {
        self->mStepTime = 0;
        self->mStateTime = 0;
        self->x27d4_ = 1;
    } else if (gState->mDifficulty == 50) {
        self->mFlags |= 2;
    }
}

static void NinjaAttack6(Ninja* self) {
    switch (self->mStep) {
    case 0x15:
        if (NinjaStepSpin(self)) {
            if (self->mPlaces < 15) {
                NEXT_STATE(1, 6);
            } else {
                NEXT_STATE(7, 0x1D);
            }
            self->mAction = -1;
            self->mStepTime = 0;
        }
        break;
    }
    if (self->mHit == HIT_BLOWS || self->mHit == HIT_KNOCK) {
        NEXT_STATE(7, 0x17);
        self->mStepTime = 0;
    }
}

/* The phases */

static void NinjaPhase0(Ninja* self) {
    switch (self->mState) {
    case 0:
        NinjaBegin0(self);
        break;
    case 1:
        NinjaWay0(self);
        break;
    case 5:
        NinjaClose0(self);
        break;
    case 3:
        NinjaChase0(self);
        break;
    case 7:
        NinjaHurt0(self);
        break;
    case 9:
        NinjaStunned0(self);
        break;
    case 8:
        NinjaScene0(self);
        break;
    }
}

static void NinjaPhase1(Ninja* self) {
    switch (self->mState) {
    case 0:
        NinjaBegin1(self);
        break;
    case 1:
        NinjaWay1(self);
        break;
    case 2:
        NinjaChase1(self);
        break;
    case 5:
        NinjaLongChase1(self);
        break;
    case 6:
        NinjaAttack1(self);
        break;
    case 7:
        NinjaHurt1(self);
        break;
    case 9:
        NinjaStunned1(self);
        break;
    case 8:
        NinjaScene1(self);
        break;
    }
}

static void NinjaPhase2(Ninja* self) {
    switch (self->mState) {
    case 0:
        NinjaBegin2(self);
        break;
    case 1:
        NinjaWay2(self);
        break;
    case 2:
        NinjaChase2(self);
        break;
    case 3:
        NinjaChaseBack2(self);
        break;
    case 4:
        NinjaWait2(self);
        break;
    case 6:
        NinjaAttack2(self);
        break;
    case 7:
        NinjaHurt2(self);
        break;
    case 9:
        NinjaStunned2(self);
        break;
    case 8:
        NinjaScene2(self);
        break;
    }
    NinjaTalk(self);
}

static void NinjaPhase3(Ninja* self) {
    switch (self->mState) {
    case 0:
        NinjaBegin3(self);
        break;
    case 1:
        NinjaWay3(self);
        break;
    case 3:
        NinjaChase3(self);
        break;
    case 6:
        NinjaAttack3(self);
        break;
    case 7:
        NinjaHurt3(self);
        break;
    case 9:
        NinjaStunned3(self);
        break;
    case 8:
        NinjaScene3(self);
        break;
    }
}

static void NinjaPhase4(Ninja* self) {
    switch (self->mState) {
    case 0:
        NinjaBegin4(self);
        break;
    case 2:
        NinjaChase4(self);
        break;
    case 6:
        NinjaAttack4(self);
        break;
    case 7:
        NinjaHurt4(self);
        break;
    }
}

static void NinjaPhase5(Ninja* self) {
    switch (self->mState) {
    case 0:
        NinjaBegin5(self);
        break;
    case 2:
        NinjaChase5(self);
        break;
    case 6:
        NinjaAttack5(self);
        break;
    }
    self->mFlags |= 4;
}

static void NinjaPhase6(Ninja* self) {
    switch (self->mState) {
    case 0:
        NinjaBegin6(self);
        break;
    case 1:
        NinjaWay6(self);
        break;
    case 6:
        NinjaAttack6(self);
        break;
    case 7:
        NinjaHurt6(self);
        break;
    }
}

/* He is beaten: the script goes on. */
static void NinjaPhase7(Ninja* self) {
    if (self->mEndScript != 0 && PLAY_GOES_ON()) {
        ScriptCall(self->mEndScript, NULL);
        self->mEndScript = 0;
    }
}

void NinjaThink(Ninja* self) {
    if (gGameStatus & 0x10) {
        if (lbl_8057EFF0 > self->mAlarm) {
            self->mAlarm = lbl_8057EFF0;
            lbl_805618F8 = 600;
        } else if (lbl_8057EFF0 < self->mAlarm) {
            self->mAlarm = lbl_8057EFF0;
        }
    } else {
        self->mAlarm = 0;
    }
    self->mTurnTo = -1;
    self->mAction = -1;
    self->mFlags = 0;
    self->x2824_ = 0;
    self->x2954_ = -1;
    switch (self->mPhase) {
    case 0:
        NinjaPhase0(self);
        break;
    case 1:
        NinjaPhase1(self);
        break;
    case 2:
        NinjaPhase2(self);
        break;
    case 3:
        NinjaPhase3(self);
        break;
    case 4:
        NinjaPhase4(self);
        break;
    case 5:
        NinjaPhase5(self);
        break;
    case 6:
        NinjaPhase6(self);
        break;
    case 7:
        NinjaPhase7(self);
        break;
    }
    self->mStateTime++;
    if (lbl_805618F8 != 0) {
        lbl_805618F8--;
    }
}
