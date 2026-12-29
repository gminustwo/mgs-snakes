#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Memory.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Tank.h"
#include "Runtime/String.h"
#include "Sound/Playing.h"

/* What the tank shoots with: the cannon in its turret, for Snake far away, and the machine gun on its hatch with a gunner of its own.
 * The gun is aimed every fourth frame, the cannon in all but the fourth; they turn a little every frame. Where the tank drives next is
 * chosen on the way. */

#ifdef __MWERKS__
#define ABS(x) __abs(x)
#else
#define ABS(x) __builtin_abs(x)
#endif
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))

/* angles, 4096 a turn */
#define kCannonUp (-0x11C)
#define kGunUp (-0x1C7)

/* self->mTurns and mParts */
enum { kTurret = 3, kCannon = 5, kLid = 11, kHatch = 12, kGun = 13, kCannonEnd = 15, kGunEnd = 16 };

void* NewTankShell(s32 name, Matrix* from, s32 side, Vec4* aim, s32 force, s32 range, s32 speed, s32* result);

static void TankChooseGoal(Tank* self);

static s32 sSnakeHeight = 350;                              /* above his part 12, the cannon aims there */

void TankCannonUpdate(Tank* self) {
    Matrix matrix;
    Vec4 snake;
    Vec4 at;
    Vec4 d;
    Angles way;
    u8 isSafe = 0;
    u8 fires = 0;
    u8 isNear = 0;

    if (gFrames % 4 == 0) {
        way = self->mCannonGoal;
    } else {
        f32 before;
        f32 after;
        s16 x, y, z;

        snake = self->mSnake;
        snake.y = self->mSnake.y - 400.0f;
        TransformSet(&self->mParts[0]->mMatrix);
        at.x = self->mParts[kTurret]->mModel->x20_.x;
        at.y = self->mParts[kTurret]->mModel->x20_.y;
        at.z = self->mParts[kTurret]->mModel->x20_.z;
        TransformMove(&at);
        TransformGet(&matrix);
        at = lbl_7F493220;
        TransformPoints(&at, &at, 1);
        d.x = (at.x - snake.x) / 4.0f;
        d.y = (at.y - snake.y) / 4.0f;
        d.z = (at.z - snake.z) / 4.0f;
        if (sqrtf(16.0f * (d.x * d.x) + 16.0f * (d.z * d.z)) <= 7500.0f) {
            isNear = 1;
            snake.x = (s32)SnakeActorPtr->mObject->mParts[12].mMatrix.mRow[3].x;
            snake.y = (s32)SnakeActorPtr->mObject->mParts[12].mMatrix.mRow[3].y + sSnakeHeight;
            snake.z = (s32)SnakeActorPtr->mObject->mParts[12].mMatrix.mRow[3].z;
            d.x = (at.x - snake.x) / 4.0f;
            d.y = (at.y - snake.y) / 4.0f;
            d.z = (at.z - snake.z) / 4.0f;
        }
        before = YawOf(d.x, d.z);
        d.x = 0.0f;
        d.y = 0.0f;
        d.z = self->mParts[kCannonEnd]->mModel->mMax.z - self->mParts[kCannonEnd]->mModel->mMin.z;
        TransformMove(&d);
        d = lbl_7F493220;
        TransformPoints(&d, &d, 1);
        d.x = at.x - d.x;
        d.y = at.y - d.y;
        d.z = at.z - d.z;
        after = YawOf(d.x, d.z);
        way.x = 0;
        way.y = -(after - before);
        way.z = 0;
        if (way.y < -0x800) {
            way.y += 0x1000;
        }
        if (way.y > 0x800) {
            way.y -= 0x1000;
        }
        TransformSet(&matrix);
        TransformTurn(&way);
        at.x = self->mParts[kCannon]->mModel->x20_.x;
        at.y = self->mParts[kCannon]->mModel->x20_.y;
        at.z = self->mParts[kCannon]->mModel->x20_.z;
        TransformMove(&at);
        at = lbl_7F493220;
        TransformPoints(&at, &at, 1);
        x = (s32)(at.x - snake.x) >> 2;
        y = (s32)(at.y - snake.y) >> 2;
        z = (s32)(at.z - snake.z) >> 2;
        before = YawOf(y, SqrtAbs(x * x + z * z));
        d.x = 0.0f;
        d.y = 0.0f;
        d.z = self->mParts[kCannonEnd]->mModel->mMax.z - self->mParts[kCannonEnd]->mModel->mMin.z;
        TransformMove(&d);
        d = lbl_7F493220;
        TransformPoints(&d, &d, 1);
        d.x = at.x - d.x;
        d.y = at.y - d.y;
        d.z = at.z - d.z;
        way.x = -(YawOf(d.y, SqrtAbs(d.x * d.x + d.z * d.z)) - before);
        TransformSet(&matrix);
        if (self->mState == 1 || self->mState == 3 || self->mState == 4 || self->mState == 5 || self->mState == 6 || (gGameStatus & 0x10)) {
            way.y = self->mTurns[kTurret].y;
            way.x = self->mTurns[kCannon].x;
        } else if (self->mMove == 11) {
            way.x = way.y = 0;
            self->mMove = 0;
            TankChooseGoal(self);
        } else if (way.x < kCannonUp || fn_80011520(way.y) < 0x239 && way.x > 0x39
                || fn_80011520(way.y) >= 0x239 && fn_80011520(way.y) < 0x5C7 && way.x > 0xE3 || fn_80011520(way.y) >= 0x5C7 && way.x > 0) {
            /* it can't be turned that far: up, or down where the tank itself is in the way */
            if (way.x <= 0) {
                way.x = MAX(way.x, kCannonUp);
            } else if (ABS(way.y) < 0x239) {
                if (way.x > 1) {
                    way.x = 0x39;
                    if (self->mMove == 0 || self->mMove == 5) {
                        fires = 1;
                    }
                }
            } else if (ABS(way.y) < 0x5C7) {
                way.x = MIN(way.x, 0xE3);
            } else if (way.x > -0x4B) {
                way.x = 0;
                if (self->mMove == 0 || self->mMove == 5) {
                    fires = 1;
                }
            }
            if (self->xd38_ != 0) {
                self->xd38_--;
            }
            if (self->mMove != 7 && self->mMove != 8 && self->mMove != 9 && self->mMove != 10 && self->mMove != 11 && self->xd38_ <= 0) {
                if (fires == 1 || self->mMove == 2 && self->mStillTime > 15) {
                    self->mMove = 5;
                } else if (self->mMove == 2 && self->mDistance >= self->mWakeDistance * 4 / 5) {
                    self->mMove = 2;
                } else if (self->mDistance >= self->mWakeDistance) {
                    self->mMove = 2;
                } else if (self->mMove == 5) {
                    self->mMove = 0;
                }
                TankChooseGoal(self);
                self->xd38_ = self->xd34_;
            }
            fires = 0;
        } else if (self->mState == 2 && fn_80011520(self->mTurns[kTurret].y - way.y) < 11
                && fn_80011520(self->mTurns[kCannon].x - way.x) < 11) {
            /* it points at him */
            if (self->xd38_ != 0) {
                self->xd38_--;
            }
            if (self->mMove != 7 && self->mMove != 8 && self->mMove != 9 && self->mMove != 10 && self->mMove != 11 && self->xd38_ <= 0) {
                if (self->mDistance < self->mWakeDistance >> 1) {
                    self->mMove = 3;
                } else if (self->mDistance >= self->mWakeDistance) {
                    self->mMove = 2;
                } else {
                    self->mMove = 0;
                }
                TankChooseGoal(self);
                self->xd38_ = self->xd34_;
            }
            if (fn_7F173A00(gSnakeControl, 0x4C52DA)) {
                isSafe = 1;
            }
            if (!isSafe && self->xe84_[2] <= 0 && self->mDistance > self->mShellRange && self->mDistance < self->mWakeDistance) {
                fires = 1;
                self->xe84_[2] = self->mShellPause;
                self->xe9c_[0] = 15;
            }
        }
        self->mCannonGoal = way;
    }
    if (self->mState != 7) {
        s32 step = 5;

        if (self->xd04_ == 1 && self->mDistance < self->mShellRange) {
            step = 3;
        }
        self->mTurns[kTurret].y = EaseStep(AngleNear(self->mTurns[kTurret].y, way.y), way.y, step);
        if (isNear == 1) {
            step *= 4.0f;
        }
        self->mTurns[kCannon].x = EaseStep(AngleNear(self->mTurns[kCannon].x, way.x), way.x, step);
    }
    while (self->mTurns[kTurret].y < -0x800) {
        self->mTurns[kTurret].y += 0x1000;
    }
    while (self->mTurns[kTurret].y > 0x800) {
        self->mTurns[kTurret].y -= 0x1000;
    }
    if (self->mTurns[kCannon].x < kCannonUp) {
        self->mTurns[kCannon].x = EaseStep(AngleNear(self->mTurns[kCannon].x, kCannonUp), kCannonUp, 5);
    }
    if (ABS(self->mTurns[kTurret].y) < 0x239) {
        if (self->mTurns[kCannon].x > 0x39) {
            self->mTurns[kCannon].x = EaseStep(AngleNear(self->mTurns[kCannon].x, 0x39), 0x39, 5);
        }
    } else if (ABS(self->mTurns[kTurret].y) < 0x5C7) {
        if (self->mTurns[kCannon].x > 0xE3) {
            self->mTurns[kCannon].x = EaseStep(AngleNear(self->mTurns[kCannon].x, 0xE3), 0xE3, 5);
        }
    } else if (self->mTurns[kCannon].x > 0) {
        self->mTurns[kCannon].x = EaseStep(AngleNear(self->mTurns[kCannon].x, 0), 0, 5);
    }
    TransformSet(&self->mParts[kCannonEnd]->mMatrix);
    at.x = 0.0f;
    at.y = 0.0f;
    at.z = self->mParts[kCannonEnd]->mModel->mMax.z - self->mParts[kCannonEnd]->mModel->mMin.z;
    TransformMove(&at);
    TransformGet(&matrix);
    if (fires == 1) {
        self->xdf0_++;
        SoundPlayVolume(&self->mControl.mPosition, 0x5F6, self->mVolume);
        NewTankShell(0x2D9737, &matrix, 1, NULL, self->xcbc_, self->mWakeDistance * 2, self->mShellSpeed, (s32*)&self->xde4_);
    } else if (!isSafe && (self->xeac_ > 0 || !(gGameStatus & 0x10) && self->mDistance > self->mShellRange)) {
        self->mUsesCannon = 1;
    } else {
        self->mUsesCannon = 0;
    }
}

#define GUNNER_IS_DONE(self) ((self)->mMan->mBody.mMotion->mLayers->mFlags & 4)

void TankGunUpdate(Tank* self) {
    Matrix matrix;
    Vec4 snake;
    Vec4 at;
    Vec4 d;
    Angles turn;
    Angles way;
    s32 slow;
    u8 fires = 0;
    s32 most;
    s32 hold;
    s16 side;

    slow = self->xd0c_ <= 1 ? 1 : 3;
    switch (gState->mDifficulty) {
    case 10:
    default:
        most = 660;
        break;
    case 20:
        most = 540;
        break;
    case 30:
        most = 420;
        break;
    case 40:
        most = 300;
        break;
    case 50:
        most = 180;
        break;
    }
    hold = self->xe68_;
    if (hold != 0) {
        self->xe68_ = hold - 1;
        self->mHideTime = 1;
        self->mAimedTime = 0;
    }
    if (self->xdf4_ == 3) {
        if (self->mLife < self->mBar.mFullLife) {
            self->mLife += 10;
        } else {
            self->mLife = self->mBar.mFullLife;
        }
        if (self->mStamina < self->mBar.mFullStamina) {
            self->mStamina += 10;
        } else {
            self->mStamina = self->mBar.mFullStamina;
        }
    }
    /* the gunner hides for two seconds when Snake has aimed at him long enough */
#define SNAKE_AIMS ((gState->mWeapon == 4 || gState->mWeapon == 18 || gState->mWeapon == 19 || gState->mWeapon == 3 \
        || gState->mWeapon == 1) && (gSnakeStatus & 1))
    if (self->mHideTime == 0) {
        if (SNAKE_AIMS) {
            self->mAimedTime--;
            if (self->mAimedTime == 0) {
                self->mHideTime = 120;
            }
        } else {
            self->mAimedTime = most;
        }
    } else if (!SNAKE_AIMS && hold <= 0) {
        if (self->mHideTime > 0) {
            self->mHideTime--;
        } else {
            self->mHideTime = 0;
            self->mAimedTime = most;
        }
    }
    if (gFrames % 4 != 0) {
        way = self->mGunGoal;
    } else {
        f32 before, after;

        snake = self->mSnake;
        TransformSet(&self->mParts[0]->mMatrix);
        at.x = self->mParts[kTurret]->mModel->x20_.x;
        at.y = self->mParts[kTurret]->mModel->x20_.y;
        at.z = self->mParts[kTurret]->mModel->x20_.z;
        TransformMove(&at);
        turn = self->mTurns[kTurret];
        TransformTurn(&turn);
        at.x = self->mParts[kHatch]->mModel->x20_.x;
        at.y = self->mParts[kHatch]->mModel->x20_.y;
        at.z = self->mParts[kHatch]->mModel->x20_.z;
        TransformMove(&at);
        TransformGet(&matrix);
        at = lbl_7F493220;
        TransformPoints(&at, &at, 1);
        before = YawOf((s16)((s32)(at.x - snake.x) >> 2), (s16)((s32)(at.z - snake.z) >> 2));
        d.x = 0.0f;
        d.y = 0.0f;
        d.z = self->mParts[kGun]->mModel->mMax.z - self->mParts[kGun]->mModel->mMin.z;
        TransformMove(&d);
        d = lbl_7F493220;
        TransformPoints(&d, &d, 1);
        d.x = at.x - d.x;
        d.y = at.y - d.y;
        d.z = at.z - d.z;
        after = YawOf(d.x, d.z);
        way.x = 0;
        way.y = -(after - before);
        way.z = 0;
        if (way.y < -0x800) {
            way.y += 0x1000;
        }
        if (way.y > 0x800) {
            way.y -= 0x1000;
        }
        if (way.y < -0x4AB) {
            way.y = 0x1000 - way.y;
        }
        TransformSet(&matrix);
        TransformTurn(&way);
        at.x = 0.0f;
        at.z = 0.0f;
        at.y = self->mParts[kGun]->mModel->x20_.y + self->mBody.mObject->mParts[self->x1ba4_].mModel->x20_.y;
        TransformMove(&at);
        at = lbl_7F493220;
        TransformPoints(&at, &at, 1);
        d.x = (s32)(at.x - snake.x) >> 2;
        d.y = (s32)(at.y - snake.y) >> 2;
        d.z = (s32)(at.z - snake.z) >> 2;
        before = YawOf(d.y, SqrtAbs(d.x * d.x + d.z * d.z));
        d.x = 0.0f;
        d.y = 0.0f;
        d.z = self->mParts[kGun]->mModel->mMax.z - self->mParts[kGun]->mModel->mMin.z;
        TransformMove(&d);
        d = lbl_7F493220;
        TransformPoints(&d, &d, 1);
        d.x = at.x - d.x;
        d.y = at.y - d.y;
        d.z = at.z - d.z;
        way.x = -(YawOf(d.y, SqrtAbs(d.x * d.x + d.z * d.z)) - before);
        if (self->mState == 1 || self->mState == 3 || self->mState == 4 || self->mState == 5 || self->mState == 6) {
            self->xe84_[0] = 0;
            way.y = self->mTurns[kHatch].y + self->mTurns[kGun].y;
            way.x = self->mTurns[kGun].x;
            if (self->mState == 1) {
                self->xec4_[1] = self->mGunRange / slow;
            } else if (self->mState == 4) {
                self->xd18_ = 1;
            }
        } else if (self->mMan != NULL && self->mMan->mBody.mMotion->mLayers->mNumber == 6) {
            way.y = self->mTurns[kHatch].y + self->mTurns[kGun].y;
            way.x = self->mTurns[kGun].x;
            if (GUNNER_IS_DONE(self)) {
                fn_7F042C94(&self->mMan->mBody, 0, 0, 0, 0, 40);
            }
        } else if (self->mAimedTime == 0 && self->mHideTime != 0) {
            /* the gunner goes in and shuts the hatch */
            self->xe84_[0] = 0;
            way.y = self->mTurns[kHatch].y + self->mTurns[kGun].y;
            way.x = self->mTurns[kGun].x;
            self->mTurns[kHatch].x = EaseStep(self->mTurns[kHatch].x, 0, 22);
            if (self->mTurns[kLid].x >= -0x58 && self->mTurns[kLid].x < -0x42) {
                SoundPlayVolume(&self->mControl.mPosition, 0x5FF, self->mVolume);
            }
            if (self->mMan != NULL) {
                if (self->mTurns[kLid].x == 0) {
                    ActorEnd(self->mMan);
                } else if (self->mMan->mBody.mMotion->mLayers->mNumber != 5) {
                    fn_7F042C94(&self->mMan->mBody, 0, 5, 0, 0, 40);
                }
            }
            if (self->mMove == 6) {
                self->mMove = 0;
            }
        } else if (self->mUsesCannon == 0
                && (self->mTurns[kLid].x != -0x71C || self->mMan == NULL || self->mMan->mBody.mMotion->mLayers->mNumber == 2)) {
            /* the hatch opens, then he comes out */
            if (self->mMove != 7 && self->mMove != 8 && self->mMove != 9 && self->mMove != 10 && self->mMove != 11) {
                self->mMove = 3;
            }
            self->xe84_[0] = 0;
            way.y = self->mTurns[kHatch].y + self->mTurns[kGun].y;
            way.x = self->mTurns[kGun].x;
            self->mTurns[kLid].x = EaseStep(self->mTurns[kLid].x, -0x71C, 22);
            if (self->mTurns[kLid].x >= -0x6DA && self->mTurns[kLid].x < -0x6C4) {
                SoundPlayVolume(&self->mControl.mPosition, 0x600, self->mVolume);
            }
            if (self->mMan == NULL && self->xd0c_ > 0 && self->xe68_ == 0) {
                if (self->x1c18_ <= 0) {
                    self->mMan = NewTankGunner(self);
                    fn_7F042C94(&self->mMan->mBody, 0, 2, 0, 0, 40);
                    self->x1c18_ = 0;
                    fn_7F22DA88(self->x1c14_, 0x40000000);
                } else {
                    self->x1c18_--;
                }
            }
        } else if (self->mUsesCannon == 0 && (self->xec4_[1] <= 0 || self->xe84_[1] > self->mGunPause * slow)) {
            /* he loads */
            if (self->xd38_ != 0) {
                self->xd38_--;
            }
            if (self->mMove != 7 && self->mMove != 8 && self->mMove != 9 && self->mMove != 10 && self->mMove != 11 && self->xd38_ <= 0) {
                self->mMove = 3;
                TankChooseGoal(self);
                self->xd38_ = self->xd34_;
            }
            self->xe84_[0] = 0;
            way.y = self->mTurns[kHatch].y + self->mTurns[kGun].y;
            way.x = self->mTurns[kGun].x;
            if (self->xec4_[1] <= 0) {
                self->xe84_[1] = 0;
                self->xec4_[1] = self->mGunRange / slow;
                fn_7F042C94(&self->mMan->mBody, 0, 6, 0, 0, 40);
            }
        } else if (self->mUsesCannon == 0
                && (way.x < kGunUp || (way.y < 0x239 || way.y > 0x5C7) && way.x > 0x71 || way.y >= 0x239 && way.y <= 0x5C7 && way.x > 0x11C
                    || way.y < -0x238 || way.y > 0x7FF)) {
            /* it can't be turned that far */
            if (self->xd38_ != 0) {
                self->xd38_--;
            }
            if (self->mMove != 7 && self->mMove != 8 && self->mMove != 9 && self->mMove != 10 && self->mMove != 11 && self->xd38_ <= 0) {
                if (self->xe84_[0] == 0) {
                    self->xe84_[0] = 1010;
                }
                if (self->xeb4_[2] > 0) {
                    self->mMove = 3;
                } else if (self->xe84_[0] > 710) {
                    self->mMove = 4;
                } else if (self->xe84_[0] > 210) {
                    self->mMove = 3;
                } else {
                    self->mMove = 1;
                }
                if ((gGameStatus & 0x10) && self->xec4_[1] > 0 && self->mMove != 1) {
                    self->mMove = 6;
                }
                TankChooseGoal(self);
                self->xd38_ = self->xd34_;
            }
            way.y = MAX(way.y, -0x238);
            way.y = MIN(way.y, 0x7FF);
            if (way.x <= 0) {
                way.x = MAX(way.x, kGunUp);
            } else if (way.y >= 0x239 && way.y <= 0x5C7) {
                way.x = MIN(way.x, 0x11C);
            } else {
                way.x = MIN(way.x, 0x71);
            }
            if (GUNNER_IS_DONE(self)) {
                fn_7F042C94(&self->mMan->mBody, 0, 0, 0, 0, 40);
            }
        } else if (self->mUsesCannon == 0 && self->mState == 2
                && fn_80011520(self->mTurns[kHatch].y + self->mTurns[kHatch].y - way.y) < slow * 0x31C
                && fn_80011520(self->mTurns[kGun].x - way.x) < slow * 0x155) {
            /* it points at Snake, nearly */
            if (self->xd38_ != 0) {
                self->xd38_--;
            }
            if (self->mMove != 7 && self->mMove != 8 && self->mMove != 9 && self->mMove != 10 && self->mMove != 11 && self->xd38_ <= 0
                    && self->xe84_[0] <= 0) {
                if (self->xeb4_[2] > 0) {
                    self->mMove = 3;
                } else if (self->mDistance < self->mWakeDistance >> 1) {
                    self->mMove = 3;
                } else if (self->mDistance >= self->mCameraDistance) {
                    self->mMove = 2;
                } else {
                    self->mMove = 1;
                }
                if ((gGameStatus & 0x10) && self->mMove != 1) {
                    self->mMove = 6;
                } else if (self->mMove == 1) {
                    self->xe84_[0] = 210;
                }
                TankChooseGoal(self);
                self->xd38_ = self->xd34_;
            }
            if (self->xe84_[1] <= 0 && self->mDistance < self->mCameraDistance) {
                fires = 1;
                self->xe84_[1] = self->mGunPause;
                self->xec4_[1]--;
                if (GUNNER_IS_DONE(self)) {
                    fn_7F042C94(&self->mMan->mBody, 0, 1, 0, 0, 40);
                }
            }
            if (GUNNER_IS_DONE(self)) {
                fn_7F042C94(&self->mMan->mBody, 0, 0, 0, 0, 40);
            }
        }
        self->mGunGoal = way;
    }
    if (self->mMan != NULL && self->mMan->mBody.mMotion->mLayers->mNumber == 6 && GUNNER_IS_DONE(self)) {
        fn_7F042C94(&self->mMan->mBody, 0, 0, 0, 0, 40);
    }
    /* the gun turns as far as it can, the hatch does the rest */
    side = MAX(way.y, -0xE3);
    side = MIN(side, 0xE3);
    way.y -= side;
    way.y = MAX(way.y, -0x155);
    way.y = MIN(way.y, 0x71C);
    self->mTurns[kHatch].y = EaseStep(self->mTurns[kHatch].y, way.y, 11 / slow);
    self->mTurns[kGun].y = EaseStep(AngleNear(self->mTurns[kGun].y, side), side, 23 / slow);
    self->mTurns[kGun].x = EaseStep(AngleNear(self->mTurns[kGun].x, way.x), way.x, 23 / slow);
    if (self->mTurns[kHatch].y < -0x155) {
        self->mTurns[kHatch].y = EaseStep(AngleNear(self->mTurns[kHatch].y, -0x155), -0x155, 11);
    }
    if (self->mTurns[kHatch].y > 0x71C) {
        self->mTurns[kHatch].y = EaseStep(AngleNear(self->mTurns[kHatch].y, 0x71C), 0x71C, 11);
    }
    if (self->mTurns[kGun].y < -0xE3) {
        self->mTurns[kGun].y = EaseStep(AngleNear(self->mTurns[kGun].y, -0xE3), -0xE3, 23);
    }
    if (self->mTurns[kGun].y > 0xE3) {
        self->mTurns[kGun].y = EaseStep(AngleNear(self->mTurns[kGun].y, 0xE3), 0xE3, 23);
    }
    if (self->mTurns[kGun].x < kGunUp) {
        self->mTurns[kGun].x = EaseStep(AngleNear(self->mTurns[kGun].x, kGunUp), kGunUp, 23);
    }
    if (self->mTurns[kHatch].y >= 0x239 && self->mTurns[kHatch].y <= 0x5C7) {
        if (self->mTurns[kGun].x > 0x11C) {
            self->mTurns[kGun].x = EaseStep(AngleNear(self->mTurns[kGun].x, 0x11C), 0x11C, 23);
        }
    } else if (self->mTurns[kGun].x > 0x71) {
        self->mTurns[kGun].x = EaseStep(AngleNear(self->mTurns[kGun].x, 0x71), 0x71, 23);
    }
    TransformSet(&self->mParts[kGunEnd]->mMatrix);
    turn.x = -0x400;
    turn.y = 0;
    turn.z = 0;
    TransformTurn(&turn);
    TransformGet(&matrix);
    if (fn_7F173A00(gSnakeControl, 0xBA2577)) {
        if (gSnakePosition.y < -10.0f && (gSnakeStatus & 0x400)) {
            gSnakeStatus &= ~0x400LL;
        }
        if (gSnakeStatus & 2) {
            fires = 0;
        }
    }
    if (self->x1c1c_ > 0) {
        self->x1c1c_--;
        fires = 0;
    } else {
        self->x1c1c_ = 0;
    }
    if (!fires) {
        self->xdf8_++;
    } else {
        Vec4* place = &matrix.mRow[3];
        s32 level = fn_80052050(VolumeByDistance(place, 2, 95, 6000, 48000));

        if (self->xe7c_ == 0) {
            self->xe7c_ = fn_80050158(fn_8004F994(0x5FE, 0, NULL, 0, 0), 0, place, 1, 0, 0);
        }
        fn_800510DC(self->xe7c_, place);
        fn_800506B8(self->xe7c_, level, 2);
        self->xdf8_ = 0;
        fn_7F27727C(&matrix, 0x123, 1, 40, self->mGunAngle, self->mCameraDistance, self->mGunSpeed, 63);
    }
    if (self->xdf8_ > 8 && self->xe7c_ != 0) {
        fn_80051688(self->xe7c_, 7, 0, 0);
        self->xe7c_ = 0;
    }
}

void TankRecoil(Tank* self) {
    Vec4 at;
    Angles way;
    s16 pitch, roll;
    s32 back;
    s32 left, part;
    s32 yaw;

    if (self->xe9c_[0] > 0) {
        if (self->xe9c_[0] >= 15) {
            /* three points that nobody looks at any more */
            TransformMake(&self->mControl.mPosition, &self->mControl.mTurn);
            at = lbl_7F493220;
            at.y = self->mBoxes[0][1].y;
            at.z = self->mBoxes[0][0].z >> 1;
            TransformPoints(&at, &at, 1);
            at = lbl_7F493220;
            at.y = self->mBoxes[0][1].y;
            at.z = self->mBoxes[0][1].z >> 1;
            TransformPoints(&at, &at, 1);
            at = lbl_7F493220;
            at.x = self->mParts[1]->mModel->x20_.x;
            at.y = self->mParts[1]->mModel->x20_.y + (self->mBoxes[4][1].y - self->mBoxes[4][0].y);
            at.z = self->mParts[1]->mModel->x20_.z;
            TransformPoints(&at, &at, 1);
        }
        part = 5;
        left = self->xe9c_[0] - 10;
        if (left >= 0) {
            left = 5 - left;
        } else {
            left = self->xe9c_[0];
            part = 10;
        }
        back = left * 34 / part;
        MemClear(&way, sizeof(way));
        way.x = back;
        TransformMake(&lbl_7F493220, &way);
        TransformTurn(&self->mTurns[kTurret]);
        at = lbl_7F493220;
        at.z = 100.0f;
        TransformPoints(&at, &at, 1);
        pitch = YawOf(at.y, SqrtAbs(at.x * at.x + at.z * at.z));
        roll = back - fn_80011520(pitch);
        yaw = self->mTurns[kTurret].y;
        while (yaw < 0) {
            yaw += 0x1000;
        }
        while (yaw > 0x1000) {
            yaw -= 0x1000;
        }
        if (yaw > 0x800) {
            roll = -roll;
        }
        self->mLean.x += pitch;
        self->mLean.z += roll;
    }
}

/* By the area that Snake or the tank is in: one of the stage's patrols, and on it the first point away from where the tank is. */
static void TankChooseGoal(Tank* self) {
    s32 i;
    Patrol* patrol;
    PatrolPoint* point;
    s32 area = 0;
    s32 way, far;
    f32 x, y, z;
    f32 near = 3000.0f;

    if (fn_7F173A00(gSnakeControl, 0x5665A3)) {
        area = 0x5665A3;
    } else if (fn_7F173A00(gSnakeControl, 0x5665A4)) {
        area = 0x5665A4;
    } else if (fn_7F173A00(gSnakeControl, 0x5665A5)) {
        area = 0x5665A5;
    } else if (fn_7F173A00(gSnakeControl, 0x5665A6)) {
        area = 0x5665A6;
    }
    if (area == 0 && self->xd0c_ <= 1 && self->mUsesCannon == 0) {
        if (fn_7F173A00(&self->mControl, 0x5665A0)) {
            area = 0x5665A0;
        } else if (fn_7F173A00(&self->mControl, 0x5665A1)) {
            area = 0x5665A1;
        } else if (fn_7F173A00(&self->mControl, 0x5665A1)) {        /* the game's mistake: never 0x5665A2 */
            area = 0x5665A2;
        }
    }
    if (area != 0) {
        fn_7F039A44();
        fn_7F039A44();
        if (area == 0x5665A0) {
            self->mMove = 11;
        } else if (area == 0x5665A1) {
            self->mMove = 12;
        } else if (area == 0x5665A2) {
            self->mMove = 13;
        } else if (area == 0x5665A3) {
            self->mMove = 9;
        } else if (area == 0x5665A4) {
            self->mMove = 12;
        } else if (area == 0x5665A5) {
            self->mMove = 13;
        } else if (area == 0x5665A6) {
            self->mMove = 13;
        }
        patrol = &fn_7F039A44()->mWays->mPatrols[self->mMove - 8];
        if (fn_7F173A00(gSnakeControl, 0xBA2577)) {
            way = rand() % 3;
            patrol = fn_7F039A44()->mWays->mPatrols;
            switch (way) {
            case 0:
                self->mMove = 8;
                break;
            case 1:
                self->mMove = 9;
                patrol += 1;
                break;
            case 2:
                self->mMove = 10;
                patrol += 2;
                break;
            }
        }
        x = (self->mControl.mPosition.x - patrol->mPoints->x) / 4.0f;
        y = (self->mControl.mPosition.y - patrol->mPoints->y) / 4.0f;
        z = (self->mControl.mPosition.z - patrol->mPoints->z) / 4.0f;
        far = 4.0f * SqrtAbs(x * x + y * y + z * z) - 2000.0f;
        point = &patrol->mPoints[1];
        for (i = 1; i < patrol->mCount; i++, point++) {
            x = (patrol->mPoints->x - point->x) / 4.0f;
            y = (patrol->mPoints->y - point->y) / 4.0f;
            z = (patrol->mPoints->z - point->z) / 4.0f;
            if (4.0f * SqrtAbs(x * x + y * y + z * z) >= far) {
                break;
            }
            if (point->x - near <= self->mControl.mPosition.x && point->x + near >= self->mControl.mPosition.x
                    && point->z - near <= self->mControl.mPosition.z && point->z + near >= self->mControl.mPosition.z) {
                break;
            }
        }
        i--;
        self->mGoal[0] = patrol->mPoints[i].x;
        self->mGoal[1] = patrol->mPoints[i].y;
        self->mGoal[2] = patrol->mPoints[i].z;
    }
}

Maps* fn_7F039A44(void) {
    return gMaps;
}
