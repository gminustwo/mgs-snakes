#include "Game/GameTask.h"
#include "Game/HudFlags.h"
#include "Game/Tank.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/Motion.h"
#include "Game/SoundPlace.h"
#include "Game/StatusSet.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The man who comes out of the tank's hatch now and then and throws something at Snake, and the hatch itself (guesses, from the motions'
 * sounds and the numbers the hatch's angle takes). */

enum { kThrowerModel = 0xF13B76, kThrowerMotions = 0x2EE68F };
enum { kHatchOpen = -1592, kHatchStep = 22 };



static TankMan* NewTankThrower(Tank* tank);

void TankHatchUpdate(Tank* self) {
    Vec4 place;
    Vec4 at;

    if (self->xdf4_ == 2) {
        place = gSnakePosition;
    } else {
        place = self->mControl.mPosition;
    }
    at = place;
    if (gTank->x1c24_ <= 0 && self->xde0_ == NULL) {
        if (self->xde4_ == 1) {
            if (self->xde8_ <= 1) {
                gTank->mHatchDelay = 100;
            } else {
                gTank->mHatchDelay = 1;
            }
        }
        if (gTank->mHatchDelay == 1) {
            if (self->xde8_ <= 1 || rand() % 2 == 0) {
                self->xde0_ = NewTankThrower(self);
                if (self->xdf4_ == 2) {
                    GameStatusSet(0x20000000);
                    HudFlagsSet(0x33F);
                    if (self->xdf0_ <= 3) {
                        fn_7F042C94(&self->xde0_->mBody, 0, 9, 0, 0, 40);
                    } else if (self->xdf0_ <= 5) {
                        fn_7F042C94(&self->xde0_->mBody, 0, 10, 0, 0, 40);
                    } else {
                        fn_7F042C94(&self->xde0_->mBody, 0, 11, 0, 0, 40);
                    }
                } else {
                    switch (rand() % 3) {
                    case 0:
                        fn_7F042C94(&self->xde0_->mBody, 0, 9, 0, 0, 40);
                        break;
                    case 1:
                        fn_7F042C94(&self->xde0_->mBody, 0, 10, 0, 0, 40);
                        break;
                    case 2:
                        fn_7F042C94(&self->xde0_->mBody, 0, 11, 0, 0, 40);
                        break;
                    }
                }
            } else {
                gTank->x1c24_ = self->mShellPause * 2 / 3;
                SoundPlayVolume(&at, 0x604, 63);
            }
        }
    }
    if (--gTank->mHatchDelay < 0) {
        gTank->mHatchDelay = 0;
    }
    if (--gTank->x1c24_ < 0) {
        gTank->x1c24_ = 0;
    }
    if (gTank->x1c24_ > 0) {
        return;
    }
    if (self->xde0_ != NULL && self->xde0_->mBody.mMotion->mLayers->mNumber != 5 && self->xde0_->mWaitTime == 0) {
        self->mTurns[8].x = EaseStep(self->mTurns[8].x, kHatchOpen, kHatchStep);
        if (self->mTurns[8].x >= -1526 && self->mTurns[8].x < -1504) {
            SoundPlayVolume(&at, 0x600, 63);
        }
    }
    if (self->xde0_ == NULL || (self->xde0_ != NULL && self->xde0_->mBody.mMotion->mLayers->mNumber == 5)) {
        self->mTurns[8].x = EaseStep(self->mTurns[8].x, 0, kHatchStep);
        if (self->mTurns[8].x >= -88 && self->mTurns[8].x < -66) {
            SoundPlayVolume(&at, 0x5FF, 63);
        }
    }
}

static void TankThrowerUpdate(TankMan* self);
static void TankThrowerEnd(TankMan* self);

static TankMan* NewTankThrower(Tank* tank) {
    Vec4 at;
    TankMan* self = ActorNew(8, 0x2000, sizeof(TankMan), 0);

    if (self == NULL) {
        return NULL;
    }
    self->mIsNew = 1;
    self->mTank = tank;
    ActorSetFuncs(self, (ActorFunc)TankThrowerUpdate, (ActorFunc)TankThrowerEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (fn_7F022FB4(&self->mControl, self->mTank->mName, self->mTank->mMap, 0) < 0) {
        ActorEnd(self);
        return NULL;
    }
    self->mControl.mFlags |= 3;
    self->mControl.x30_ = 0;
    fn_7F024060(&self->mControl, 3);
    self->mLighting.mPower[0] = self->mTank->mLighting.mPower[0];
    self->mLighting.mPower[1] = self->mTank->mLighting.mPower[1];
    self->mLighting.mPower[2] = self->mTank->mLighting.mPower[2];
    fn_7F04272C(&self->mBody, kThrowerModel, 0x122);
    BodyNothing(&self->mBody, kThrowerModel, 0x10);
    fn_7F042C2C(&self->mBody, 3, kThrowerMotions, 0x20000);
    fn_7F042B20(&self->mBody, &self->mLighting);
    self->mBody.mObject->mFlags |= 0x3000;
    if (gState->mLife != 0 && gPlayStopWait == 0 && self->mTank->xde8_ <= 1) {
        self->mTank->mState = 3;
        self->mTank->xdf4_ = 2;
        self->mWeapon = gState->mWeapon;
        self->mItem = gState->mItem;
        gState->mWeapon = 0;
        if (gState->mItem != 12 && gState->mItem != 13) {
            gState->mItem = 0;
        }
    }
    self->mWaitTime = 30;
    self->mOffset = lbl_7F493220;
    self->mOffset.x = 50.0f;
    self->mOffset.y = -2500.0f;
    at.x = 0.0f;
    at.y = -30.0f;
    at.z = 130.0f;
    at.w = 1.0f;
    fn_7F2C5C9C(self, 0x3A63D5, &self->mBody, 12, &at, 90, 32);
    return self;
}

static void TankThrowerUpdate(TankMan* self) {
    Vec4 heard;
    Vec4 place;
    Vec4 ahead;
    Vec4 at;
    s32 volume;

    if ((self->mBody.mMotion->mLayers->mFlags & 4) && self->mWaitTime == 1) {
        ActorEnd(self);
        return;
    }
    if (--self->mWaitTime < 0) {
        self->mWaitTime = 0;
    }
    if (self->mWaitTime > 0) {
        return;
    }
    memset(&self->mBodyControl.mStep, 0, 8);        /* the author's sizeof(pointer) or s16 vector, a guess */
    fn_7F04291C(&self->mBody);
    fn_7F023170(&self->mControl);
    place = self->mBodyControl.mStep;
    fn_7F0429C4(&self->mBody);
    self->mBodyControl.mStep = place;
    LightsAt(&self->mControl.mPosition, &self->mLighting, &self->mBody.mObject->mLights);
    if (!self->mIsNew) {
        self->mBody.mObject->mFlags &= ~0x3000;
    }
    self->mControl.mStep.x = 0.0f;
    self->mControl.mStep.z = 0.0f;
    if (self->mTank->xdf4_ == 2) {
        heard = gSnakePosition;
        volume = 63;
    } else {
        heard = self->mControl.mPosition;
        volume = self->mTank->mVolume;
    }
    switch (self->mBody.mMotion->mLayers->mNumber) {
    case 9:
        if (self->mTime == 220 || self->mTime == 339) {
            SoundPlayVolume(&heard, 0x606, volume);
        }
        self->mTime++;
        break;
    case 10:
        if (self->mTime == 220) {
            SoundPlayVolume(&heard, 0x606, volume);
        }
        if (self->mBody.mMotion->mLayers->mNumber == 9        /* never here */
            && (self->mTime == 243 || self->mTime == 264 || self->mTime == 281 || self->mTime == 301)) {
            SoundPlayVolume(&heard, 0x82D, volume);
        }
        if (self->mBody.mMotion->mLayers->mNumber == 9 && (self->mTime == 336 || self->mTime == 365 || self->mTime == 390)) {
            SoundPlayVolume(&heard, 0x60A, volume);
        }
        self->mTime++;
        break;
    case 11:
        if (self->mTime == 23) {
            SoundPlayVolume(&heard, 0x608, volume);
        }
        if (self->mTime == 80) {
            SoundPlayVolume(&heard, 0x608, volume);
        }
        self->mTime++;
        break;
    }
    at = self->mOffset;
    TransformSet(&self->mTank->mParts[6]->mMatrix);
    place.z = place.y = place.x = 0.0f;
    ahead.x = 0.0f;
    ahead.y = 0.0f;
    ahead.z = 100.0f;
    TransformPoints(&at, &at, 1);
    TransformPoints(&place, &place, 1);
    TransformPoints(&ahead, &ahead, 1);
    ahead.x -= place.x;
    ahead.y -= place.y;
    ahead.z -= place.z;
    self->mControl.mTurn.x = -YawOf(ahead.y, SqrtAbs(ahead.x * ahead.x + ahead.z * ahead.z));
    self->mControl.mTurn.y = YawOf(ahead.x, ahead.z);
    self->mControl.mTurn.z = 0;
    place.x = self->mTank->mParts[6]->mMatrix.mRow[3].x;
    place.y = self->mTank->mParts[6]->mMatrix.mRow[3].y;
    place.z = self->mTank->mParts[6]->mMatrix.mRow[3].z;
    at = self->mOffset;
    at.y += self->mBody.mHeight;
    TransformSet(&self->mTank->mParts[6]->mMatrix);
    TransformPoints(&at, &at, 1);
    self->mControl.mPosition.y = at.y;
    self->mControl.mStep.x = place.x - self->mControl.mPosition.x + (at.x - place.x);
    self->mControl.mStep.z = place.z - self->mControl.mPosition.z + (at.z - place.z);
    if (self->mBody.mMotion->mLayers->mFlags & 4) {
        self->x4a8_ = 0;
        self->mTime = 0;
        self->mWaitTime = 30;
        self->mBody.mObject->mFlags |= 0x3000;
    }
    self->mIsNew = 0;
}

static void TankThrowerEnd(TankMan* self) {
    if (self->mTank->xdf4_ == 2) {
        if (self->mTank->xc54_ == 0) {
            self->mTank->mState = 2;
        } else {
            self->mTank->mState = 7;
        }
        self->mTank->xdf4_ = 1;
        self->mTank->xe84_[2] = self->mTank->mShellPause;
        gState->mWeapon = self->mWeapon;
        gState->mItem = self->mItem;
    }
    self->mTank->xde0_ = NULL;
    fn_7F042AAC(&self->mBody);
    fn_7F023E10(&self->mControl);
}
