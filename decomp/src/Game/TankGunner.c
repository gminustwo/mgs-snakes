#include "Game/StreamPlayer.h"
#include "Game/Tank.h"
#include "Engine/GameState.h"
#include "Engine/Transform.h"
#include "Game/AimTarget.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/HudFlags.h"
#include "Game/Motion.h"
#include "Game/SoundPlace.h"
#include "Game/StatusSet.h"
#include "Game/Walls.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"
#include "Sound/Voice.h"

/* The tank's gunner, up in its hatch. When his stamina is gone he stays where he is, when his life is gone he is thrown out; then the
 * next one takes the gun (guesses, from the motions and what the tank does). */

enum {
    kGunnerIdle = 0,
    kGunnerStunned = 2,             /* these are guesses */
    kGunnerThrown = 3,
    kGunnerLies = 4,
    kGunnerHit = 7,
    kGunnerFalls = 8
};

/* Kinds of attacks, bits of Target.mKind. Which weapon each one is isn't known. */
#define kKind2 0x2ULL
#define kKind8 0x8ULL
#define kKind10 0x10ULL
#define kKind40000 0x40000ULL
#define kKind80000 0x80000ULL
#define kKindHigh4000 0x400000000000ULL
#define kKindsWithoutFire 0x000800000004801CULL

enum { kGunnerModel = 0x26E012, kGunnerMotions = 0x2EE68F };


void fn_7F181FFC(void* actor, f32 x1200);

/* The larger target, at his part 2: only what stuns him takes his stamina away. */
static void TankGunnerHitLow(Target* attack, Target* target, void* data) {
    TankMan* self = data;
    s32 damage;
    s32 stuns = 0;
    s32 how;

    if (attack->mKind == kKindHigh4000) {
        return;
    }
    if (gTank->x4dc_) {
        return;
    }
    if (self->mTank->xe9c_[1] > 0) {
        return;
    }
    if (self->mTank->xe68_ != 0 || self->mTank->xc70_ <= 0) {
        return;
    }
    if (attack->mKind == kKind2 || attack->mKind == kKind80000) {
        if (self->mTank->xe68_ == 0) {
            self->mTank->xe68_ = 500;
        }
        TargetHurt(attack, target);
        stuns = 1;
        damage = self->mTank->xc70_ / 10 + 1;
        TargetForget(target);
    } else {
        damage = target->mDamage->mLife;
        damage -= TargetHurt(attack, target);
    }
    if (damage > 0 && stuns) {
        gTank->x1c1c_ = 120;
        if (attack->mKind == kKind2 || attack->mKind == kKind80000) {
            SoundPlayVolume(&self->mControl.mPosition, 0x120, gTank->mVolume);
        } else {
            SoundPlayVolume(&self->mControl.mPosition, 0x114, gTank->mVolume);
        }
        self->mTank->mStamina -= damage;
        self->mTank->xe9c_[1] = self->mTank->xd20_;
        if (self->mTank->mStamina <= 0) {
            gTank->x4dc_ = 1;
            gTank->xd0c_--;
            gTank->xe68_ = 0;
            how = 0;
            if (attack->mKind == kKindHigh4000) {
                how |= 1;
            }
            if (self != NULL) {
                fn_7F042C94(&self->mBody, 0, kGunnerFalls, 0, 0, 40);
                SoundPlayVolume(&self->mControl.mPosition, 0x120, gTank->mVolume);
                fn_7F22DA88(self->mMarks, how);
                TargetEnd(&self->mTarget);
            } else {
                SoundPlayVolume(&gTank->mControl.mPosition, 0x120, gTank->mVolume);
                fn_7F22DA88(gTank->x1c14_, how);
            }
            gTank->x1c18_ = 240;
            gTank->xd38_ = gTank->x1c18_;
        }
    } else if (attack->mKind == kKind10 || attack->mKind == kKind40000 || attack->mKind == kKind8) {
        if (damage >= self->mTank->xc70_ / self->mTank->xcf0_) {
            self->mTank->xe9c_[1] = self->mTank->xd1c_;
        } else {
            self->mTank->xe9c_[1] = self->mTank->xd20_;
        }
        gTank->x1c1c_ = 120;
        if ((self->mTank->mLife -= self->mTank->xc70_ / 10 + 1) <= 0) {
            self->mTank->mLife = 0;
        }
        if (self->mTank->mLife > 0) {
            fn_7F042C94(&self->mBody, 0, kGunnerHit, 0, 0, 40);
            SoundPlayVolume(&self->mControl.mPosition, 0x609, self->mTank->mVolume);
        }
        if (gState->mLife != 0 && gPlayStopWait == 0 && self->mTank->mLife <= 0) {
            TankGunnerDie(self, 0);
        }
    }
}

/* The smaller target, at his part 12. The tank gives its own hatch's target this function too, then without a gunner. */
void TankGunnerHit(Target* attack, Target* target, void* data) {
    TankMan* self = data;
    s32 damage;
    s32 stuns = 0;
    s32 how;

    if (self == NULL) {
        self = gTank->mMan;
        if (self == NULL && gTank->mHatchShown == 0) {
            return;
        }
    }
    if (gTank->xe68_ != 0 && self != NULL) {
        return;
    }
    if (gTank->xe9c_[1] > 0 || gTank->xc70_ <= 0) {
        return;
    }
    if (attack->mKind == kKindHigh4000 && attack->mPosition.y < target->mPosition.y && gTank->mHatchShown == 0) {
        return;
    }
    if (gTank->x4dc_) {
        return;
    }
    if (attack->mKind == kKind2 || attack->mKind == kKindHigh4000 || attack->mKind == kKind80000) {
        if (gTank->xe68_ == 0) {
            gTank->xe68_ = 500;
        }
        TargetHurt(attack, target);
        stuns = 1;
        damage = gTank->xc70_ / 6 + 1;
        TargetForget(target);
    } else {
        damage = target->mDamage->mLife;
        damage -= TargetHurt(attack, target);
    }
    if (damage > 0 && stuns) {
        gTank->x1c1c_ = 120;
        if (gTank->mHatchShown != 0) {
            damage *= 2;
            gTank->mHatchShown = 0;
        }
        gTank->mStamina -= damage;
        gTank->xe9c_[1] = gTank->xd20_;
        if (attack->mKind == kKind2 || attack->mKind == kKind80000) {
            SoundPlayVolume(&gTank->mControl.mPosition, 0x120, gTank->mVolume);
        } else {
            SoundPlayVolume(&gTank->mControl.mPosition, 0x114, gTank->mVolume);
        }
        if (gTank->mStamina <= 0) {
            gTank->x4dc_ = 1;
            gTank->xd0c_--;
            gTank->xe68_ = 0;
            how = 0;
            if (attack->mKind == kKindHigh4000) {
                how |= 1;
            }
            if (self != NULL) {
                fn_7F042C94(&self->mBody, 0, kGunnerFalls, 0, 0, 40);
                SoundPlayVolume(&self->mControl.mPosition, 0x120, gTank->mVolume);
                fn_7F22DA88(self->mMarks, how);
                TargetEnd(&self->mTarget);
            } else {
                SoundPlayVolume(&gTank->mControl.mPosition, 0x120, gTank->mVolume);
                fn_7F22DA88(gTank->x1c14_, how);
            }
            gTank->x1c18_ = 240;
            gTank->xd38_ = gTank->x1c18_;
        }
    } else if (damage > 0) {
        gTank->x1c1c_ = 120;
        if (damage >= gTank->xc70_ / gTank->xcf0_) {
            gTank->xe9c_[1] = gTank->xd1c_;
        } else {
            gTank->xe9c_[1] = gTank->xd20_;
        }
        damage = gTank->xc70_ / 6 + 1;
        if (attack->mKind == kKind10 || attack->mKind == kKind40000 || attack->mKind == kKind8 || gTank->mHatchShown != 0) {
            damage *= 2;
            gTank->mHatchShown = 0;
        }
        if ((gTank->mLife -= damage) <= 0) {
            gTank->mLife = 0;
        }
        if (gTank->mLife > 0) {
            if (self != NULL && (self->mBody.mMotion->mLayers->mNumber == 0 || self->mBody.mMotion->mLayers->mNumber == 1)) {
                fn_7F042C94(&self->mBody, 0, kGunnerHit, 0, 0, 40);
            }
            if (self != NULL) {
                SoundPlayVolume(&self->mControl.mPosition, 0x609, gTank->mVolume);
            } else {
                SoundPlayVolume((Vec4*)&gTank->mParts[10]->mMatrix.mRow[3], 0x609, gTank->mVolume);
            }
        }
        if (!(attack->mKind & kKindsWithoutFire)) {
            gTank->x1bfc_ = 64;
            if (gTank->x1c00_) {
                gTank->x1c00_ = 0;
                fn_7F181FFC(fn_7F182160((Vec*)&gTank->mParts[10]->mMatrix.mRow[3], &gTank->x1c00_, 512.0f), 0.02f);
            }
        }
        if (gState->mLife != 0 && gPlayStopWait == 0 && gTank->mLife <= 0) {
            s32 byForce = !(attack->mKind & kKindsWithoutFire);

            if (self == NULL) {
                gTank->mMan = NewTankGunner(gTank);
                self = gTank->mMan;
            }
            TankGunnerDie(self, byForce);
        }
    }
}

static void TankGunnerUpdate(TankMan* self);
static void TankGunnerEnd(TankMan* self);

TankMan* NewTankGunner(Tank* tank) {
    Vec4 size;
    Vec4 at;
    TankMan* self = ActorNew(8, 0x2000, sizeof(TankMan), 0);

    if (self == NULL) {
        return NULL;
    }
    self->mIsNew = 1;
    self->mTank = tank;
    ActorSetFuncs(self, (ActorFunc)TankGunnerUpdate, (ActorFunc)TankGunnerEnd);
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
    if (fn_7F022FB4(&self->mBodyControl, self->mTank->mName, self->mTank->mMap, 0) < 0) {
        ActorEnd(self);
        return NULL;
    }
    fn_7F04272C(&self->mBody, kGunnerModel, 0x122);
    BodyNothing(&self->mBody, kGunnerModel, 0x10);
    fn_7F042C2C(&self->mBody, 0, kGunnerMotions, 0x20000);
    fn_7F042B20(&self->mBody, &self->mLighting);
    fn_7F023E5C(&self->mBodyControl, &self->mBody);
    fn_7F042C94(&self->mBody, 0, 1, 0, 0xFFFFF, 0);
    self->mBody.mObject->mFlags |= 0x3000;
    size.z = size.y = size.x = 75.0f;
    TargetInit(&self->mTarget, 0x42000011, self->mTank->mMap, 2, &size, &lbl_7F493220);
    TargetSetDamage(&self->mTarget, &self->mDamage, 1, self->mTank->mLife, self->mTank->mLife, 0, &lbl_7F493220);
    TargetSetFunc(&self->mTarget, TankGunnerHit, self);
    TargetAdd(&self->mTarget);
    TargetSetName(&self->mTarget, 0x1A0A);
    size.y = size.x = 225.0f;
    TargetInit(&self->mTarget2, 0x42000011, self->mTank->mMap, 2, &size, &lbl_7F493220);
    TargetSetDamage(&self->mTarget2, &self->mDamage, 1, self->mTank->mLife, self->mTank->mLife, 0, &lbl_7F493220);
    TargetSetFunc(&self->mTarget2, TankGunnerHitLow, self);
    TargetAdd(&self->mTarget2);
    TargetSetName(&self->mTarget2, 0x1A0A);
    AimTargetSet(&self->mAim, &self->mBody.mObject->mParts[12].mMatrix, &self->mBody, &self->mControl.mMap, &self->mControl, 2);
    AimTargetSetTarget(&self->mAim, &self->mTarget);
    AimTargetAdd(&self->mAim);
    self->mOffset = lbl_7F493220;
    self->mOffset.z = -250.0f;
    self->mOffset.y = -2900.0f;
    gTank->x4dc_ = 0;
    self->x4b8_ = 1;
    ActorLink(self, fn_7F3828F4(&self->mBody, &self->x4b8_, 2));
    ActorLink(self, self->mMarks = fn_7F22DD68(&self->mBody.mObject->mParts[12], &self->mTarget, &self->mControl));
    at.x = 0.0f;
    at.y = -30.0f;
    at.z = 130.0f;
    at.w = 1.0f;
    fn_7F2C5C9C(self, 0xA8300E, &self->mBody, 12, &at, 100, 16);
    return self;
}

void TankGunnerDie(TankMan* self, s32 byForce) {
    if (gTank->x4dc_) {
        return;
    }
    gState->x16c_++;
    gTank->x4dc_ = 1;
    self->mTank->xd0c_--;
    if (byForce) {
        TargetEnd(&self->mTarget);
        SoundPlayVolume(&self->mControl.mPosition, 0x5F4, self->mTank->mVolume);
        fn_7F042AAC(&self->mBody);
        fn_7F04272C(&self->mBody, kGunnerModel, 0x122);
        BodyNothing(&self->mBody, kGunnerModel, 0x10);
        fn_7F042C2C(&self->mBody, 0, kGunnerMotions, 0x20000);
        fn_7F042B20(&self->mBody, &self->mLighting);
        fn_7F023E5C(&self->mBodyControl, &self->mBody);
        if (self->mTank->xd0c_) {
            fn_7F042C94(&self->mBody, 0, kGunnerThrown, 0, 0, 40);
        } else {
            fn_7F042C94(&self->mBody, 0, kGunnerHit, 0, 0, 40);
        }
        fn_7F04291C(&self->mBody);
        TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
        fn_7F0429C4(&self->mBody);
        SoundPlayVolume(&self->mControl.mPosition, self->mTank->xd0c_ > 1 ? 0x602 : 0x605, self->mTank->mVolume);
        self->mControl.mTurn.x = 0;
        self->mControl.mTurn.y = YawOf(-self->mControl.mPosition.x, -self->mControl.mPosition.z);
        self->mControl.mTurn.z = 0;
        self->x488_ = 0;
        self->mTank->x1c18_ = 400;
    } else {
        fn_7F042C94(&self->mBody, 0, kGunnerFalls, 0, 0, 40);
        SoundPlayVolume(&self->mControl.mPosition, self->mTank->xd0c_ > 1 ? 0x602 : 0x605, self->mTank->mVolume);
        self->mTank->x1c18_ = 400;
    }
}

static void TankGunnerUpdate(TankMan* self) {
    Vec4 last;
    Vec4 at = {0.0f, -200.0f, -250.0f, 0.0f};
    Vec4 place;
    Vec4 ahead;
    s32 frame;

    self->mBodyControl.mStep = lbl_7F493220;
    fn_7F04291C(&self->mBody);
    fn_7F023170(&self->mControl);
    place = self->mBodyControl.mStep;
    fn_7F0429C4(&self->mBody);
    self->mBodyControl.mStep = place;
    LightsAt(&self->mControl.mPosition, &self->mLighting, &self->mBody.mObject->mLights);
    if (!self->mIsNew) {
        self->mBody.mObject->mFlags &= ~0x3000;
    }
    if (--self->mBlinkTime < 0) {
        self->mBlinkTime = 0;
    }
    if (--self->x4a0_ < 0) {
        self->x4a0_ = 0;
    }
    if (--self->mSceneTime < 0) {
        self->mSceneTime = 0;
    }
    if (self->mSceneTime == 0 && self->mTank->xdf4_ == 3) {
        if (self->mTank->xc54_ == 0) {
            self->mTank->mState = 2;
        } else {
            self->mTank->mState = 7;
        }
        self->mTank->xdf4_ = 1;
        self->mTank->mBar.mName[8]++;           /* the next one's letter */
        self->mTank->mLife = self->mTank->xc70_;
        gState->mWeapon = self->mWeapon;
        gState->mItem = self->mItem;
    }
    if (self->mBody.mMotion->mLayers->mFrame <= 1) {
        self->mHeight = self->mBody.mHeight;
        switch (self->mBody.mMotion->mLayers->mNumber) {
        case 0:
        case 1:
        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
            self->mOffset.y = 0.0f;
            break;
        case 8:
            self->mOffset.y = 100.0f;
            break;
        case 2:
            self->mOffset.y = -2900.0f;
            break;
        }
    }
    if (self->mBody.mMotion->mLayers->mNumber == 8 || self->mBody.mMotion->mLayers->mNumber == 3
        || self->mBody.mMotion->mLayers->mNumber == 4) {
        s32 blink = self->mBody.mMotion->mLayers->mFrame % 16;

        if (self->mBody.mMotion->mLayers->mNumber == 3 && self->mBody.mMotion->mLayers->mFrame < 80) {
            blink = 0;
        }
        if (self->mBody.mMotion->mLayers->mNumber == 4) {
            blink = self->mBlinkTime % 16;
        }
        if (blink > 8) {
            self->mBody.mObject->mFlags |= 0x3000;
        } else {
            self->mBody.mObject->mFlags &= ~0x3000;
        }
    }
    if (self->mBody.mMotion->mLayers->mNumber == kGunnerThrown) {
        frame = self->mBody.mMotion->mLayers->mFrame;
        if (frame <= 2) {
            self->mOffset.y = 0.0f;
            self->mHeight = self->mBody.mHeight;
            self->mFlyX = rand() % 50 - 25;
            self->mFlyZ = rand() % 50 - 25;
            if (self->mFlyX < 0) {
                self->mFlyX -= 25;
            } else {
                self->mFlyX += 25;
            }
            at = self->mOffset;
            at.y += self->mBody.mHeight - self->mHeight;
            TransformSet(&self->mTank->mParts[12]->mMatrix);
            place = lbl_7F493220;
            TransformPoints(&at, &at, 1);
            self->mControl.mPosition = at;
        }
        self->mBodyControl.mStep.y = -5 * frame + 200;
        self->mBodyControl.mStep.x = self->mFlyX;
        self->mBodyControl.mStep.z = self->mFlyZ;
    } else {
        self->mBodyControl.mStep.y = self->mBody.mHeight - self->mHeight;
    }
    self->mControl.mStep.x = 0.0f;
    self->mControl.mStep.z = 0.0f;
    switch (self->mBody.mMotion->mLayers->mNumber) {
    case kGunnerHit:
        self->mTank->xe9c_[1] = self->mTank->xd1c_;
    case 0:
    case 1:
    case 2:
    case 5:
    case 6:
        if (self->mBody.mMotion->mLayers->mNumber == 2 && self->mTank->xd18_ == 1) {
            self->mTank->xd18_ = 0;
            if (gState->mLife != 0 && gPlayStopWait == 0) {
                self->x4a0_ = 150;
                self->mSceneTime = 120;
                SoundPlayVolume(&gSnakePosition, 0x603, 63);
                GameStatusSet(0x20000000);
                HudFlagsSet(0x33F);
                StreamPlayVoice(self->mTank->x1bcc_, 0, 16);
                self->mTank->mState = 3;
                self->mTank->xdf4_ = 3;
                self->mWeapon = gState->mWeapon;
                self->mItem = gState->mItem;
                gState->mWeapon = 0;
                if (gState->mItem != 12 && gState->mItem != 13) {
                    gState->mItem = 0;
                }
            }
        } else if (self->mBody.mMotion->mLayers->mNumber == 1 && self->mTank->xd18_ == 0 && self->x4a0_ <= 0
                   && self->mTank->xdf8_ >= 30) {
            if (rand() % 3) {
                self->x4a0_ = 150;
            }
        }
        at = self->mOffset;
        at.y += self->mBody.mHeight - self->mHeight;
        TransformSet(&self->mTank->mParts[12]->mMatrix);
        place = lbl_7F493220;
        ahead.x = 0.0f;
        ahead.y = 50.0f;
        ahead.z = 100.0f;
        TransformPoints(&at, &at, 1);
        TransformPoints(&place, &place, 1);
        TransformPoints(&ahead, &ahead, 1);
        ahead.x -= place.x;
        ahead.y -= place.y;
        ahead.z -= place.z;
        self->mControl.mRotation.x = -YawOf(ahead.y, SqrtAbs(ahead.x * ahead.x + ahead.z * ahead.z));
        self->mControl.mRotation.y = YawOf(ahead.x, ahead.z);
        self->mControl.mRotation.z = 0;
        self->mControl.mTurn.x = -YawOf(ahead.y, SqrtAbs(ahead.x * ahead.x + ahead.z * ahead.z));
        self->mControl.mTurn.y = YawOf(ahead.x, ahead.z);
        self->mControl.mTurn.z = 0;
        place.x = self->mTank->mParts[12]->mMatrix.mRow[3].x;
        place.y = self->mTank->mParts[12]->mMatrix.mRow[3].y;
        place.z = self->mTank->mParts[12]->mMatrix.mRow[3].z;
        self->mControl.mPosition.y = at.y;
        self->mControl.mStep.x = place.x - self->mControl.mPosition.x + (at.x - place.x);
        self->mControl.mStep.z = place.z - self->mControl.mPosition.z + (at.z - place.z);
        place = self->mBody.mObject->mParts[12].mMatrix.mRow[3];
        place.w = 1.0f;
        TargetSetPlace(&self->mTarget, &place, gCurrentMap);
        place = self->mBody.mObject->mParts[2].mMatrix.mRow[3];
        place.w = 1.0f;
        TargetSetPlace(&self->mTarget2, &place, gCurrentMap);
        TransformMake(&place, &gNoAngles);
        TransformGet(&self->x430_);
        break;
    case kGunnerThrown:
        if (!self->mHasLanded) {
            TransformMake(&lbl_7F493220, &self->mControl.mRotation);
            place.x = 0.0f;
            place.y = self->mBodyControl.mStep.y;
            place.z = SqrtAbs(self->mBodyControl.mStep.x * self->mBodyControl.mStep.x
                              + self->mBodyControl.mStep.z * self->mBodyControl.mStep.z);
            TransformPoints(&place, &self->mControl.mStep, 1);
            self->mControl.mStep.y = 0.0f;
            last = self->mControl.mPosition;
            ahead = self->mControl.mPosition;
            ahead.x += place.x;
            ahead.y += place.y;
            ahead.z += place.z;
            last.x -= place.x;
            last.y -= place.y;
            last.z -= place.z;
        }
        if (place.y <= 0.0f) {
            if (fn_7F10B744(self->mControl.mMap, &last, &ahead, 0xF, 0xF3FFF0, 0)) {
                fn_7F10B7C4(&self->mControl.mPosition);
                if (!self->mHasLanded) {
                    self->mHasLanded = 1;
                    self->mControl.mPosition.y += 150.0f;
                    SoundPlayVolume(&self->mControl.mPosition, 0x33, self->mTank->mVolume);
                }
            }
        }
        if (!self->mHasLanded) {
            self->mControl.mPosition = ahead;
        }
        break;
    case kGunnerLies:
        if (self->mBlinkTime == 0) {
            ActorEnd(self);
            return;
        }
        break;
    }
    if (self->mBody.mMotion->mLayers->mFlags & 4) {
        switch (self->mBody.mMotion->mLayers->mNumber) {
        case kGunnerHit:
            if (self->mTank->mLife == 0) {
                ActorEnd(self);
            } else {
                self->mTank->xe68_ = 500;
            }
            break;
        case 2:
            fn_7F042C94(&self->mBody, 0, kGunnerIdle, 0, 0, 40);
            self->mOffset.y = 0.0f;
            break;
        case 5:
        case kGunnerFalls:
            ActorEnd(self);
            return;
        case kGunnerThrown:
            self->mBlinkTime = 60;
            fn_7F042C94(&self->mBody, 0, kGunnerLies, 0, 0, 40);
            if (!self->mHasLanded) {
                self->mHasLanded = 1;
                SoundPlayVolume(&self->mControl.mPosition, 0x33, self->mTank->mVolume);
            }
            break;
        case 0:
        case 1:
        case 4:
        case 6:
            break;
        }
    }
    self->mTank->xdd0_ = self->mControl.mPosition;
    self->mIsNew = 0;
}

static void TankGunnerEnd(TankMan* self) {
    self->mTank->mMan = NULL;
    fn_7F042AAC(&self->mBody);
    fn_7F023E10(&self->mControl);
    fn_7F023E10(&self->mBodyControl);
    TargetEnd(&self->mTarget);
    TargetEnd(&self->mTarget2);
    AimTargetRemove(&self->mAim);
}
