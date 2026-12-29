#include "Engine/GameState.h"
#include "Engine/System.h"
#include "Game/HindBoss.h"
#include "Game/Hind.h"
#include "Game/Tank.h"
#include "Sound/Playing.h"

/* The Hind's machine gun. Its shots begin far off and below, and come closer to what it aims at while it shoots. */

/* 1: it doesn't shoot, 2: it only aims */
s32 HindBossShoot(HindBoss* self) {
    Vec4 goal;
    f32 off;
    s32 level;
    s32 result = 1;

    if (self->mIsSilent == 0 && (self->x6b8_ == 2 || self->x6b8_ == 3)) {
        if (self->x1580_ != 0 || self->mHoldsFire != 0) {
            self->x1580_--;
            self->x1574_ = 0;
        }
        if (self->x1574_ > 0) {
            self->x1574_--;
            if (self->mGunSound == 0) {
                f32 length;

                self->mGunSound = fn_80050158(fn_8004F994(0x7E5, 0, 0, 0, 0), 0, &self->mControl.mPosition, 2, 0, 0);
                self->mGunWay.x = self->mControl.mPosition.x - self->mLook.x;
                self->mGunWay.y = 0.0f;
                self->mGunWay.z = self->mControl.mPosition.z - self->mLook.z;
                self->mGunOff = 80;
                self->mGunOff *= 4;
                length = SqrtAbs(self->mGunWay.x * self->mGunWay.x + self->mGunWay.z * self->mGunWay.z);
                if (length) {
                    self->mGunWay.x /= length;
                    self->mGunWay.z /= length;
                }
            }
        } else if (self->mGunSound != 0) {
            fn_80051688(self->mGunSound, 7, 0, 0);
            self->mGunSound = 0;
        }
        if (self->mGunOff > 0) {
            if (self->x6b8_ == 2) {
                self->x1580_ = 0;
                level = 10;
            } else {
                level = gState->mDifficulty;
            }
            switch (level) {
            case 10:
            default:
                self->mGunOff -= 3;
                break;
            case 20:
                self->mGunOff -= 4;
                break;
            case 30:
                self->mGunOff -= 5;
                break;
            case 40:
                self->mGunOff -= 8;
                break;
            case 50:
                self->mGunOff -= 10;
                break;
            }
        } else {
            self->mGunOff = 0;
        }
        if (self->mGunSound != 0) {
            s32 volume = fn_80052050(VolumeByDistance(&self->mControl.mPosition, 50, 99, 20000, 64000));
            fn_800506B8(self->mGunSound, volume, 2);
        }
        if (self->x850_ == 1 && gFrames % self->mGunPause == 0 && self->x1580_ == 0) {
            self->x1574_ = self->mGunPause + 4;
            if (self->x6b8_ == 2) {
                self->mBurstsLeft--;
                if (self->mBurstsLeft < 0) {
                    self->mBurstsLeft = RandomUnsigned(16) + 8;
                    self->mHoldsFire = 1 - self->mHoldsFire;
                }
                if (self->mHoldsFire != 0) {
                    return result;
                }
            }
            off = self->mGunOff * 5;
            goal = self->mLook;
            goal.x -= self->mGunWay.z * off;
            goal.y -= off;
            goal.z -= self->mGunWay.x * off;
            result = HindGunAim(&self->mBody, &self->mControl, &goal, self->mTurns, self->mScale, 40.0f, 15000.0f, 512.0f,
                       1, NULL, 3, 4, 8);
        } else {
            if (self->mGunSound == 0) {
                self->mGunOff = 80;
                self->mGunOff *= 4;
                off = self->mGunOff * 5;
            }
            goal = self->mLook;
            goal.x -= self->mGunWay.z * off;        /* the game's mistake: off isn't set while the sound still goes on */
            goal.y -= off;
            goal.z -= self->mGunWay.x * off;
            HindGunAim(&self->mBody, &self->mControl, &goal, self->mTurns, self->mScale, 40.0f, 15000.0f, 512.0f,
                       0, NULL, 3, 4, 8);
            result = 2;
        }
    }
    return result;
}
