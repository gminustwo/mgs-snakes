#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Pad.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/AimTarget.h"
#include "Game/CameraWork.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Jeep.h"
#include "Game/JeepSnake.h"
#include "Game/PadVibration.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/TurnMatrix.h"
#include "Sound/Playing.h"

/* Snake behind the gun in the jeep chase: turns it, shoots, is hit. Game/JeepGarageGun.c is an earlier form of it. */

enum {                              /* mCommand */
    kGunShoots = 1,
    kGunLeft = 2,                   /* a guess which is which */
    kGunRight = 4,
    kGunJolts = 8,                  /* the road says so (a guess) */
    kGunHeats = 0x10                /* nobody asks for it */
};

enum {                              /* his motions */
    kGunStands = 0,
    kGunIsHit = 1,
    kGunTurnsOneWay = 2,
    kGunTurnsOther = 3,
    kGunDies = 4,
    kGunIsDead = 5,
    kGunIsJolted = 8
};

enum { kPartHead = 12 };

#define PI 3.1415927f

static s16 sMotions[] = {0, 1, 2, 3, 4, 5, 6, 7, 8};
static Angles sMuzzleTurn = {0xC00, 0, 0, 0};
static Vec4 sMuzzle = {0.0f, -395.0f, 52.5f, 1.0f};
static Vec4 sCase = {20.0f, 130.0f, 130.0f, 1.0f};
static u8 sShakes[] = {1, 2, 5, 3, 1, 2, 0, 0};
Vec4 lbl_7F47836C = {0.0f, 0.0f, 0.0f, 1.0f};   /* the gun as the camera sees it (a guess): its place, */
Angles lbl_7F47837C = {0, 0, 0, 1};             /* x: its pitch, */
Matrix lbl_7F478384 = {0};                      /* its matrix */
static Angles sLimits = {0x200, -1, 0, 0};
static Vec4 sGunAt = {5.0f, 1362.0f, -1100.0f, 1.0f};
static Vec4 sSnakeAt = {180.0f, -1308.0f, -710.0f, 0.0f};       /* from there */

static s32 sShakeTime;
s16 lbl_805596C0, lbl_805596C2;     /* how his body leans when he is hit, now and before (a guess) */


void* NewTremble(s32 frames, u64 status);      /* the picture trembles so long, while Snake has one of these (a guess) */

static void GunHeats(JeepSnake* self);
static void GunRun(JeepSnake* self);
static void GunStand(JeepSnake* self, s32 time);
static void GunHurt(JeepSnake* self, s32 time);
static void GunJolt(JeepSnake* self, s32 time);
static void GunDie(JeepSnake* self, s32 time);
static void GunDead(JeepSnake* self, s32 time);
static void GunSet(JeepSnake* self, JeepSnakeFunc act);
static void GunMotion(JeepSnake* self, s32 motion, s32 frames);

s32 fn_7F0B8128(Body* gun, Angles* turn, Angles* aim) {
    s16 beside;
    AimTarget* target;
    s32 away;
    s32 up;
    Vec4 way;
    s32 pitch = 0;
    s32 isAimed = 0;
    Angles look = {0, 0, 0, 0};

    look.y = turn->y;
    target = AimTargetNext(&gun->mObject->mMatrix.mRow[3], &look, &sLimits, NULL, 0, 0);
    if (target != NULL) {
        VecSubtract(&target->mMatrix->mRow[3], &gun->mObject->mMatrix.mRow[3], &way);
        up = -YawOf((s32)way.y, (s32)SqrtAbs(way.x * way.x + way.z * way.z));
        way.y = 0.0f;
        away = VecYaw(&way);
        beside = (look.y - (s16)away < 0 ? -(look.y - (s16)away) : look.y - (s16)away) & 0xFFF;
        pitch = 100;
        if (up < 100) {
            pitch = up;
        }
    }
    gJeepChase.x64_ = 0;
    if (target != NULL && beside < 0x180) {
        aim->x = FirstPersonFlag[0] == 0 ? EaseBy16(aim->x, pitch) : aim->x;
        if (target != NULL && beside < 0x80) {
            gJeepChase.x64_ = 1;
        }
        isAimed = 1;
    } else {
        aim->x = FirstPersonFlag[0] == 0 ? EaseBy16(aim->x, 0) : aim->x;
    }
    return isAimed;
}

#define STICK(to)               \
    if (*to >= 0x80) {          \
        *to -= 0xC0;            \
        if (*to < 0) {          \
            *to = 0;            \
        }                       \
    } else {                    \
        *to -= 0x40;            \
        if (*to > 0) {          \
            *to = 0;            \
        }                       \
    }

void fn_7F0B82DC(s32 off, s32* buttons, s32* x, s32* y) {
    if (!off) {
        *buttons = gPads[0].mButtons;
        *x = gPads[0].mLeftX;
        *y = gPads[0].mLeftY;
        STICK(x)
        STICK(y)
        *x = *x * 128 / 64;
        *y = *y * 128 / 64;
        if (*x == 0 && *y == 0) {
            if (*buttons & kPadLeft) {
                *x = -0x80;
            }
            if (*buttons & kPadRight) {
                *x = 0x7F;
            }
            if (*buttons & kPadUp) {
                *y = -0x80;
            }
            if (*buttons & kPadDown) {
                *y = 0x7F;
            }
        }
    } else {
        *x = *y = *buttons = 0;
    }
}

/* Turns the gun as the pad says, and puts Snake behind it. */
static void GunThink(JeepSnake* self) {
    Matrix turned, matrix;
    Vec4 at = sGunAt;
    s32 buttons;
    s32 x = 0;
    s32 y = 0;
    Vec4 scale = {0.5f, 0.5f, 0.5f, 1.0f};
    Vec4 snake, gun, step;
    Angles turn;
    s32 isFirst;

    self->mCommand = 0;
    fn_7F0B82DC(self->mIsDead, &buttons, &x, &y);
    isFirst = FirstPersonFlag[0];
    if (gJeepChase.mSnake & 0xFFFF0000) {
        if (gJeepChase.mSnake & 0x10000) {
            self->mAim.y = 0;
        } else if (gJeepChase.mSnake & 0x20000) {
            self->mAim.y = 0x800;
            self->mYawTo = 0x800;
        } else if (gJeepChase.mSnake & 0x40000) {
            s32 yaw = (self->mAim.y - 0x400) & 0xFFF;

            if (yaw > 100 && yaw < 0x800) {
                buttons |= kPadLeft;
                x = -0x80;
            } else if (yaw >= 0x800 && yaw < 4000) {
                buttons |= kPadRight;
                x = 0x80;
            }
            buttons |= kPadSquare;
        }
    }
    self->mTurn.y = self->mAim.y + self->mJeep->mRotation.y;
    self->mTurn.y &= 0xFFF;
    TransformMake(&at, &self->mAim);
    MatrixOfAngles(&self->mAim, &turned);
    turned.mRow[3].x = at.x;
    turned.mRow[3].y = at.y;
    turned.mRow[3].z = at.z;
    PSMTX44Concat(&turned, self->mJeepMatrix, &self->mGunMatrix);
    TransformScale(&scale);
    fn_7F0427FC(&self->mGun);
    self->mGun.mObject->mMatrix = self->mGunMatrix;
    if (self->mIsHurt && !self->mIsDead) {
        x = y = 0;
    }
    self->mYawTo -= x * 15 / 128;
    if (FirstPersonFlag[0] == 1) {
        if (!(gState->mFlags & 0x40)) {
            y = -y;
        }
        self->mPitchTo -= y * 15 / 128;
        if (self->mPitchTo > 140) {
            self->mPitchTo = 140;
        } else if (self->mPitchTo < -110) {
            self->mPitchTo = -110;
        }
    } else {
        self->mPitchTo = 0;
    }
    if (x < 0) {
        self->mCommand |= kGunLeft;
    } else if (x > 0) {
        self->mCommand |= kGunRight;
    }
    if (self->mIsHurt && !self->mIsDead) {
        self->mAim.y = EaseBy2(self->mAim.y, self->mYawTo);
        self->mAim.x = EaseBy2(self->mAim.x, self->mPitchTo);
    } else {
        self->mAim.y = EaseBy4(self->mAim.y, self->mYawTo);
        self->mAim.x = EaseBy8(self->mAim.x, self->mPitchTo);
    }
    if (self->mShotWait != 0) {
        self->mShotWait--;
    }
    if (buttons & kPadSquare) {
        if (JeepStep(0)->z != 0) {
            GunHeats(self);
        } else {
            self->mHeat = 0;
        }
        if (self->mShotWait == 0) {
            self->mCommand |= kGunShoots;
            self->mShotWait = 6;
        }
    } else {
        self->mHeat -= 5;
        self->mHeat = self->mHeat < 0 ? 0 : self->mHeat;
    }
    self->mTrigger = buttons & kPadSquare;
    lbl_7F47836C.x = self->mGunMatrix.mRow[3].x;
    lbl_7F47836C.y = self->mGunMatrix.mRow[3].y;
    lbl_7F47836C.z = self->mGunMatrix.mRow[3].z;
    lbl_7F47837C.x = self->mAim.x;
    lbl_7F478384 = self->mGunMatrix;
    lbl_805596C0 = lbl_805596C2 = 0;
    if (!isFirst) {
        self->mControl.mRotation = self->mTurn;
    } else {
        self->mControl.mRotation.y = self->mTurn.y;
        if (self->mIsHurt && !self->mIsDead) {
            Matrix* head = &gJeepChase.mSnakeBody->mObject->mParts[kPartHead].mMatrix;
            f32 lean = Atan2F(head->mRow[2].y, head->mRow[1].y);

            lbl_805596C2 = lbl_805596C0;
            lbl_805596C0 = 4096.0f / (2.0f * PI) * lean;
        }
    }
    gun = sGunAt;
    ShortsToFloats(&self->mStepAt.x, &step.x);
    turn = gSnakeControl->mRotation;
    turn.y -= self->mJeep->mRotation.y;
    TransformMake(&lbl_7F493220, &turn);
    VecAdd(&sSnakeAt, &step, &snake);
    TransformDirections(&snake, &snake, 1);
    VecAdd(&snake, &gun, &snake);
    TransformMake(&snake, &turn);
    TransformGet(&matrix);
    PSMTX44Concat(&matrix, self->mJeepMatrix, &self->mBody.mObject->mMatrix);
    TransformSet(&self->mBody.mObject->mMatrix);
    fn_7F091A64(&self->mBody.mObject->mMatrix.mRow[3], &gSnakeControl->mPosition);
    fn_7F0B8128(&self->mGun, &self->mTurn, &self->mAim);
    if (gJeepChase.mSnake & 2) {
        self->mCommand |= kGunJolts;
    }
}

void JeepSnakeHide(s32 hides) {
    if (gJeepChase.mSnakeHides != NULL) {
        *gJeepChase.mSnakeHides = hides;
    }
}

void fn_7F0B8A24(void* snake) {
    JeepSnake* self = snake;

    GunThink(self);
    gJeepChase.mSnake &= 0xFFFF0000;
    GunRun(self);
}

s32 JeepSnakeIsThere(void) {
    return gJeepChase.x118_;
}

Vec4* JeepSnakeScale(void) {
    return &gJeepChase.mSnakeScale;
}

Matrix* JeepSnakeMatrix(void) {
    return &gJeepChase.mSnakeMatrix;
}

Angles* JeepRoadStep(void) {
    return &gJeepChase.mStepBefore;
}

s32 fn_7F0B8AAC(void) {
    if (*gJeepChase.x168_ && *gJeepChase.mSnakeIsDead) {
        return 1;
    }
    return 0;
}

void fn_7F0B8AE4(Target* target, s32* hides, s32* isHurt, s32* isDead, f32 scale) {
    gJeepChase.mSnakeTarget = target;
    gJeepChase.mSnakeHides = hides;
    gJeepChase.x168_ = isHurt;
    gJeepChase.mSnakeIsDead = isDead;
    gJeepChase.mSnakeScale.x = scale;
    gJeepChase.mSnakeScale.y = scale;
    gJeepChase.mSnakeScale.z = scale;
    gJeepChase.mSnakeScale.w = 1.0f;
    gJeepChase.x118_ = 1;
}

void fn_7F0B8B20(void) {
    gJeepChase.mSnakeHides = NULL;
    gJeepChase.mSnakeTarget = NULL;
    gJeepChase.x118_ = 0;
}

/* 1: he was hit */
static s32 GunWasHit(JeepSnake* self) {
    if (SnakeStatus(0x200, 0)) {
        self->mHitAt = 0;
        GunSet(self, GunHurt);
        NewPadVibration(lbl_7F485D74, 1 | kAdds);
        NewPadVibration(lbl_7F485D78, 2 | kAdds);
        return 1;
    }
    return 0;
}

static s32 GunNext(JeepSnake* self) {
    if (GunWasHit(self)) {
        self->mTarget.mFlags &= ~0x11;
        self->mSafeTime += 8;
        self->mYawTo += RandomSigned(0x200);
        return 1;
    }
    if (self->mSafeTime != 0) {
        return 0;
    }
    if (self->mCommand & kGunJolts) {
        GunSet(self, GunJolt);
        NewPadVibration(lbl_7F485D74, 1 | kAdds);
        NewPadVibration(lbl_7F485D78, 2 | kAdds);
        self->mYawTo += RandomSigned(0x100);
        return 1;
    }
    return 0;
}

static void GunFire(JeepSnake* self) {
    Matrix flash, shot;
    Angles spread = {0, 0, 0, 0};
    s32 volume;

    MatrixOfAngles(&sMuzzleTurn, &flash);
    PSMTX44Concat(&flash, &self->mGunMatrix, &flash);
    shot = flash;
    SoundPlayAt(0x2D, &flash.mRow[3], 1);
    fn_7F260B40(&flash);
    TransformSet(&flash);
    TransformPoints(&sCase, &flash.mRow[3], 1);
    fn_7F26E954(&flash, 1);
    volume = SoundVolumeAt(&flash.mRow[3], 0) * 3;
    fn_800511A4(SoundStartWith(0x65, volume > 63 ? 63 : volume, &flash.mRow[3], 0, 0x800), 15);
    TransformSet(&shot);
    spread.x = 7.0f * (11.0f * gViewShift[0].x);
    spread.y = 7.0f * (11.0f * gViewShift[0].y);
    TransformTurn(&spread);
    TransformPoints(&sMuzzle, &shot.mRow[3], 1);
    fn_7F27727C(&shot, 3, 2, 25, 5, 20000, 1000, 3);
}

static void GunHeats(JeepSnake* self) {
    if (self->mAct != GunHurt && self->mAct != GunJolt && self->mAct != GunDie && self->mAct != GunDead) {
        s32 frames = self->mHeat / 15 > 1 ? self->mHeat / 15 : 1;

        if (gFrames % frames == 0) {
            NewTremble(frames, 1);
        }
        self->mHeat++;
        self->mHeat = self->mHeat < 120 ? self->mHeat : 120;
    } else {
        self->mHeat = 0;
    }
}

static void GunStand(JeepSnake* self, s32 time) {
    s32 command = self->mCommand;

    if (GunNext(self)) {
        return;
    }
    if (command & kGunShoots) {
        GunFire(self);
    }
    if (command & kGunHeats) {
        GunHeats(self);
    }
    if (time == 0) {
        GunMotion(self, kGunStands, 40);
        sShakeTime = 6;
    }
    sShakeTime = sShakeTime > 0 ? sShakeTime - 1 : 0;
    if (sShakeTime == 0 && self->mTrigger) {
        NewPadVibration(sShakes, 1 | kAdds);
        sShakeTime = 11;
    }
    if (command & kGunLeft) {
        GunMotion(self, kGunTurnsOneWay, 40);
    } else if (command & kGunRight) {
        GunMotion(self, kGunTurnsOther, 40);
    } else {
        GunMotion(self, kGunStands, 40);
    }
}

#define MOTION_ENDED(self) ((self)->mBody.mMotion->mLayers->mFlags & 4)

static void GunHurt(JeepSnake* self, s32 time) {
    self->mSafeTime += 2;
    if (time == 0) {
        self->mIsHurt = 1;
        GunMotion(self, kGunIsHit, 40);
        gJeepChase.mSnake |= 1;
        if (gState->mLife > 0) {
            SoundPlayVolume(&self->mControl.mPosition, 0x794, 63);
        }
    }
    if (MOTION_ENDED(self)) {
        if (!self->mIsDead) {
            GunSet(self, GunStand);
            GunMotion(self, kGunStands, 40);
            self->mIsHurt = 0;
            self->mSafeTime += 120;
        } else {
            GunSet(self, GunDie);
        }
    }
}

static void GunJolt(JeepSnake* self, s32 time) {
    self->mSafeTime += 2;
    if (GunWasHit(self)) {
        self->mTarget.mFlags &= ~0x11;
        self->mSafeTime += 8;
        self->mYawTo += RandomSigned(0x200);
    }
    if (time == 0) {
        GunMotion(self, kGunIsJolted, 40);
        SoundPlayVolume(&self->mControl.mPosition, 0x794, 63);
    }
    if (time > 40) {
        GunSet(self, GunStand);
        GunMotion(self, kGunStands, 40);
    }
}

static void GunDie(JeepSnake* self, s32 time) {
    if (time == 0) {
        GunMotion(self, kGunDies, 40);
    }
    if (time == 122) {
        SoundPlayVolume(&self->mControl.mPosition, 0x33, 63);
    }
    if (MOTION_ENDED(self)) {
        gPlayStopWait = 1;
        GunSet(self, GunDead);
    }
}

static void GunDead(JeepSnake* self, s32 time) {
    if (time == 0) {
        GunMotion(self, kGunIsDead, 40);
    }
}

static void GunRun(JeepSnake* self) {
    JeepSnakeFunc act;
    s32 time;

    self->mTarget.mFlags &= ~0x11;
    act = self->mAct;
    time = self->mActTime++;
    if (act == NULL) {
        act = self->mAct = GunStand;
        GunMotion(self, kGunStands, 40);
    }
    act(self, time);
    if (gGameStatus & 0x78000000) {
        self->mTarget.mFlags &= ~0x11;
    }
}

s32 JeepSnakeCanBeHit(void) {
    s32 can = 0;

    if (gJeepChase.x118_ && gJeepChase.mSnakeTarget->mFlags & 0x11 && !gJeepChase.x164_) {
        can = 1;
    }
    return can;
}

static void GunSet(JeepSnake* self, JeepSnakeFunc act) {
    self->mAct = act;
    self->mActTime = 0;
    self->mControl.mTurn.x = self->mControl.mTurn.z = 0;
}

static void GunMotion(JeepSnake* self, s32 motion, s32 frames) {
    if (self->mMotion != motion) {
        self->mMotion = motion;
        fn_7F042C94(&self->mBody, 0, sMotions[motion], 0, 0, frames);
        self->mStepAt = gNoAngles;
    }
}
