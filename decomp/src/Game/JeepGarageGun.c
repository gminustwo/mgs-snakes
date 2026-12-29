#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/AimTarget.h"
#include "Game/CameraWork.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/JeepGarage.h"
#include "Game/PadVibration.h"
#include "Game/SoundPlace.h"
#include "Game/SquadMembers.h"
#include "Game/Status.h"
#include "Game/TurnMatrix.h"

/* Snake behind the gun of the jeep in the garage: turns it, shoots, is hit. An earlier form of Game/JeepSnake.c. */

struct GarageGun;
typedef void (*GunFunc)(struct GarageGun* self, s32 time);

enum {                              /* its motions */
    kGunStands = 0,
    kGunIsHit = 1,
    kGunTurnsOneWay = 2,
    kGunTurnsOther = 3,
    kGunDies = 4,
    kGunIsDead = 5
};

enum {                              /* mCommand */
    kGunShoots = 1,
    kGunLeft = 2,                   /* a guess which is which */
    kGunRight = 4,
    kGunJolts = 8                   /* nobody asks for it here */
};

typedef struct GarageGun {
    Actor mActor;                   /* 0x000 */
    Control* mJeep;                 /* 0x030 */
    Matrix* mJeepMatrix;            /* 0x034 */
    u8 x38_[8];
    Control mControl;               /* 0x040 */
    u8 x120_[0xB0];
    Body mBody;                     /* 0x1D0  Snake's */
    u8 x1fc_[0x198];
    Lighting mLight;                /* 0x394 */
    Angles mStepAt;                 /* 0x414  how far the motion has moved him, whole millimeters */
    Body mGun;                      /* 0x41C */
    Angles mTurn;                   /* 0x448  y: the gun's direction in the world */
    Angles mAim;                    /* 0x450  and seen from the jeep */
    u8 x458_[8];
    Matrix mGunMatrix;              /* 0x460 */
    s32 mShotWait;                  /* 0x4A0  frames until the next one */
    s32 mYawTo;                     /* 0x4A4  where mAim goes */
    s32 mPitchTo;                   /* 0x4A8 */
    u8 x4ac_[4];
    Target mTarget;                 /* 0x4B0  only its flags are set here */
    u8 x570_[0x24];
    GunFunc mAct;                   /* 0x594 */
    s32 x598_;
    s32 mActTime;                   /* 0x59C */
    s32 x5a0_;
    s32 mMotion;                    /* 0x5A4 */
    s32 mCommand;                   /* 0x5A8  bits, for this frame */
    u8 x5ac_[0xC];
    s32 mLife;                      /* 0x5B8  at the start */
    s32 mIsHurt;                    /* 0x5BC  he can't do anything */
    s32 mSafeTime;                  /* 0x5C0  frames in which nothing hits him */
    s32 mIsHidden;                  /* 0x5C4 */
    s32 x5c8_;
    s32 mIsDead;                    /* 0x5CC */
    u8 x5d0_[4];
    Vec4 mJeepPlace;                /* 0x5D4 */
    s32 x5e4_;                      /* 0x5E4  0 when he is hit */
    u8 x5e8_[8];
} GarageGun;
CHECK_SIZEOF(GarageGun, 0x5F0);
CHECK_OFFSETOF(GarageGun, mLight, 0x394);
CHECK_OFFSETOF(GarageGun, mGun, 0x41C);
CHECK_OFFSETOF(GarageGun, mGunMatrix, 0x460);
CHECK_OFFSETOF(GarageGun, mTarget, 0x4B0);
CHECK_OFFSETOF(GarageGun, mAct, 0x594);
CHECK_OFFSETOF(GarageGun, mLife, 0x5B8);
CHECK_OFFSETOF(GarageGun, mJeepPlace, 0x5D4);

enum { kPartHead = 12, kStatusShown = 0x78000000 };     /* the second one a guess: the game shows something and he is to live */

static s16 sMotions[] = {0, 1, 2, 3, 4, 5, 6};
static Angles sMuzzleTurn = {0xC00, 0, 0, 0};
static Vec4 sMuzzle = {0.0f, -395.0f, 52.5f, 1.0f};
static Vec4 sCase = {20.0f, 130.0f, 130.0f, 1.0f};
static Vec4 sGunAt = {5.0f, 1362.0f, -1100.0f, 1.0f};
static Vec4 sSnakeAt = {180.0f, -1308.0f, -710.0f, 0.0f};       /* from there */

/* Game/JeepSnake.h has it without the last argument, which it does not read: */
s32 fn_7F0B8128(Body* gun, Angles* turn, Angles* aim, s32 map);         /* helps with aiming up and down; 1: at somebody */


static void GunThink(GarageGun* self);
static void GunRun(GarageGun* self);
static void GunNothing(GarageGun* self, s32 r4, s32 r5);
static void GunStand(GarageGun* self, s32 time);
static void GunHurt(GarageGun* self, s32 time);
static void GunDie(GarageGun* self, s32 time);
static void GunDead(GarageGun* self, s32 time);
static void GunSet(GarageGun* self, GunFunc act);
static void GunMotion(GarageGun* self, s32 motion, s32 frames);

#define PI 3.1415927f

/* Turns the gun as the pad says, and puts Snake behind it. */
static void GunThink(GarageGun* self) {
    Matrix turned, matrix;
    Vec4 at = sGunAt;
    Vec4 snake, gun, step;
    Angles turn;
    s32 buttons;
    s32 x = 0;
    s32 y = 0;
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
                buttons |= 0x8000;
                x = -0x80;
            } else if (yaw >= 0x800 && yaw < 4000) {
                buttons |= 0x2000;
                x = 0x80;
            }
            buttons |= 0x80;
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
        } else if (self->mPitchTo < -200) {
            self->mPitchTo = -200;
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
    if ((buttons & 0x80) && self->mShotWait == 0) {
        self->mCommand |= kGunShoots;
        self->mShotWait = 6;
    }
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
    ShortsToFloats((s16*)&self->mStepAt, (f32*)&step);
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
    fn_7F0B8128(&self->mGun, &self->mTurn, &self->mAim, self->mControl.mMap);
    if (gJeepChase.mSnake & 2) {
        self->mCommand |= kGunJolts;
    }
}

static void GunFrame(GarageGun* self) {
    GunThink(self);
    GunRun(self);
}

static void GunNothing(GarageGun* self, s32 r4, s32 r5) {
}

/* 1: he was hit */
static s32 GunWasHit(GarageGun* self) {
    if (SnakeStatus(0x200, 0)) {
        self->x5e4_ = 0;
        GunSet(self, GunHurt);
        NewPadVibration(lbl_7F485D74, 1 | kAdds);
        NewPadVibration(lbl_7F485D78, 2 | kAdds);
        return 1;
    }
    return 0;
}

static s32 GunNext(GarageGun* self) {
    if (GunWasHit(self)) {
        self->mTarget.mFlags &= ~0x11;
        self->mSafeTime = 8;
        self->mYawTo += RandomSigned(0x200);
        return 1;
    }
    return self->mSafeTime != 0 ? 0 : 0;        /* the game does test it */
}

static void GunFire(GarageGun* self) {
    Matrix flash, shot;

    MatrixOfAngles(&sMuzzleTurn, &flash);
    PSMTX44Concat(&flash, &self->mGunMatrix, &flash);
    shot = flash;
    if (SnakeStatus(0x83, 0)) {
        SoundStartWith(0x2D, 63, NULL, 0, 0);
    } else {
        SoundPlayAt(0x2D, &flash.mRow[3], 1);
    }
    fn_7F260B40(&flash);
    TransformSet(&flash);
    TransformPoints(&sCase, &flash.mRow[3], 1);
    fn_7F26E954(&flash, 1);
    TransformSet(&shot);
    TransformPoints(&sMuzzle, &shot.mRow[3], 1);
    fn_7F27727C(&shot, 3, 2, 25, 5, 20000, 1000, 3);
}

static void GunStand(GarageGun* self, s32 time) {
    s32 command = self->mCommand;

    if (GunNext(self)) {
        return;
    }
    if (command & kGunShoots) {
        GunFire(self);
    }
    if (time == 0) {
        GunMotion(self, kGunStands, 40);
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

static void GunHurt(GarageGun* self, s32 time) {
    self->mSafeTime = 2;
    if (time == 0) {
        self->mIsHurt = 1;
        if (self->mIsDead == 1) {
            GunSet(self, GunDie);
            return;
        }
        GunMotion(self, kGunIsHit, 40);
        GunNothing(self, 5, 0);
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
            self->mSafeTime = 90;
        } else {
            GunSet(self, GunDie);
        }
    }
}

static void GunDie(GarageGun* self, s32 time) {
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

static void GunDead(GarageGun* self, s32 time) {
    if (time == 0) {
        GunMotion(self, kGunIsDead, 40);
    }
}

static void GunRun(GarageGun* self) {
    GunFunc act;
    s32 time;

    self->mTarget.mFlags &= ~0x11;
    act = self->mAct;
    time = self->mActTime++;
    if (act == NULL) {
        act = self->mAct = GunStand;
        GunMotion(self, kGunStands, 40);
    }
    act(self, time);
    if (gSnakeStatus & 0x10000000000LL) {
        self->mTarget.mFlags = 0;
    }
}

static void GunSet(GarageGun* self, GunFunc act) {
    self->mAct = act;
    self->mActTime = 0;
    self->mControl.mTurn.x = self->mControl.mTurn.z = 0;
}

static void GunMotion(GarageGun* self, s32 motion, s32 frames) {
    if (self->mMotion != motion) {
        self->mMotion = motion;
        fn_7F042C94(&self->mBody, 0, sMotions[motion], 0, 0, frames);
        self->mStepAt = gNoAngles;
    }
}

static void GarageGunUpdate(GarageGun* self) {
    Control* control = &self->mControl;
    Angles turn = control->mRotation;

    control->mRotation = gNoAngles;
    fn_7F04291C(&self->mBody);
    control->mRotation = turn;
    self->mStepAt.x = self->mStepAt.x + self->mControl.mStep.x;
    self->mStepAt.z = self->mStepAt.z + self->mControl.mStep.z;
    self->mStepAt.y = self->mBody.mHeight - 503.0f;
    fn_7F023170(control);
    GunFrame(self);
    TransformSet(&self->mBody.mObject->mMatrix);
    fn_7F0429C4(&self->mBody);
    LightsAt(&control->mPosition, &self->mLight, &self->mBody.mObject->mLights);
    gSnakePosition = control->mPosition;
    fn_7F091A80(&self->mBody.mObject->mParts[kPartHead].mMatrix.mRow[3], (Angles*)gJeepChase.mSnakeHead);
    if ((s16)(s32)gState->mLife <= 0) {
        if (!(gGameStatus & kStatusShown)) {
            gState->mLife = 0;
            self->mIsDead = 1;
        } else {
            gState->mLife = 1;
        }
    }
    if (self->mSafeTime == 0) {
        self->mTarget.mFlags = 0x11;
        self->mBody.mObject->mFlags &= ~0x3000;
    } else {
        self->mTarget.mFlags = 0;
        self->mBody.mObject->mFlags &= ~0x3000;
        self->mSafeTime--;
    }
    if (self->mIsHidden != 0) {
        self->mBody.mObject->mFlags |= 0x3000;
    }
    gSnakePosition = control->mPosition;
    gSnakeControl->mRotation = gSnakeControl->mTurn = control->mRotation;
    gState->mPlace[0] = control->mPosition.x;
    gState->mPlace[1] = control->mPosition.y;
    gState->mPlace[2] = control->mPosition.z;
    gSnakeControl->mPosition.y += 100.0f;
    gState->mFacing = 0;
    lbl_80580A90 = control->mPosition;
    gState->mFacing = self->mControl.mRotation.y & 0xFFF;
    gSnakeControl->mFlags |= 2;
    gJeepChase.mSnakeMatrix = self->mBody.mObject->mMatrix;
}

static void GunInitNothing(GarageGun* self) {
}

static s32 GarageGunInit(GarageGun* self, s32 name) {
    Control* control;
    Body* body;
    Body* gun;

    fn_7F170008(1);
    MemClear(&gJeepChase, sizeof(JeepChase));
    control = &self->mControl;
    if (fn_7F022FB4(control, name, self->mJeep->mMapBit, 0) < 0) {
        return -1;
    }
    control->mPosition = self->mJeep->mPosition;
    control->mRotation = self->mJeep->mRotation;
    fn_7F023F7C(control, 750, 450, 450);
    fn_7F024060(control, 1);
    fn_7F023FEC(control);
    body = &self->mBody;
    gun = &self->mGun;
    fn_7F04272C(body, 0xF7A622, 0x1000122);
    fn_7F042C2C(body, 1, 0x406CE3, 0x20000);
    fn_7F042B20(body, &self->mLight);
    fn_7F042C94(body, 0, 0, 0, 0, 0);
    fn_7F04272C(gun, 0x34951F, 0x12);
    fn_7F042B20(gun, &self->mLight);
    fn_7F023E5C(control, body);
    GunInitNothing(self);
    control->x40_ = 0;
    control->mFlags |= 3;
    self->mLife = gState->mLife;
    gState->mFacing = 0;
    lbl_80580A90 = control->mPosition;
    self->mLife = gState->mLife;
    gJeepChase.mSnakeBody = body;
    if (gJeepChase.mJeep != NULL) {
        self->mJeepPlace = gJeepChase.mJeep->mPosition;
    }
    AimTargetsSetMode(1);
    AimTargetsSetRange(8000.0f);
    return 0;
}

static void GarageGunEnd(GarageGun* self) {
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mGun);
    fn_7F042AAC(&self->mBody);
    fn_7F0B8B20();
}

void* NewGarageGun(Control* jeep, Matrix* matrix) {
    GarageGun* self = ActorNew(8, 0x2000, sizeof(GarageGun), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GarageGunUpdate, (ActorFunc)GarageGunEnd);
        self->mJeep = jeep;
        self->mJeepMatrix = matrix;
        if (GarageGunInit(self, 0x6891CA) < 0) {
            ActorEnd(self);
            return NULL;
        }
        fn_7F0B8AE4(&self->mTarget, &self->mIsHidden, &self->mIsHurt, &self->mIsDead, 1.0f);
    }
    return self;
}
