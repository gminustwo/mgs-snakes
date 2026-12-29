#include "Engine/GameState.h"
#include "Engine/Pad.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Game/Camera.h"
#include "Game/CameraWork.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/HindBoss.h"
#include "Game/HudFlags.h"
#include "Game/Map.h"
#include "Game/Meryl.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/StatusSet.h"
#include "Game/TankCamera.h"
#include "Game/Walls.h"
#include "Game/WolfDogs.h"

/* The end of the wolf dogs' file: some of what they do, the frame of all three, and how they are made. */

enum { kPadsHeld = 0x103 };         /* Pad.mFlags: Snake stands still meanwhile */

#define TO_ANGLES(to, from) \
    (to).x = (from).x; \
    (to).y = (from).y; \
    (to).z = (from).z

static void fn_7F448018(WolfDogs* self, s32 i) {
    Control* control = &self->mControls[i].mControl;
    s32 k;

    switch (self->mSteps[i]) {
        case 0:
            self->x31bc_ = 7;
            self->x31c4_ = 100;
            self->mSteps[i] = 2;
        case 2:
            if (i != 2) {
                self->mBodies[i].mMotion = self->mMotions[i];
                self->mIsGone[i] = 0;
                fn_7F43F0A8(self, i);
                self->mAimTargets[i].mFlags = 2;
                TargetAddFlags(&self->mTargets[i], 0x2004001);
                TargetAddFlags(&self->mHeadTargets[i], 0x2004001);
                self->mTargets[i].mFlags &= ~0x100;
                self->mHeadTargets[i].mFlags &= ~0x100;
            }
            self->mSteps[i] = 1;
            self->mFrames[i] = 1;
            fn_7F43F738(self, 0x1C, i);
        case 1:
            if (self->mFrames[i] == 1) {
                fn_7F22DA88(self->mSigns[i], -1);
                control->mPosition.x = i * 1000 + 250;
                control->mPosition.z = 0.0f;
            }
            control->mTurn.y = 0;
            self->mSteps[i] = 5;
            self->mFrames[i] = 1;
            break;
        case 5:
            fn_7F44112C(self, 2, 5, i);
            if (self->mFrames[i]++ > RandomUnsigned(i * 8) + 0x40) {
                fn_7F43D6D0(self, i, &control->mPosition, 0x7C9, 0);
                self->mFrames[i] = 1;
            }
            if (gState->mPlace[2] < 1650) {
                self->mSteps[2] = 14;
                SituationFlagsSet(0x8000);
                fn_7F02D178(0);
                for (k = 0; k < kPads; k++) {
                    gPads[k].mFlags |= kPadsHeld;
                }
                HudFlagsSet(0xF);
                GameStatusSet(0x22000000);
            }
            break;
        case 14:
            if (self->mDistances[i] < 300) {
                fn_7F441708(self, 0x12, 0x11);
                fn_7F44112C(self, 6, 1, i);
                control->mTurn.y = self->mToSnake[i].y;
                fn_7F441874(self, i);
                if (gState->mDifficulty < 40) {
                    fn_7F4401C4(self, i, 3);
                } else {
                    fn_7F4401C4(self, i, 5);
                }
            } else {
                control->mTurn.y = self->mToSnake[i].y;
                if (gFrames % 16U == 0 && RandomUnsigned(2) == 0) {
                    SoundPlay(0, 0x3F, 0x7BF);
                }
                fn_7F44112C(self, 12, 14, i);
            }
            break;
        case 17:
            gMerylHold &= ~1;
            SituationFlagsClear(0x8000);
            fn_7F02D178(1);
            for (k = 0; k < kPads; k++) {
                gPads[k].mFlags &= ~kPadsHeld;
            }
            HudFlagsClear(0xF);
            GameStatusClear(0x22000000);
            self->x31d4_ = 0;
            self->mActs[i] = 0x16;
            self->mSteps[i] = 1;
            break;
    }
}

static void fn_7F4483CC(WolfDogs* self, s32 i) {
    Control* control = &self->mControls[i].mControl;
    Angles snake, from;

    switch (self->mSteps[i]) {
        case 0:
            snake.x = gState->mPlace[0];
            snake.y = gState->mPlace[1];
            snake.z = gState->mPlace[2];
            TO_ANGLES(from, control->mPosition);
            fn_7F440300(&from, &snake, &control->mTurn);
            fn_7F44112C(self, 2, 1, i);
            self->mFrames[i] = (self->mFrames[i] + 1) % 64;
            if (self->mFrames[i] == 0) {
                fn_7F43D6D0(self, i, &control->mPosition, 0x7C9, 0);
            }
            break;
        case 1:
            if (!(gSnakeStatus & 2)) {
                self->mSteps[i] = 5;
            } else {
                self->mSteps[i] = 0;
            }
            break;
        case 5:
            self->mIsAngry = 1;
            self->mActs[self->x31cc_] = 6;
            self->mSteps[self->x31cc_] = 0;
            SituationFlagsSet(0x8000);
            HudFlagsSet(0xF);
            GameStatusSet(0x22000000);
            fn_7F02D178(0);
            self->x31bc_ = 8;
            break;
    }
}

/* Goes to Snake's place. */
static void fn_7F4485A4(WolfDogs* self, s32 i) {
    Control* control = &self->mControls[i].mControl;
    MapZone* zone;
    s32 next;
    Angles turn, from, goal, noise, target;

    self->mPlaces[i] = fn_7F1025F8(control->mMap, &control->mPosition, self->mPlaces[i]);
    next = fn_7F1029CC(self->mPlaces[i], self->mSnakePlace, &control->mPosition);
        zone = ZoneAt(PlaceMap(next), PlaceZone(next));
    TO_ANGLES(goal, *zone);
    self->mTurns[i][16].y = self->mTurns[i][16].y * 7 / 8;
    self->x30ec_[i] = 0;
    switch (self->mSteps[i]) {
        case 0:
            self->mSteps[i] = 1;
        case 1:
            TO_ANGLES(from, control->mPosition);
            fn_7F440300(&from, &goal, &turn);
            turn.x = 0;
            fn_7F43D888(&control->mTurn, &turn, 16);
            if (self->mScene == 0) {
                if (self->mFrames[i] % 64 == 0) {
                    fn_7F43D6D0(self, i, &control->mPosition, 0x7CE, 0);
                }
            } else {
                if (self->mFrames[i] % 64 == 0) {
                    fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7BE, 0);
                }
            }
            fn_7F44112C(self, 0, 1, i);
            if (fn_7F1027E8(self->mPlaces[i], self->mSnakePlace) <= 0) {
                self->mSteps[i] = 5;
                self->mTimes[i] = 300;
            }
            break;
        case 5:
            fn_7F44112C(self, 0, 1, i);
            TO_ANGLES(from, control->mPosition);
            TO_ANGLES(noise, gNoisePlace);
            if (fn_7F440300(&from, &noise, &self->mControls[i].mControl.mTurn) < 500 || self->mTimes[i] < 0) {
                self->mSteps[i] = 14;
            } else {
                self->mTimes[i]--;
            }
            break;
        case 14:
            if (self->mTimes[i] > 0) {
                self->mTimes[i]--;
                TO_ANGLES(from, control->mPosition);
                FloatsToShorts(&self->mTarget.x, &target.x);
                fn_7F440300(&from, &target, &control->mTurn);
                control->mTurn.x = 0;
                fn_7F441060(&self->mGlows[i], 0x80, 0x10);
                fn_7F44112C(self, 9, 5, i);
            } else {
                self->x31a4_ = 0;
                if (self->mIsAngry != 1) {
                    self->mActs[i] = 3;
                } else {
                    self->mActs[i] = 6;
                }
                self->mSteps[i] = 0;
            }
            break;
    }
}

/* Walks its way. */
static void fn_7F448988(WolfDogs* self, s32 i) {
    Control* control = &self->mControls[i].mControl;
    s32 map = control->mMap;
    MapZone* zone;
    s32 next;
    Angles turn, from, goal;

    self->mTurns[i][16].y = self->mTurns[i][16].y * 7 / 8;
    self->x30ec_[i] = 0;
    switch (self->mSteps[i]) {
        case 0:
            if (i != 2) {
                self->mWayBefores[i] = RandomUnsigned(0x1000) % self->mWayCounts[i];
                self->mWayNexts[i] = self->mWayBefores[i] + 1;
                if (self->mWayNexts[i] >= self->mWayCounts[i]) {
                    self->mWayNexts[i] = 0;
                }
                ShortsToFloats(&self->mWays[i][self->mWayNexts[i]].x, &self->mTarget.x);
                self->x314c_[i] = fn_7F1025F8(map, &self->mTarget, -1);
                self->mSteps[i] = 1;
            } else {
                self->mActs[i] = 0;
                self->mSteps[i] = 0;
                break;
            }
        case 1:
            if (gFrames % 32U == 0 && self->mScene == 0 && i != 2) {
                if (fn_7F43F774(self, 1, i) == 1) {
                    break;
                }
                self->mSteps[i] = 1;
            }
            self->mPlaces[i] = fn_7F1025F8(map, &control->mPosition, self->mPlaces[i]);
            next = fn_7F1029CC(self->mPlaces[i], self->x314c_[i], &control->mPosition);
                        zone = ZoneAt(PlaceMap(next), PlaceZone(next));
            if (i == 0 && self->mApart[0] < 1000) {
                self->mSteps[i] = 5;
                break;
            }
            TO_ANGLES(goal, *zone);
            TO_ANGLES(from, control->mPosition);
            fn_7F440300(&from, &goal, &turn);
            turn.x = 0;
            if (self->mScene == 0 && i != 2) {
                if (control->mPosition.x > -14000.0f && control->mPosition.x < -4000.0f && control->mPosition.z > -2000.0f
                    && control->mPosition.z < 8000.0f) {
                    if (control->mPosition.z < 3000.0f && goal.z > 1500 && (self->x31cc_ == i || self->x31cc_ < 0)) {
                        self->mActs[i] = 10;
                        self->mSteps[i] = 0;
                        break;
                    }
                    if (control->mPosition.z > 2000.0f && goal.z < 3500) {
                        self->mActs[i] = 11;
                        self->mSteps[i] = 0;
                        break;
                    }
                }
                if (control->mPosition.x > 2000.0f && control->mPosition.x < 10000.0f && control->mPosition.z > -2000.0f
                    && control->mPosition.z < 1500.0f) {
                    if (control->mPosition.x < 6500.0f && goal.x > 5000) {
                        self->mActs[i] = 12;
                        self->mSteps[i] = 0;
                        break;
                    }
                    if (control->mPosition.x > 5500.0f && goal.x < 7000) {
                        self->mActs[i] = 13;
                        self->mSteps[i] = 0;
                        break;
                    }
                }
            }
            fn_7F43D888(&control->mTurn, &turn, RandomUnsigned(2) + 1);
            fn_7F44112C(self, 1, 1, i);
            if (fn_7F1027E8(self->mPlaces[i], self->x314c_[i]) <= 0) {
                self->mActs[i] = 0;
                self->mSteps[i] = 0;
            }
            if (self->x3074_[i] > 90) {
                self->mSteps[i] = 5;
            }
            break;
        case 5:
            self->xd74_[i].x = control->mPosition.x;
            self->xd74_[i].z = control->mPosition.z;
            self->mSteps[i] = 6;
            self->x3110_[i] = RandomUnsigned(6) + 40;
        case 6:
            self->mTurns[i][16].y = self->mTurns[i][16].y * 7 / 8;
            fn_7F44112C(self, 9, 6, i);
            if (self->mScene == 0 && i != 2) {
                self->x3110_[i]--;
                if (self->x3110_[i] < 0) {
                    self->mSteps[i] = 1;
                    self->x3110_[i] = RandomUnsigned(6) + 40;
                } else {
                    fn_7F43F774(self, 6, i);
                }
            }
            break;
    }
}

static s32 fn_7F448EA8(WolfDogs* self, s32 i) {
    if (self->mSteps[i] == 0x2C || self->mSteps[i] == 0x2D) {
        return 1;
    }
    return self->mActs[i] == 4;
}

/* Sleeps, and wakes up. */
static void fn_7F448EE0(WolfDogs* self, s32 i) {
    if (self->mSteps[i] != 5 && self->mSteps[i] != 14 && self->x3134_[i] <= i * 8) {
        self->mSteps[i] = 5;
        fn_7F43F738(self, 0x1C, i);
        if (self->mScene == 0) {
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B0, 0);
        } else {
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B0, 0);
        }
    }
    switch (self->mSteps[i]) {
        case 0:
            self->mBreaths[i] = 5;
            self->x30ec_[i] = 0;
            fn_7F43F738(self, 0x1C, i);
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B2, 0);
            fn_7F22DA88(self->mSigns[i], 0xA0000001);
            self->mTargets[i].mFlags |= 0x20;
            self->mAimTargets[i].mFlags = 1;
            if (self->mMotionNumbers[i] == 0x18) {
                self->mSteps[i] = 1;
            } else {
                self->mSteps[i] = 2;
            }
            break;
        case 2:
            self->mBreaths[i] = 5;
            fn_7F4412B8(self, 14, 13, 1, i);
            break;
        case 1:
            self->mGlows[i] = 0x100;
            if (self->x30ec_[i] < 32) {
                self->x30ec_[i]++;
            }
            fn_7F43DB94(&self->mControls[i].mControl.mPosition);
            fn_7F44112C(self, 13, 1, i);
            break;
        case 5:
            self->mBreaths[i] = 1;
            if (i == 2) {
                fn_7F44112C(self, 16, 14, i);
            } else {
                fn_7F4412B8(self, 15, 16, 14, i);
            }
            fn_7F22DA88(self->mSigns[i], -1);
            self->mTargets[i].mFlags &= ~0x20;
            self->mAimTargets[i].mFlags = 2;
            break;
        case 14:
            if (i != 2 && self->mScene == 0 && self->mControls[0].mControl.mPosition.x < 8100.0f
                && self->mControls[0].mControl.mPosition.x > 4000.0f && self->mControls[0].mControl.mPosition.z < 1200.0f
                && gState->mPlace[0] > 6000 && gState->mPlace[2] < 2000) {
                self->mActs[i] = 12;
                self->mSteps[i] = 17;
                break;
            }
            if (i != 2 && self->mScene == 0 && self->mControls[0].mControl.mPosition.x < 8100.0f
                && self->mControls[0].mControl.mPosition.x > 4000.0f && self->mControls[0].mControl.mPosition.z < 1200.0f
                && gState->mPlace[0] < 6000 && gState->mPlace[2] < 2000) {
                self->mActs[i] = 13;
                self->mSteps[i] = 17;
                break;
            }
            if (self->x31b8_ != 0) {
                if (self->mIsGone[i] == 0 && self->mActs[i] != 9 && self->mActs[i] != 15) {
                    self->mActs[i] = 5;
                    self->mSteps[i] = 0;
                    if (self->mControls[i].mControl.mPosition.x < 6000.0f || self->mControls[i].mControl.mPosition.z > -1500.0f) {
                        self->mActs[i] = 0x16;
                        self->mSteps[i] = 1;
                    }
                }
            } else {
                self->x31a4_ = 0;
                self->mActs[i] = 3;
                self->mSteps[i] = 0;
            }
            break;
    }
}

static s32 sFrame = -1;             /* nobody reads it */
static Vec4 sBreathOffset = {0.0f, 10.0f, 50.0f, 0.0f};
static s32 sBreathFlags = 9;
static Vec4 sTiredBreathOffset = {0.0f, 10.0f, 50.0f, 0.0f};
static s32 sTiredBreathFlags = 9;

/* Moves 0 or 1. */
static void fn_7F4492F8(WolfDogs* self, s32 i) {
    Control* control;
    Body* body;

    if (self->mScene != 0) {
        return;
    }
    if (i == 0) {
        sFrame = gFrames;
    }
    control = &self->mControls[i].mControl;
    body = &self->mBodies[i];
    if (self->mSteps[i] == 0x25) {
        control->mHeight = 3.0f * body->mHeight / 2.0f;
        fn_7F023170(control);
        control->mPosition.y = control->mHeight;
    } else {
        fn_7F023170(control);
        control->mHeight = body->mHeight;
        control->mPosition.y = control->mHeight;
        self->x3028_[i] = 0;
        self->x3028_[i] -= 32;
        control->mStep.y = self->x3028_[i];
    }
    if (body->mMotion != NULL) {
        fn_7F0427FC(body);
    }
    LightsAt(&control->mPosition, &self->mLighting[i], NULL);
    fn_7F440F80(self, i);
    if (self->x308c_[i] == -1) {
        if (self->mFrames[i] % 128 == 0 && self->mActs[i] != 9) {
            fn_7F20C798(&body->mObject->mParts[17].mMatrix, &sBreathOffset, &sBreathFlags);
        }
    } else {
        self->x308c_[i]++;
        if (self->x308c_[i] > 60 && gFrames % 8U == 0) {
            fn_7F20C798(&body->mObject->mParts[17].mMatrix, &sTiredBreathOffset, &sTiredBreathFlags);
        }
    }
}

static Vec4 sSmallBreathOffset = {0.0f, 10.0f, 50.0f, 0.0f};
static s32 sSmallBreathFlags = 9;

/* Moves 2, at half the size. */
static void fn_7F4494D0(WolfDogs* self, s32 i) {
    Control* control = &self->mControls[i].mControl;
    Body* body = &self->mBodies[i];
    Vec4 size;

    if (self->mActs[2] != 14) {
        if (self->mScene == 0 && control->mPosition.x > 3800.0f && control->mPosition.x < 14200.0f
            && control->mPosition.z > -14200.0f && control->mPosition.z < -9800.0f) {
            control->mPosition.z = -9800.0f;
        }
        if (self->mScene == 0 && control->mPosition.x > -12200.0f && control->mPosition.x < -1800.0f
            && control->mPosition.z > 11800.0f && control->mPosition.z < 16200.0f) {
            control->mPosition.z = 11800.0f;
        }
    }
    if (self->mScene == 0
        && ((control->mPosition.x > -500.0f && control->mPosition.x < 3500.0f && control->mPosition.z > 0.0f
             && control->mPosition.z < 3500.0f)
            || (control->mPosition.x > -11000.0f && control->mPosition.x < -7000.0f && control->mPosition.z > 0.0f
                && control->mPosition.z < 5000.0f)
            || (control->mPosition.x > 3000.0f && control->mPosition.x < 10000.0f && control->mPosition.z > -2500.0f
                && control->mPosition.z < 3500.0f))
        && (self->mMotionNumbers[i] == 0x18 || self->mMotionNumbers[i] == 0x1D)) {
        if (body->mHeight > 200.0f) {
            control->mHeight = 200.0f;
        } else {
            control->mHeight = body->mHeight;
        }
    } else if (self->mMotionNumbers[i] == 5) {
        control->mHeight = body->mHeight / 3.0f;
        control->mHeight += 100.0f;
    } else if (self->mMotionNumbers[i] >= 0x1E) {
        control->mHeight = body->mHeight;
    } else {
        control->mHeight = body->mHeight / 2.0f;
        control->mHeight += 60.0f;
    }
    fn_7F023170(control);
    control->mHeight = body->mHeight;
    self->x3028_[i] = 0;
    self->x3028_[i] -= 32;
    control->mStep.y = self->x3028_[i];
    if (body->mMotion != NULL) {
        fn_7F0427FC(body);
    }
    size.z = size.y = size.x = 2048.0f;
    HindMatrixStretch(&body->mObject->mMatrix, &size);
    fn_7F440F80(self, i);
    LightsAt(&control->mPosition, &self->mLighting[i], NULL);
    if (self->x308c_[i] == -1) {
        if (RandomUnsigned(16) == 0 && self->mActs[i] != 9) {
            fn_7F20C798(&body->mObject->mParts[17].mMatrix, &sSmallBreathOffset, &sSmallBreathFlags);
        }
    } else {
        self->x308c_[i]++;
        if (self->x308c_[i] > 60 && gFrames % 8U == 0) {
            fn_7F20C798(&body->mObject->mParts[17].mMatrix, &sSmallBreathOffset, &sSmallBreathFlags);
        }
    }
}

#define FILM(self) \
    (self)->mCamera->mEye = (self)->x341c_; \
    (self)->mCamera->mTarget = (self)->x342c_; \
    (self)->mCamera->mIsOn = 1; \
    CameraSet((self)->mCamera, &(self)->mCamera->mEye, &(self)->mCamera->mTarget, (self)->mCamera->mZoom, 1, \
              (self)->mCamera->mIsOn)

#define FILM_BOX(self) \
    if (!(gSnakeStatus & 2) && (gState->mItem == 16 || gState->mItem == 22 || gState->mItem == 23)) { \
        FILM(self); \
    }

/* What the camera shows when Snake is caught or liked. */
static void fn_7F4498A0(WolfDogs* self) {
    Camera* camera;
    s32 k;

    switch (self->x31bc_) {
        case 0:
            break;
        case 1:
            fn_7F02D178(1);
            SituationFlagsClear(0x8000);
            HudFlagsClear(0xF);
            GameStatusClear(0x22000000);
            if ((gSnakeStatus & 2) || (gSnakeStatus & 1)) {
                SnakeActorPtr->mObject->mFlags |= 0x3000;
                ObjectHideInView(SnakeActorPtr->mObject, 0);
            }
            self->mCamera->mIsOn = 0;
            self->x31bc_ = 0;
            break;
        case 2:
            SituationFlagsSet(0x8000);
            HudFlagsSet(0xF);
            GameStatusSet(0x22000000);
            fn_7F02D178(0);
            self->x341c_ = self->mControls[2].mControl.mPosition;
            self->x341c_.y = 4500.0f;
            self->x342c_ = gSnakePosition;
            self->x343c_ = gState->mItem;
            self->x3440_ = gState->mWeapon;
            self->x31bc_ = 3;
            if (gState->mItem == 14 || gState->mItem == 15) {
                gState->mItem = -1;
            }
            if (gState->mWeapon == 4 || gState->mWeapon == 7) {
                gState->mWeapon = -1;
            }
            FILM_BOX(self);
        case 3:
            self->x31c0_ = 1;
            if (self->mDistances[2] < 2500) {
                self->x31bc_ = 4;
            }
            FILM_BOX(self);
            break;
        case 4:
            FILM_BOX(self);
            if (self->mDistances[2] > 2500 || self->x31c0_ != 1) {
                self->x31bc_ = 5;
                self->x31c4_ = 120;
            }
            break;
        case 5:
            self->x31bc_ = 6;
            if (self->x3440_ == 4 || self->x3440_ == 7) {
                gState->mWeapon = self->x3440_;
                self->x31c4_ = 0;
            }
            if (self->x343c_ == 14 || self->x343c_ == 15) {
                gState->mItem = self->x343c_;
                self->x31c4_ = 0;
            }
        case 6:
            self->x31c4_--;
            if (self->x31c4_ < 0) {
                self->x31bc_ = 1;
                gMerylHold &= ~1;
                self->x31cc_ = -1;
            }
            break;
        case 7:
            SituationFlagsSet(0x8000);
            HudFlagsSet(0xF);
            GameStatusSet(0x22000000);
            fn_7F02D178(0);
            for (k = 0; k < kPads; k++) {
                gPads[k].mFlags |= kPadsHeld;
            }
            self->x341c_.x = 10400.0f;
            self->x341c_.y = 1500.0f;
            self->x341c_.z = 200.0f;
            self->x342c_.x = 9250.0f;
            self->x342c_.y = 1000.0f;
            self->x342c_.z = -6500.0f;
            FILM(self);
            if (SnakeStatus(0x83, 0)) {
                SnakeActorPtr->mObject->mFlags &= ~0x3000;
                ObjectShowInView(SnakeActorPtr->mObject, 0);
            }
            if (self->x31c4_-- < 0) {
                if (self->mActs[2] == 0x12) {
                    self->x31bc_ = 1;
                    for (k = 0; k < kPads; k++) {
                        gPads[k].mFlags &= ~kPadsHeld;
                    }
                } else {
                    self->x31bc_ = 8;
                }
            }
            break;
        case 8:
            for (k = 0; k < kPads; k++) {
                gPads[k].mFlags |= kPadsHeld;
            }
            if (self->mMotionNumbers[self->x31cc_] != 22 && self->mMotionNumbers[self->x31cc_] != 21
                && self->mMotionNumbers[self->x31cc_] != 23) {
                self->x342c_ = self->mControls[self->x31cc_].mControl.mPosition;
                self->x341c_ = self->mControls[self->x31cc_].mControl.mPosition;
                self->x341c_.y = 6000.0f;
                self->x341c_.x += 500.0f;
                self->x341c_.z += 1000.0f;
            } else {
                self->x341c_.x = self->mBodies[self->x31cc_].mObject->mParts[3].mMatrix.mRow[3].x;
                self->x341c_.y = self->mBodies[self->x31cc_].mObject->mParts[3].mMatrix.mRow[3].y;
                self->x341c_.z = self->mBodies[self->x31cc_].mObject->mParts[3].mMatrix.mRow[3].z;
                self->x342c_.x = self->mBodies[self->x31cc_].mObject->mParts[15].mMatrix.mRow[3].x;
                self->x342c_.y = self->mBodies[self->x31cc_].mObject->mParts[15].mMatrix.mRow[3].y;
                self->x342c_.z = self->mBodies[self->x31cc_].mObject->mParts[15].mMatrix.mRow[3].z;
                self->x341c_.y += 300.0f;
                self->x342c_.y += 300.0f;
            }
            FILM(self);
            break;
        case 9:
            for (k = 0; k < kPads; k++) {
                gPads[k].mFlags &= ~kPadsHeld;
            }
            gMerylHold &= ~1;
            if (self->x31d0_ != 1) {
                self->mActs[self->x31cc_] = 0x11;
                self->mSteps[self->x31cc_] = 0;
            } else {
                switch (self->mActs[self->x31cc_]) {
                    case 12:
                        self->mActs[self->x31cc_] = 13;
                        break;
                    case 13:
                        self->mActs[self->x31cc_] = 12;
                        break;
                }
                self->mSteps[self->x31cc_] = 17;
                self->x31d0_ = 2;
            }
            self->x31bc_ = 1;
            break;
        case 10:
            for (k = 0; k < kPads; k++) {
                gPads[k].mFlags &= ~kPadsHeld;
            }
            fn_7F02D178(1);
            SituationFlagsClear(0x8000);
            HudFlagsClear(0xF);
            GameStatusClear(0x22000000);
            if ((gSnakeStatus & 2) || (gSnakeStatus & 1)) {
                SnakeActorPtr->mObject->mFlags |= 0x3000;
                ObjectHideInView(SnakeActorPtr->mObject, 0);
            }
            self->mCamera->mIsOn = 0;
            break;
    }
    camera = ViewCamera(self->mCamera->mView);
    if ((self->mCamera->mIsOn || camera == self->mCamera)
        && (self->mCamera->mPriority <= camera->mPriority
            || (self->mCamera->mPriority == camera->mPriority && self->mCamera->mStarted <= camera->mStarted))) {
        ViewChange(self->mCamera->mView);
    } else if (gCameraWork->mViews[self->mCamera->mView].mFlags & 0x1000) {
        ViewChange(self->mCamera->mView);
    }
}

static void fn_7F44A3CC(WolfDogs* self, s32 i) {
    switch (self->mActs[i]) {
        case 0:
            self->mIsTame[i] = 0;
            if (i == 2) {
                fn_7F446BA8(self, i);
            } else {
                fn_7F444100(self, i);
            }
            break;
        case 1:
            self->mIsTame[i] = 0;
            fn_7F4447A4(self, i);
            break;
        case 2:
            self->mIsTame[i] = 0;
            fn_7F4485A4(self, i);
            break;
        case 3:
            self->mIsTame[i] = 0;
            self->mIsAngry = 0;
            self->x31ac_ = 0;
            fn_7F448988(self, i);
            break;
        case 4:
            self->mIsTame[i] = 0;
            fn_7F448EE0(self, i);
            break;
        case 5:
            self->mIsAngry = 0;
            self->x31ac_ = 0;
            fn_7F4448A4(self, i);
            break;
        case 14:
            if (self->x31cc_ < 0) {
                self->mIsAngry = 0;
                self->x31ac_ = 0;
            }
            fn_7F445968(self, i);
            break;
        case 6:
            self->mIsTame[i] = 0;
            if (self->mIsAngry == 0 && self->x31ac_ == 0 && self->x31cc_ < 0) {
                self->mActs[i] = 3;
                self->mSteps[i] = 0;
                fn_7F448988(self, i);
            } else if (i == 2) {
                fn_7F446BA8(self, i);
            } else {
                fn_7F443118(self, i);
            }
            break;
        case 8:
            self->mIsTame[i] = 0;
            fn_7F4462B8(self, i);
            break;
        case 9:
            self->mIsTame[i] = 0;
            if (i == 2) {
                fn_7F4462B8(self, i);
            } else {
                fn_7F4467E4(self, i);
            }
            break;
        case 10:
            fn_7F442808(self, i);
            break;
        case 11:
            fn_7F442D00(self, i);
            break;
        case 12:
            fn_7F441938(self, i);
            break;
        case 13:
            fn_7F4420F8(self, i);
            break;
        case 16:
            fn_7F447788(self, i);
            break;
        case 17:
            fn_7F447888(self, i);
            break;
        case 18:
            fn_7F448018(self, i);
            break;
        case 21:
            fn_7F4483CC(self, i);
            break;
        case 22:
            fn_7F445500(self, i);
            break;
    }
}

static void WolfDogsUpdate(WolfDogs* self) {
    s32 i;
    s32 isAwake;
    s32 isAsleep;
    s32 seen;
    s32 act;
    Vec4 way;
    Angles from, snake;

    if (self->x3488_ < 200) {
        self->x3488_++;
    }
    MapSetCurrent(self->mMap);
    fn_7F4498A0(self);
    fn_7F43FE98(self);
    fn_7F43F440(self);
    if (((gMerylHold & 1) || (gMerylHold & 8)) && gState->mPlace[0] > -3500 && gState->mPlace[0] < 7000
        && gState->mPlace[2] > 2000 && gState->mPlace[2] < 7500 && self->x31d4_ != 1) {
        if (gMerylHold & 1) {
            for (i = 0; i < self->mLast + 1; i++) {
                if (self->mDeaths < self->mDeathsMost && self->mActs[i] != 15) {
                    self->mActs[i] = 18;
                    self->mSteps[i] = 0;
                    self->mIsTame[i] = 0;
                    self->x31d4_ = 1;
                }
            }
            self->mIsAngry = 1;
        }
    } else if ((gMerylHold & 8)
               && (gState->mPlace[2] > 2000 || (gState->mPlace[2] < 2000 && gState->mPlace[0] < 6000) || (gSnakeStatus & 2))) {
        s32 found, n;

        found = 0;
        for (n = 0; n < 2; n++) {
            if (fn_7F43DD48(self, n)) {
                found = 1;
                break;
            }
        }
        if (found == 0) {
            gMerylHold &= ~8;
            gMerylHold |= 4;
        } else if ((gMerylHold & 1) && self->x31bc_ != 7) {
            self->x31bc_ = 7;
            self->x31c4_ = 100;
        }
    } else if ((gMerylHold & 8) && gState->mPlace[2] < 2000 && gState->mPlace[0] > 6000) {
        if (!fn_7F43DD48(self, 2)) {
            gMerylHold &= ~8;
            gMerylHold |= 2;
        }
    } else if ((gMerylHold & 1) && !(gMerylHold & 8) && self->mIsAngry == 0 && self->x31cc_ < 0
               && (gState->mPlace[2] > 2000 || (gState->mPlace[2] < 2000 && gState->mPlace[0] < 6000) || (gSnakeStatus & 2))) {
        s32 n;

        self->x31cc_ = -1;
        for (n = 0; n < 2; n++) {
            if (fn_7F43DD48(self, n)) {
                self->x31cc_ = n;
                break;
            }
        }
        if (self->x31cc_ >= 0) {
            fn_7F22DA88(self->mSigns[self->x31cc_], -1);
            self->mIsAngry = 1;
            if (self->mControls[self->x31cc_].mControl.mPosition.z < 2000.0f
                && self->mControls[self->x31cc_].mControl.mPosition.x < 6000.0f) {
                if (gState->mPlace[2] > 2000) {
                    self->mActs[self->x31cc_] = 10;
                } else if (gState->mPlace[2] < 2000 && gState->mPlace[0] < 6000 && !(gSnakeStatus & 2)) {
                    self->mActs[self->x31cc_] = 6;
                } else if (gState->mPlace[0] < -3000 && (gSnakeStatus & 2)) {
                    self->mActs[self->x31cc_] = 6;
                } else if (gState->mPlace[0] > -3000 && (gSnakeStatus & 2)) {
                    self->mActs[self->x31cc_] = 12;
                    self->mIsTame[self->x31cc_] = 0;
                } else {
                    self->mActs[self->x31cc_] = 6;
                }
            } else if (self->mControls[self->x31cc_].mControl.mPosition.z > 2000.0f) {
                if (gState->mPlace[2] > 2000) {
                    self->mActs[self->x31cc_] = 6;
                } else if (gState->mPlace[2] < 2000 && gState->mPlace[0] < 6000 && !(gSnakeStatus & 2)) {
                    self->mActs[self->x31cc_] = 11;
                } else if (gState->mPlace[0] < -3000 && (gSnakeStatus & 2)) {
                    self->mActs[self->x31cc_] = 6;
                } else if (gState->mPlace[0] > -3000 && (gSnakeStatus & 2)) {
                    self->mActs[self->x31cc_] = 11;
                } else {
                    self->mActs[self->x31cc_] = 6;
                }
            } else if (self->mControls[self->x31cc_].mControl.mPosition.z < 2000.0f
                       && self->mControls[self->x31cc_].mControl.mPosition.x > 6000.0f) {
                self->mActs[self->x31cc_] = 13;
                self->mIsTame[self->x31cc_] = 0;
            } else {
                self->mActs[self->x31cc_] = 6;
            }
            self->mSteps[self->x31cc_] = 0;
            if (self->mActs[(self->x31cc_ + 1) % 2] != 9 && self->mSteps[(self->x31cc_ + 1) % 2] != 0x2C
                && self->mSteps[(self->x31cc_ + 1) % 2] != 0x2D) {
                self->mActs[(self->x31cc_ + 1) % 2] = 14;
                self->mSteps[(self->x31cc_ + 1) % 2] = 0;
                fn_7F22DA88(self->mSigns[(self->x31cc_ + 1) % 2], -1);
            }
            self->mActs[2] = 6;
            self->mSteps[2] = 0;
            fn_7F22DA88(self->mSigns[2], -1);
        } else {
            gMerylHold = 4;
            self->x31bc_ = 9;
        }
    } else if ((gMerylHold & 1) && gState->mPlace[2] < 2000 && gState->mPlace[0] > 6000 && self->x31bc_ < 2
               && self->x31cc_ < 0) {
        s32 found = fn_7F43DD48(self, 2);

        if (!(self->mControls[2].mControl.mPosition.z < 2000.0f) || !(self->mControls[2].mControl.mPosition.x > 6000.0f)) {
            found = 0;
        }
        if (found) {
            self->x31bc_ = 2;
            self->x31c0_ = 0;
            self->x31cc_ = 2;
            if (self->mActs[0] != 9 && self->mActs[0] != 15) {
                self->mActs[0] = 14;
                self->mSteps[0] = 0;
            }
            if (self->mActs[1] != 9 && self->mActs[1] != 15) {
                self->mActs[1] = 14;
                self->mSteps[1] = 0;
            }
            self->mActs[2] = 14;
            self->mSteps[2] = 0;
        } else {
            gMerylHold &= ~1;
            gMerylHold |= 2;
        }
    } else if ((gMerylHold & 1) && self->mIsAngry != 0 && self->x31cc_ < 0 && self->x31ac_ > 0 && self->mActs[2] != 18) {
        gMerylHold &= ~1;
        gMerylHold |= 4;
    }
    seen = 0;
    VecSubtract(&self->mControls[0].mControl.mPosition, &self->mControls[1].mControl.mPosition, &way);
    self->mApart[0] = VecLength(&way);
    VecSubtract(&self->mControls[2].mControl.mPosition, &self->mControls[0].mControl.mPosition, &way);
    self->mApart[1] = VecLength(&way);
    VecSubtract(&self->mControls[2].mControl.mPosition, &self->mControls[1].mControl.mPosition, &way);
    self->mApart[2] = VecLength(&way);
    if (self->x3064_ > 0) {
        self->x3064_--;
    }
    self->x3480_ = 0;
    for (i = 0; i < self->mLast + 1; i++) {
        isAsleep = fn_7F448EA8(self, i);
        if (self->x3128_[i] > 0) {
            self->x3128_[i]--;
        }
        if (self->x3068_[i] > 0) {
            self->x3068_[i]--;
        }
        act = self->mActs[i];
        if (self->mIsGone[i] != 0) {
            fn_7F43F07C(self, i);
            self->mTargets[i].mFlags |= 0x100;
            if (self->x3458_ == 0 && self->x345c_ == 0) {
                if (self->mScene != 0) {
                    if (self->x348c_ > 0) {
                        self->x348c_--;
                        self->mControls[i].mControl.mPosition = gNoisePlace;
                    } else if (gFrames % 256 < 128) {
                        self->mControls[i].mControl.mPosition = gSnakePosition;
                    } else if (gFrames % 4096 < 0xC00) {
                        self->mControls[i].mControl.mPosition.x = 11000.0f;
                        self->mControls[i].mControl.mPosition.y = 0.0f;
                        self->mControls[i].mControl.mPosition.z = 12000.0f;
                    } else {
                        self->mControls[i].mControl.mPosition.x = 9000.0f;
                        self->mControls[i].mControl.mPosition.y = 0.0f;
                        self->mControls[i].mControl.mPosition.z = -8000.0f;
                    }
                } else if (gFrames % 256 < 128) {
                    self->mControls[i].mControl.mPosition = gSnakePosition;
                } else {
                    self->mControls[i].mControl.mPosition.x = 9000.0f;
                    self->mControls[i].mControl.mPosition.y = 0.0f;
                    self->mControls[i].mControl.mPosition.z = -8000.0f;
                }
            } else if (gFrames % 256 < 128) {
                self->mControls[i].mControl.mPosition = gSnakePosition;
            } else {
                self->mControls[i].mControl.mPosition = self->x3460_;
            }
        } else {
            isAwake = 0;
            fn_7F441100(self, i);
            fn_7F441060(&self->mGlows[i], 0xFF, 8);
            if (act != 8 && act != 9 && act != 10 && act != 11 && act != 12 && act != 13 && act != 19 && act != 20 && act != 16) {
                isAwake = 1;
                fn_7F43FCAC(self, i);
            }
            self->x3480_++;
            TO_ANGLES(from, self->mControls[i].mControl.mPosition);
            snake.x = gState->mPlace[0];
            snake.y = gState->mPlace[1];
            snake.z = gState->mPlace[2];
            self->mDistances[i] = fn_7F440300(&from, &snake, &self->mToSnake[i]);
            if (isAwake) {
                if (self->x3134_[i] > 0) {
                    self->x3134_[i]--;
                }
                if (self->x3134_[i] == 1) {
                    self->mIsTame[i] = 0;
                }
                if (isAsleep == 0 && self->mScene == 0) {
                    if (fn_7F4414D8(self, i) == 1) {
                        seen++;
                        if (self->x3134_[i] == 0 && self->mIsTame[i] == 0 && act != 6 && self->x31b8_ != 1 && self->mIsAngry != 1
                            && self->x31bc_ == 0) {
                            self->mIsAngry = 1;
                            fn_7F440560(self, i, 0);
                            if (i != 2) {
                                self->x33e4_ = 40;
                                self->x33e8_ = i;
                            }
                            if (self->x3064_ <= 0) {
                                SoundPlayAt(0x53, &self->mControls[i].mControl.mPosition, 1);
                                self->x3064_ = 60;
                            }
                            self->mActs[i] = 6;
                            self->mSteps[i] = 0;
                            self->x3448_ = 20;
                        }
                    } else if (self->mIsAngry == 1 && act != 6 && act != 17 && act != 18 && act != 19 && act != 20 && act != 14
                               && act != 21 && act != 22) {
                        self->mActs[i] = 6;
                        self->mSteps[i] = 0;
                    }
                }
            }
            fn_7F44A3CC(self, i);
            fn_7F44043C(self, i);
            if (i == 2) {
                fn_7F4494D0(self, i);
            } else {
                fn_7F43F140(self, i);
                fn_7F4492F8(self, i);
            }
        }
        if (self->x3058_[i] > -10) {
            self->x3058_[i]--;
        }
    }
    for (i = 0; i < kWolfDogs; i++) {
        self->mFrames[i]++;
        if (self->mMotionNumbers[i] == 1 || self->mMotionNumbers[i] == 12) {
            fn_7F43EF58(self, i);
        }
    }
    if (self->mActs[0] != 9 && self->mActs[1] != 9 && self->mActs[2] != 9 && self->mIsAngry == 1 && seen <= 0
        && !(gSnakeStatus & 2)) {
        self->x31ac_--;
        if (self->x31ac_ < 0 && self->mActs[0] != 18 && self->mActs[1] != 18 && self->mActs[0] != 10 && self->mActs[1] != 10
            && self->mActs[0] != 11 && self->mActs[1] != 11 && self->mActs[0] != 22 && self->mActs[1] != 22
            && self->mActs[2] != 22 && self->mActs[0] != 12 && self->mActs[1] != 12 && self->mActs[0] != 13
            && self->mActs[1] != 13 && isAsleep == 0 && !(gMerylHold & 1)) {
            self->mIsAngry = 0;
            self->x31ac_ = 0;
            fn_7F441708(self, 3, 0);
        }
    }
    self->x344c_ = gState->mPlace[1];
    fn_7F43F0D4(self);
    if (self->x33e4_ > 0) {
        self->x33e4_--;
        if (self->x33e4_ == 0) {
            fn_7F43D6D0(self, i, &self->mControls[self->x33e8_].mControl.mPosition, 0x7AF, 0);
        }
    }
}

static void WolfDogsEnd(WolfDogs* self) {
    s32 i;

    for (i = 0; i < self->mLast + 1; i++) {
        self->mBodies[i].mMotion = self->mMotions[i];
        RadarRemove(&self->mMarks[i]);
        fn_7F023E10(&self->mControls[i].mControl);
        fn_7F042AAC(&self->mBodies[i]);
        TargetEnd(&self->mTargets[i]);
        TargetEnd(&self->mAttacks[i]);
        TargetEnd(&self->mHeadTargets[i]);
        AimTargetRemove(&self->mAimTargets[i]);
    }
    fn_7F0259FC(self->mCamera);
    if (self->mScene == 0) {
        fn_7F10C3F0(self->x3504_[0]);
        fn_7F10C3F0(self->x3504_[1]);
    }
}

/* Two walls that keep them out of places. */
static void WolfDogsMakeWalls(WolfDogs* self, s32 map) {
    {
        s32 ends[2][4] __attribute__((aligned(16)));

        ends[0][1] = 0;
        ends[0][3] = 2000;
        ends[1][1] = 0;
        ends[1][3] = 2000;
        ends[0][0] = 7575;
        ends[0][2] = -10000;
        ends[1][0] = 10600;
        ends[1][2] = -10000;
        self->x3504_[0] = fn_7F10C1C8(MapsGrounds(map), ends[0], ends[1], 0x26010);
    }
    {
        s32 ends[2][4] __attribute__((aligned(16)));

        ends[0][1] = 0;
        ends[0][3] = 2000;
        ends[1][1] = 0;
        ends[1][3] = 2000;
        ends[0][0] = -8700;
        ends[0][2] = 11900;
        ends[1][0] = -6900;
        ends[1][2] = 11900;
        self->x3504_[1] = fn_7F10C1C8(MapsGrounds(map), ends[0], ends[1], 0x26010);
    }
}

/* option isn't used: the text is read from where ScriptFind stopped. */
static s32 WolfDogsReadPlace(char* option, Vec4* to) {
    char* at = ScriptMore();

    if (at == NULL) {
        return 0;
    }
    ScriptFloats3(at, &to->x);
    return 1;
}

static s32 WolfDogsReadNumbers(char* option, s32* to) {
    s32 count = 0;
    char* at;

    for (;;) {
        at = ScriptMore();
        if (at == NULL) {
            break;
        }
        to[count] = ScriptValue(at);
        count++;
    }
    return count;
}

static s32 WolfDogsInit(WolfDogs* self, s32 name, s32 map) {
    char* at;
    Control* control;
    Body* body;
    s32 i, k;
    s32 names[3];
    s32 ways[3];

    self->mMap = map;
    MapSetCurrent(self->mMap);
    self->mName = name;
    MapOfBits(self->mMap);
    if ((at = ScriptFind('h')) != NULL) {
        self->mFunction = ScriptValue(at);
    } else {
        self->mFunction = -1;
    }
    if ((at = ScriptFind('o')) != NULL) {
        self->mItemFunction = ScriptValue(at);
    } else {
        self->mItemFunction = -1;
    }
    if ((at = ScriptFind('b')) != NULL) {
        self->mItemsMarked = ScriptValue(at);
    } else {
        self->mItemsMarked = 0;
    }
    if ((at = ScriptFind('s')) != NULL) {
        self->mScene = ScriptValue(at);
    } else {
        self->mScene = 0;
    }
    if ((at = ScriptFind('c')) != NULL) {
        self->x3458_ = ScriptValue(at);
        if (self->x3458_ != 1) {
            self->x3458_ = 0;
        }
    } else {
        self->x3458_ = 0;
    }
    if (self->mScene == 0 && self->x3458_ == 0) {
        if ((at = ScriptFind('r')) != NULL) {
            self->mLast = WolfDogsReadNumbers(at, ways);
        }
        if (self->mLast > 2) {
            self->mLast = 2;
        }
    } else {
        self->mLast = 2;
    }
    if ((at = ScriptFind('l')) != NULL) {
        self->mLifeMost = ScriptValue(at);
    } else {
        self->mLifeMost = 15;
    }
    if ((at = ScriptFind('d')) != NULL) {
        self->mDeathsMost = ScriptValue(at);
    } else {
        self->mDeathsMost = 2;
    }
    if ((at = ScriptFind('p')) != NULL) {
        WolfDogsReadPlace(at, &self->x3460_);
        self->x345c_ = 1;
    } else {
        self->x345c_ = 0;
    }
    if (ScriptFind('n') != NULL) {
        for (i = 0; i < 3; i++) {
            names[i] = ScriptNextNumber();
        }
    } else {
        for (i = 0; i < 3; i++) {
            names[i] = name;
        }
    }
    body = NULL;
    for (i = 0; i < self->mLast + 1; i++) {
        control = &self->mControls[i].mControl;
        if (fn_7F022FB4(control, names[i], 0, 0) < 0) {
            return -1;
        }
        fn_7F023EA8(control);
        if (self->mDeathsMost < 0 || self->mScene == 1 || self->x3458_ != 0) {
            if (i != 2) {
                self->mActs[i] = 15;
                self->mSteps[i] = 0;
                self->mIsGone[i] = 1;
                self->mControls[i].mControl.mPosition = gSnakePosition;
            } else {
                control->mPosition.x = self->x3460_.x + 200.0f;
                control->mPosition.y = self->x3460_.y;
                control->mPosition.z = self->x3460_.z + 200.0f;
            }
        }
        if (self->x3458_ == 0 || i == 2) {
            RadarAdd(&self->mMarks[i], &control->mPosition, 3, -1);
        } else {
            RadarAdd(&self->mMarks[i], &control->mPosition, 0, -1);
        }
        if (i == 2) {
            fn_7F023F7C(control, 1000, 250, 250);
            if (self->mScene == 1) {
                fn_7F023FB4(control, 250.0f, 250.0f + self->x3460_.y);
            } else {
                fn_7F023FB4(control, 250.0f, 100.0f + control->mPosition.y);
            }
        } else {
            fn_7F023F7C(control, 1000, 550, 550);
            fn_7F023FB4(control, 500.0f, 100.0f + control->mPosition.y);
        }
        if (self->mScene != 1 && i == 2) {
            control->x9c_ |= 0x10;
        } else {
            control->x9c_ |= 0x20;
        }
        fn_7F023FEC(control);
        fn_7F024034(control);
        fn_7F023FDC(control);
        fn_7F023FCC(control);
        fn_7F0688B0(control, 4);
        if (i != 2) {
            if (self->mScene != 1 && self->x3458_ == 0) {
                Patrol* patrol;
                PatrolPoint* point;

                if (gMaps->mWays->mPatrolCount < ways[i] + 1) {
                    ways[i] = 0;
                }
                patrol = &gMaps->mWays->mPatrols[ways[i]];
                self->mWayCounts[i] = patrol->mCount;
                if (self->mWayCounts[i] <= 0) {
                    return -1;
                }
                if (self->mWayCounts[i] >= 32) {
                    return -1;
                }
                point = patrol->mPoints;
                for (k = 0; k < self->mWayCounts[i]; k++) {
                    self->mWays[i][k].x = point->x;
                    self->mWays[i][k].y = point->y;
                    self->mWays[i][k].z = point->z;
                    self->mWays[i][k].w = (f32)point->x20_;
                    point++;
                }
                self->mWayBefores[i] = RandomUnsigned(0x1000) % self->mWayCounts[i];
                self->mWayNexts[i] = self->mWayBefores[i] + 1;
                if (self->mWayNexts[i] >= self->mWayCounts[i]) {
                    self->mWayNexts[i] = 0;
                }
                control->mPosition.x = self->mWays[i][self->mWayNexts[i]].x;
                control->mPosition.y = self->mWays[i][self->mWayNexts[i]].y;
                control->mPosition.z = self->mWays[i][self->mWayNexts[i]].z;
            }
        } else if (self->mScene != 1) {
            self->mFollowed = RandomUnsigned(2);
            control->mPosition = self->mControls[self->mFollowed].mControl.mPosition;
        }
        fn_7F44107C(self, i);
        body = &self->mBodies[i];
        switch (self->mScene) {
            case 0:
                if (i != 2) {
                    fn_7F04272C(body, 0x913BA4, 0x1000122);
                } else {
                    fn_7F04272C(body, 0x916DAE, 0x1000122);
                }
                fn_7F042C1C(body, self->mTurns0[i]);
                fn_7F042C2C(body, 1, 0x19E47, 0x20000);
                self->mMotions[i] = self->mBodies[i].mMotion;
                fn_7F042B20(body, &self->mLighting[i]);
                break;
            case 1:
                fn_7F04272C(body, 0x916DAE, 0x1000122);
                fn_7F042C1C(body, self->mTurns0[i]);
                fn_7F042C2C(body, 1, 0x19E47, 0x20000);
                self->mMotions[i] = self->mBodies[i].mMotion;
                fn_7F042B20(body, &self->mLighting[i]);
                break;
        }
        fn_7F042B6C(body, &control->mStep);
        fn_7F042C94(body, 0, 0, 0, 0xFFFFF, 0);
        fn_7F023E5C(control, body);
        ActorLink(self, self->mSigns[i] = fn_7F22DD68(&body->mObject->mParts[16], &self->mHeadTargets[i], control));
        if (i == 2 && self->mScene == 0) {
            self->x347c_ = 0;
            ActorLink(self, fn_7F176E10(body, &control->mPosition, &self->x347c_, 2));
        }
        fn_7F4406B8(self, i, map);
        TargetAdd(&self->mTargets[i]);
        TargetAdd(&self->mHeadTargets[i]);
        /* The map itself is passed where its address belongs: the game's mistake. */
        AimTargetSet(&self->mAimTargets[i], &body->mObject->mParts[0].mMatrix, body, (s32*)control->mMap, control, 2);
        AimTargetSetTarget(&self->mAimTargets[i], &self->mTargets[i]);
        AimTargetAdd(&self->mAimTargets[i]);
        if (self->x3458_ == 0) {
            self->mActs[i] = 0;
            self->mSteps[i] = 0;
            self->mIsTame[i] = 0;
            self->mIsGone[i] = 0;
        } else if (i == 2) {
            self->mActs[i] = 0;
            self->mSteps[i] = 0;
        } else {
            TargetClearFlags(&self->mTargets[i], 0x2004001);
            self->mTargets[i].mFlags |= kTargetOff;
        }
        if (gState->mDifficulty == 30) {
            self->mSleepTime = 18000;
        } else if (gState->mDifficulty < 30) {
            self->mSleepTime = 10800;
        } else if (gState->mDifficulty > 30) {
            self->mSleepTime = 32400;
        } else {
            self->mSleepTime = 18000;
        }
        self->x30ec_[i] = RandomUnsigned(0x1000) * 2;
        self->x3028_[i] = 0;
        self->x3040_[i] = 0;
        self->mMotionNumbers[i] = 2;
        self->mGlows[i] = 0xFF;
        self->mFrames[i] = RandomUnsigned(0x1000) * 2;
        self->x3134_[i] = 0;
        self->x3080_[i] = 0;
        fn_7F43D834(body, self->mTurns[i]);
        if (i == 2) {
            u32 bit = MapBit(MapNumber(self->mMap));

            self->mGoal = self->mControls[self->mFollowed].mControl.mPosition;
            self->mGoalPlace = fn_7F1025F8(bit, &self->mGoal, -1);
            self->mPlaces[i] = fn_7F1025F8(bit, &control->mPosition, -1);
        }
        self->mBreaths[i] = 1;
        if (i != 2 && self->mScene == 0) {
            ActorLink(self, fn_7F3828F4(body, &self->mBreaths[i], 9));
        } else {
            ActorLink(self, fn_7F3828F4(body, &self->mBreaths[i], 10));
        }
        self->x3158_[i] = 0;
        self->x3058_[i] = 0;
        self->x3068_[i] = (RandomUnsigned(0x40) + 30) * 2;
        self->x308c_[i] = -1;
        self->x3128_[i] = 0;
        self->x574_[i] = 1;
    }
    self->mModelLast = body->mObject->mModel;
    self->mModel = ResourceGet(ResourceId(0x913BA4, 'k'));
    self->x3064_ = 0;
    self->x31a4_ = 0;
    self->mIsAngry = 0;
    self->x31b8_ = 0;
    self->x33f8_ = 0;
    self->x3448_ = 0;
    self->x31bc_ = 0;
    self->mDeaths = 0;
    self->x31cc_ = -1;
    self->x31d0_ = 0;
    self->x31d4_ = 0;
    fn_7F43DAFC(self);
    if (self->mScene == 0) {
        WolfDogsMakeWalls(self, map);
    }
    self->x33e4_ = 0;
    self->x33e8_ = 0;
    self->x3484_ = 0;
    self->x3488_ = 0;
    self->x348c_ = 0;
    switch (self->mScene) {
        case 0:
            for (i = 0; i < 31; i++) {
                self->mMotionTable[i] = i;
                self->mMotionTable2[i] = i;
            }
            break;
        case 1:
            for (i = 0; i < 31; i++) {
                self->mMotionTable[i] = i;
                self->mMotionTable2[i] = i;
            }
            self->mMotionTable[9] = 3;
            self->mMotionTable[16] = 6;
            self->mMotionTable[24] = 4;
            self->mMotionTable[28] = 5;
            break;
    }
    self->mMotionTable[29] = 15;
    self->mMotionTable[30] = 13;
    self->mMotionTable2[29] = 0x27;
    self->mMotionTable2[30] = 0x26;
    self->mMotionTable2[5] = 0x1D;
    self->mMotionTable2[0] = 0x1E;
    self->mMotionTable2[10] = 0x1F;
    self->mMotionTable2[11] = 0x20;
    self->mMotionTable2[20] = 0x21;
    self->mMotionTable2[12] = 0x22;
    self->mMotionTable2[3] = 0x23;
    self->mMotionTable2[24] = 0x24;
    self->mMotionTable2[14] = 0x25;
    self->mMotionTable2[13] = 0x26;
    self->mMotionTable2[15] = 0x27;
    self->mMotionTable2[16] = 0x28;
    self->mMotionTable2[28] = 0x29;
    return 0;
}

void* NewWolfDogs(s32 name, s32 map) {
    WolfDogs* self = ActorNew(6, 0x2000, sizeof(WolfDogs), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WolfDogsUpdate, (ActorFunc)WolfDogsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (WolfDogsInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
