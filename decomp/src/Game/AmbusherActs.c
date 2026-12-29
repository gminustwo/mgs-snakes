#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Ambusher.h"
#include "Game/Effects.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* What an ambush's guard does, by the orders that AmbusherThink.c gives him every frame; see Game/GenomeActs.c. */

enum {                              /* GuardActs.mOrders, guesses */
    kOrderAimWalking = 0x10000,     /* the other of the two ways to aim */
    kOrderAim = 0x30000,
    kOrderShoot = 0x40000,
    kOrderSpray = 0x80000,
    kOrderHit = 0x100000,
    kOrderKick = 0x200000
};

enum {                              /* GenomeDoes.mMotion */
    kMotionStands = 0,
    kMotionWalks = 1,
    kMotionRuns = 2,
    kMotionAimsWalking = 3,
    kMotionShootsWalking = 4,
    kMotionAims = 5,
    kMotionShoots = 6
};

static s16 sMotions[] = {
    0, 1, 105, 63, 63, 63, 63, 36, 137, 13, 12, 26, 15, 14, 16, 8, 21, 30, 31, 32, 33, 37, 25, 5,
    2, 42, 4, 39, 40, 128, 138, 138, 115, 41, 17, 18, 116, 134, 134, 134, 134, 0, 1, 51, 17, 18, 116, 63
};
static s16 sKicks[2] = {88, 89};
static s32 sAstray = 1;                                     /* 1: the shots scatter */
static Vec4 sMuzzle = {17.26f, -470.23f, 68.968f, 0.0f};    /* seen from his hand (part 6) */
static Vec4 sBarrel = {17.26f, -528.25f, 68.968f, 0.0f};
static Vec4 sKickPush = {0.0f, -100.0f, 100.0f, 0.0f};
static Vec4 sKickSize = {500.0f, 500.0f, 500.0f, 0.0f};
Angles gAmbusherNoPoint = {30000, 30000, 30000, 0};
s32 gAmbusherLookLength = 4000;

static void AmbusherStands(GuardActs* acts, s32 time);
static void AmbusherAims(GuardActs* acts, s32 time);
static void AmbusherShoots(GuardActs* acts, s32 time);
static void AmbusherSprays(GuardActs* acts, s32 time);
static void AmbusherKicks(GuardActs* acts, s32 time);
static void AmbusherMark(Ambusher* self);
static void AmbusherRunActs(Ambusher* self);
static s32 AmbusherAttack(Ambusher* self, s32 motion);
static void AmbusherLean(Ambusher* self, s32 yaw);
static void AmbusherFire(Ambusher* self, s32 r4, Vec4* to);
static void AmbusherSetMotion(Ambusher* self, s32 motion, s32 frames);

static void AmbusherHear(Ambusher* self) {
    self->x1b60_[6] = 0;
}

static void AmbusherNotice(Ambusher* self) {
    switch (self->x1b5a_) {
    case 0:
        if (self->mAlarm != 255 || !(gSnakeStatus & 2)) {
            self->mAlarm -= 4;
        }
        break;
    case 1:
        self->mAlarm -= 1;
        break;
    case 2:
        self->mAlarm += 1;
        break;
    }
    if (self->mAlarm < 0) {
        self->mAlarm = 0;
    } else if (self->mAlarm > 255) {
        self->mAlarm = 255;
    }
}

static void AmbusherLook(Ambusher* self) {
    Vec4 way;
    Vec4 to;
    Vec4 from;
    Angles at;

    FloatsToShorts(&lbl_80580A90.x, &at.x);
    from = self->mBody.mObject->mParts[12].mMatrix.mRow[3];
    to = lbl_80580A90;
    VecSubtract(&to, &from, &way);
    self->mSnakeYaw = VecYaw(&way);
    self->mSnakeDistance = VecLength(&way);
    self->mSnakeAt = at;
    self->mSnakePitch = VecPitch(&way);
    self->x1b5a_ = 2;
}

void AmbusherAct(Ambusher* self) {
    if (self->mDoing.mMotion != 0x2A) {
        AmbusherMark(self);
        AmbusherLook(self);
        AmbusherHear(self);
        AmbusherNotice(self);
        AmbusherThink(self);
    }
    AmbusherRunActs(self);
}

static void AmbusherMark(Ambusher* self) {
    if (self->mIsShown) {
        fn_7F041A9C(&self->mMark, self->mLookYaw, self->mLookWidth, self->mLookLength, 1);
    }
}

static void AmbusherHoldAim(Ambusher* self) {
    self->mActs.mFlags |= 0x100;
}

s32 AmbusherNothingNew(GuardActs* acts) {
    return 1;
}

s32 AmbusherIsReady(GuardActs* acts) {
    if (acts->mOrders & kOrderAim) {
        GuardSetFunc(acts, AmbusherAims);
        return 1;
    }
    return 0;
}

static void AmbusherStands(GuardActs* acts, s32 time) {
    Ambusher* self = acts->mActor;
    s16 goal;

    self->mDoes |= 1;
    self->mLookLength = gAmbusherLookLength;
    if (time == 0) {
        AmbusherSetMotion(self, kMotionStands, 40);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mObey(acts)) {
        return;
    }
    goal = self->mActs.mWantedYaw;
    if (goal >= 0) {
        if (AngleBetween(self->mControl.mRotation.y, goal) < 0x100) {
            if (self->x1b04_ & 1) {
                AmbusherSetMotion(self, kMotionRuns, 40);
            } else {
                AmbusherSetMotion(self, kMotionWalks, 40);
            }
            GuardSetFunc(&self->mActs, AmbusherWalk);
        } else {
            self->mControl.mTurn.y = self->mActs.mWantedYaw;
        }
    }
    self->mLookYaw = EaseAngleBy4(self->mLookYaw, self->mControl.mRotation.y);
}

void AmbusherWalk(GuardActs* acts, s32 time) {
    s32 goal;
    s32 wall;
    s32 other;
    Ambusher* self = acts->mActor;
    s32 away;
    s32 motion;
    s32 count;
    Vec4* walls;

    self->mLookLength = gAmbusherLookLength;
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mObey(acts)) {
        return;
    }
    walls = self->mControl.mToWalls;
    motion = self->mDoing.mMotion;
    wall = -1;
    goal = self->mActs.mWantedYaw;
    if ((self->x1b04_ & 1) && motion != kMotionRuns) {
        AmbusherSetMotion(self, kMotionRuns, 40);
    }
    if (goal >= 0) {
        count = self->mControl.mWallCount;
        if (count > 0) {
            wall = VecYaw(walls);
            if (count > 1) {
                other = VecYaw(&self->mControl.mToWalls[1]);
                away = AngleBetween(goal, wall);
                if (AngleBetween(goal, other) < away) {
                    wall = other;
                }
            }
        }
    }
    if (goal < 0) {
        GuardSetFunc(&self->mActs, AmbusherStands);
        return;
    }
    switch (AngleSide(goal, wall)) {
    case 1:
        goal = (wall - 0x400) & 0xFFF;
        break;
    case 2:
        goal = (wall + 0x400) & 0xFFF;
        break;
    }
    if (self->mBody.mObject->x60_ == 0) {
        self->mControl.mTurn.y = goal;
    } else {
        self->mControl.mTurn.y = goal;
    }
    AmbusherLean(self, goal);
    self->mLookYaw = EaseAngleBy4(self->mLookYaw, self->mControl.mRotation.y);
}

static void AmbusherAims(GuardActs* acts, s32 time) {
    Ambusher* self = acts->mActor;
    s32 orders;
    s32 away;

    self->mLookLength = gAmbusherLookLength;
    orders = acts->mOrders;
    if (time == 0) {
        if (orders & kOrderAimWalking) {
            AmbusherSetMotion(self, kMotionAimsWalking, 40);
        } else {
            AmbusherSetMotion(self, kMotionAims, 40);
        }
    }
    self->mBody.mMotion->x24_ = 0;
    AmbusherHoldAim(self);
    if (acts->mCheck(acts)) {
        return;
    }
    if (!(orders & kOrderAim)) {
        GuardSetFunc(&self->mActs, AmbusherStands);
        return;
    }
    if (!fn_7F0F1DD0(self->mSnakeYaw)) {
        if (orders & kOrderShoot) {
            GuardSetFuncStop(&self->mActs, AmbusherShoots);
            return;
        }
        if (orders & kOrderSpray) {
            GuardSetFunc(&self->mActs, AmbusherSprays);
            return;
        }
    }
    if (orders & kOrderHit) {
        return;
    }
    if (orders & kOrderKick) {
        GuardSetFuncStop(&self->mActs, AmbusherKicks);
        return;
    }
    self->x1afc_ = 1;
    self->mAimYaw = self->mSnakeYaw;
    self->mAimAt = self->mSnakeAt;
    self->mAimPitch = self->mSnakePitch;
    away = AngleBetween(self->mControl.mRotation.y, self->mAimYaw);
    if (away > 0x2D8 || away < -0x2D8) {
        self->mControl.mTurn.y = EaseAngleBy4(self->mControl.mTurn.y, self->mAimYaw);
    }
    self->mLookYaw = self->mControl.mRotation.y;
}

static void AmbusherShoots(GuardActs* acts, s32 time) {
    Ambusher* self = acts->mActor;

    self->mLookLength = gAmbusherLookLength;
    if (time == 0) {
        Vec4 at;

        if (acts->mOrders & kOrderAimWalking) {
            AmbusherSetMotion(self, kMotionShootsWalking, 40);
        } else {
            AmbusherSetMotion(self, kMotionShoots, 40);
        }
        ShortsToFloats(&self->mSnakeAt.x, &at.x);
        AmbusherFire(self, 0, &at);
    }
    self->mBody.mMotion->x24_ = 0;
    AmbusherHoldAim(self);
    self->mAimYaw = self->mSnakeYaw;
    self->mAimAt = self->mSnakeAt;
    self->mAimPitch = self->mSnakePitch;
    if (acts->mCheck(acts)) {
        return;
    }
    GuardSetFuncStop(&self->mActs, AmbusherAims);
}

/* He turns to both sides while he shoots. */
static void AmbusherSprays(GuardActs* acts, s32 time) {
    Ambusher* self = acts->mActor;

    self->mLookLength = gAmbusherLookLength;
    if (time == 0) {
        AmbusherSetMotion(self, kMotionAims, 40);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (time < 32) {
        return;
    }
    if (time < 62) {
        self->mControl.mRotation.y -= 0x20;
        self->mControl.mRotation.y &= 0xFFF;
    } else if (time < 122) {
        self->mControl.mRotation.y += 0x20;
        self->mControl.mRotation.y &= 0xFFF;
    } else if (time < 152) {
        self->mControl.mRotation.y -= 0x20;
        self->mControl.mRotation.y &= 0xFFF;
    }
    if (time % 4 == 0) {
        Vec4 at;

        AmbusherSetMotion(self, kMotionShoots, 40);
        MatrixReadPlace(self->mWork.mAim.mMatrix, &at);
        AmbusherFire(self, 0, &at);
    }
    if (time > 152) {
        GuardSetFunc(&self->mActs, AmbusherAims);
    }
    self->mControl.mTurn.y = self->mControl.mRotation.y;
}

static void AmbusherKicks(GuardActs* acts, s32 time) {
    Ambusher* self = acts->mActor;

    self->mLookLength = gAmbusherLookLength;
    if (time == 0) {
        s32 which = rand();

        self->mDoing.mMotion = which & 1;
        fn_7F042C94(&self->mBody, 0, sKicks[which & 1], 0, 0xFFFFF, 0);
        SoundPlayFull(&self->mControl.mPosition, 0x38);
    }
    if (time == 6) {
        if (AmbusherAttack(self, sKicks[self->mDoing.mMotion])) {
            SoundPlayFull(&self->mControl.mPosition, 0x34);
        }
    }
    self->mControl.mTurn.y = self->mSnakeYaw;
    if (acts->mCheck(acts)) {
        return;
    }
    if (self->mBody.mMotion->mLayers->mFlags & 4) {
        GuardSetFunc(&self->mActs, AmbusherAims);
    }
}

static void AmbusherRunActs(Ambusher* self) {
    GuardWork* work = &self->mWork;

    self->x1b1c_ = 0;
    self->x1b18_ = 0;
    self->mLookLength = 0;
    self->mDoes = 0;
    self->x1bfc_ = 0;
    fn_7F0E82D0(work);
    GuardActsRun(&self->mActs);
    fn_7F0E8418(work);
    fn_7F0E8234(work);
    if (self->mActs.xf0c_ & 3) {
        self->mActs.xf0c_ &= ~1;
        self->mActs.xf0c_ &= ~2;
    }
}

/* What he leaves behind, see fn_7F09FC94 in Game/GenomeActs.c. The game has a value for kind 0 only. */
void fn_7F0DFD98(Ambusher* self, s32 kind) {
    s32 name, map, r5, picture, model, model2;
    Vec4* at;
    s32 r10, s8_, sc, s10;
    Vec4* angles;
    f32 height;
    Vec4* place = &self->mControl.mPosition;
    Vec4 turn;

    ShortsToFloats(self->mDoing.xc_, &turn.x);
    turn.x = 0.0f;
    turn.y = 100.0f;
    turn.z = 0.0f;
    switch (kind) {
    case 0:
        name = 0;
        map = self->mStartMap;
        r5 = 0;
        picture = 0x12FF3A;
        model = 0x9E9447;
        model2 = 0x3D31E9;
        at = place;
        r10 = 1;
        s8_ = 18;
        sc = 25;
        s10 = 2;
        angles = &turn;
        height = 0.0f;
        break;
    }
    fn_7F1C62E0(name, map, r5, picture, model, model2, at, r10, 300.0f + height, s8_, sc, s10, angles, 0);
}

static s32 AmbusherAttack(Ambusher* self, s32 motion) {
    Vec4* size = &sKickSize;
    Vec4* push = &sKickPush;
    Target* target = &self->mKnife;
    TargetDamage* damage = &self->mKnifeDamage;
    s32 part = 15;
    u64 kind = 1ULL << 32;
    Vec4 way;

    switch (motion) {
    case 0x55:
        part = 14;
        break;
    case 0x84:
    case 0x85:
    case 0x86:
    case 0x87:
    case 0x177:
        kind = 1ULL << 54;
        push = &lbl_7F493220;
        part = 0;
        break;
    case 0x56:
        part = 16;
        break;
    case 0x57:
        part = 20;
        break;
    case 0x58:
        part = 6;
        break;
    case 0x59:
        part = 10;
        break;
    case 0x4E:
        part = 16;
        break;
    case 0xFA:
        part = 10;
        break;
    case 0xF7:
        part = 16;
        break;
    }
    TargetInit(target, kTargetAttacks, 0, 1, size, &lbl_7F493220);
    TargetSetKind(target, kind | 1ULL << 60);
    TargetSetMatrixPlace(target, &self->mBody.mObject->mParts[part].mMatrix, gCurrentMap);
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    TransformDirections(push, &way, 1);
    TargetSetDamage(target, damage, 0, 255, 0, 5, &way);
    TargetAdd(target);
    return 0;
}

static void AmbusherLean(Ambusher* self, s32 yaw) {
    s32 way = AngleWay(yaw, self->mControl.mRotation.y);

    if (way > 0x80) {
        way = 0x80;
    } else if (way < -0x80) {
        way = -0x80;
    }
    self->mControl.mTurn.z = way;
}

static void AmbusherFire(Ambusher* self, s32 r4, Vec4* to) {
    Matrix* hand = &self->mBody.mObject->mParts[6].mMatrix;
    Matrix gun = *hand;
    Vec4 from;
    Vec4 back;
    Vec4 way;
    Angles angles;

    TransformSet(hand);
    TransformPoints(&sMuzzle, &from, 1);
    TransformPoints(&sBarrel, &back, 1);
    if (to != NULL) {
        PSVEC4Subtract(&from, &back, &way);
        fn_7F174234(&way, &angles);
        TransformMake(&from, &angles);
        TransformGet2(&gun);
    } else {
        fn_7F173EC4(&from, &gun);
    }
    if (sAstray) {
        TransformSet(&gun);
        angles.x = fn_7F173B8C(8);
        angles.y = fn_7F173B8C(32);
        angles.z = fn_7F173B8C(32);
        TransformTurn(&angles);
        TransformGet2(&gun);
    }
    fn_7F27727C(&gun, 0x2603, 1, 25, self->mShotSpread, 41500, 20000, 15);
    SoundPlayAt(0x2D, &self->mControl.mPosition, 1);
    fn_7F26ED88(hand, &self->mBody, &self->mControl.mPosition);
    fn_7F2615E8(hand, 0, 0);
}

static void AmbusherSetMotion(Ambusher* self, s32 motion, s32 frames) {
    self->mDoing.mMotion = motion;
    fn_7F042C94(&self->mBody, 0, sMotions[motion], 0, 0xFFFFF, frames);
}
