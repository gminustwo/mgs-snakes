#include "Engine/Ease.h"
#include "Game/Effects.h"
#include "Game/Raven.h"
#include "Game/SoundPlace.h"
#include "Sound/Playing.h"
#include "Sound/Voice.h"

/* Vulcan Raven's frame: his life bar, his field of view on the radar, and the barrels of his gun, which turn with a sound of their own. */

static void RavenShowLife(Raven* self) {
    self->mBar.mLife = self->mLife;
    if (self->mBar.mLife < 0) {
        self->mBar.mLife = 0;
    }
    self->mBar.mStamina = self->mTarget.mDamage->x16_;
    if (self->mBar.mStamina < 0) {
        self->mBar.mStamina = 0;
    }
}

static void RavenShowView(Raven* self) {
    fn_7F041A9C(&self->mMark, self->mControl.mRotation.y, self->mSeeWidth, self->mSeeLength, self->mSeeColor);
}

static void RavenMakeBar(Raven* self) {
    LifeBar* bar = &self->mBar;

    fn_7F27E314(bar, "RAVEN", 16, 180, 3, self->mMaxLife, self->mMaxLife, 0, 30, 10);
    fn_7F27E4C4(bar, 2);
    fn_7F27E598(bar, self->mMaxStamina, self->mMaxStamina, 0, 30);
    fn_7F27E0C8(bar);
    fn_7F27E638(bar);
}

static void RavenFall(Raven* self) {
    self->mControl.mHeight = self->mBody.mHeight;
    self->mControl.x40_ = EaseBy2(self->mControl.x40_, 450);
    if (self->mFall < 0 && self->mControl.mOnGround) {
        self->mFall = 0;
    }
    self->mFall -= 16;
    self->mControl.mStep.y = self->mFall;
}

void RavenStart(Raven* self) {
    RavenInitThinking(self);
}

void RavenFrame(Raven* self) {
    u16 sound;

    RavenThink(self);
    switch (self->mBarStep) {
    case 0:
        self->mBarStep = 1;
        break;
    case 1:
        self->mBarStep = 2;
        RavenMakeBar(self);
        RavenShowLife(self);
        RavenShowView(self);
        break;
    case 2:
        RavenShowLife(self);
        RavenShowView(self);
        break;
    }
    RavenFall(self);
    self->mGunBody.mObject->mParent = &self->mBody.mObject->mParts[6].mMatrix;
    fn_7F0427FC(&self->mGunBody);
    switch (self->mGun) {
    case kRavenGunBegins:
        self->mSpin = 0;
        RavenSetGun(self, kRavenGunShoots);
        self->mGunTime = 0;
        SoundPlayAt(0x70E, &self->mSoundPlace, 1);
        if (fn_80051BB0(self->mGunSound, 0, 0)) {
            fn_80050B54(self->mGunSound, 3);
            self->mGunSound = 0;
        }
        sound = fn_8004F994(0x70D, 0, &self->mGunVolume, 0, 0);
        if (sound) {
            self->mGunSound = fn_80050158(sound, self->mGunVolume, NULL, 0x25, 0, 0);
        }
        /* fall through */
    case kRavenGunShoots:
        self->mGunTime++;
        self->mSpin += 20;
        if (self->mGunTime > 15) {
            RavenSetGun(self, kRavenGunEnds);
            self->mGunTime = 0;
        }
        break;
    case kRavenGunEnds:
        if (self->mGunSound != 0 && fn_80051BB0(self->mGunSound, 0, 0)) {
            fn_7F176740(self->mGunSound, 1, &self->mSoundPlace, 3, self->mGunVolume);
        }
        break;
    default:
        self->mSpin -= 6;
        if (self->mSpin < 0) {
            self->mSpin = 0;
        } else if (fn_7F0688B8() - self->mSpinSince > self->mGunTime + 4) {
            self->mGunTime += 6;
            self->mSpinSince = fn_7F0688B8();
        }
        if (self->mGunSound != 0 && fn_80051BB0(self->mGunSound, 0, 0)) {
            fn_80051688(self->mGunSound, 7, 0, 0);
            self->mGunSound = 0;
        }
        break;
    }
    self->mGunTurns[1].y += self->mSpin;
}
