#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Light.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Jeep.h"
#include "Game/SoundPlace.h"
#include "Game/JeepLiquid.h"

/* Liquid in the jeep behind Snake's: he aims at Snake from one of three stances and shoots, reloads, and ducks when he is hit. What he
 * wants is decided elsewhere (fn_7F09C088). */

enum { kFlagsNow = 0x2004011, kFlagsHittable = 0x11 };

/* His motions. What they show is a guess where it isn't seen from the code. */
enum {
    kMotionStand = 0,
    kMotionAim = 1,
    kMotionAimLeft = 2,
    kMotionAimRight = 3,
    kMotionDuck = 10,
    kMotionReload = 16,
    kMotionReloadWait = 17,
    kMotionReloadEnd = 18,
    kMotionThrown = 19,
    kMotionHurt = 20
};

enum { kPartChest = 2, kPartGun = 6, kPartHead = 11, kPartFace = 12 };

static s32 sMotionOnce = 1;
static s8 sShotSpread[5] = {2, 3, 5, 6, 7};     /* by difficulty */
static Vec4 sMuzzle = {5.0f, -500.0f, 80.0f, 0.0f};
static Vec4 sSeat = {393.0f, 550.0f, -232.0f, 0.0f};
static Vec4 sSize = {250.0f, 140.0f, 250.0f, 0.0f};
static Vec4 sOffset = {0.0f, 160.0f, 100.0f, 0.0f};

static JeepLiquid* sLiquid;         /* 805592BC */

static void LiquidStand(JeepLiquid* self, s32 time);
static void LiquidAim(JeepLiquid* self, s32 time);
static void LiquidAimRight(JeepLiquid* self, s32 time);
static void LiquidAimLeft(JeepLiquid* self, s32 time);
static void LiquidShoot(JeepLiquid* self, s32 time);
static void LiquidShootRight(JeepLiquid* self, s32 time);
static void LiquidShootLeft(JeepLiquid* self, s32 time);
static void LiquidReload(JeepLiquid* self, s32 time);
static void LiquidReloadWait(JeepLiquid* self, s32 time);
static void LiquidReloadEnd(JeepLiquid* self, s32 time);
static void LiquidDuck(JeepLiquid* self, s32 time);
static void LiquidDucked(JeepLiquid* self, s32 time);
static void LiquidHurt(JeepLiquid* self, s32 time);
static void LiquidGrazed(JeepLiquid* self, s32 time);
static void LiquidThrown(JeepLiquid* self, s32 time);
static void LiquidRun(JeepLiquid* self);
static void LiquidSet(JeepLiquid* self, LiquidFunc update);
static void LiquidMotion(JeepLiquid* self, s32 motion, s32 frames);

static void LiquidLookForSnake(JeepLiquid* self) {
    Vec4 way;

    VecSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
    way.y = 0.0f;
    self->mSnakeYaw = VecYaw(&way);
    self->mSnakeDistance = VecLength(&way);
}

static void LiquidThink(JeepLiquid* self) {
    LiquidLookForSnake(self);
    fn_7F09C088(self);
    LiquidRun(self);
}

/* How often he must be hit until he is beaten. */
static s32 LiquidLife(void) {
    switch (gState->mDifficulty) {
    case 10:
        return 12;
    case 20:
        return 12;
    case 30:
        return 12;
    case 40:
        return 16;
    case 50:
        return 20;
    }
    return 9;
}

static void LiquidBleed(JeepLiquid* self, s32 r4, s32 r5) {
    Matrix matrix;

    fn_7F1E50F0(&self->mBody.mObject->mParts[kPartHead].mMatrix, (Vec4*)&self->mBody.mObject->mParts[kPartHead].mMatrix.mRow[3],
                &self->mWay, 0, 0);
    matrix = self->mBody.mObject->mParts[kPartHead].mMatrix;
    matrix.mRow[3].z += 100.0f;
    fn_7F1D2598(&matrix.mRow[3], 30, 1, 0x80, 25, 5, 0.35f);
}

enum { kLiquidHeld = 0x20000 };     /* gJeepChase.mLiquid: a hit doesn't stop what he does (a guess) */

static void LiquidHit(Target* attack, Target* target, void* data) {
    JeepLiquid* self = data;

    if (!(target->mHit & 1)) {
        return;
    }
    TargetForget(target);
    if (attack->mKind & 0x000800000004801CLL) {
        if (!(gJeepChase.mLiquid & kLiquidHeld)) {
            LiquidSet(self, LiquidHurt);
        } else {
            LiquidSet(self, LiquidGrazed);
        }
        TargetHurt(attack, target);
        if (self->mTarget.mDamage->mLife <= 0) {
            gJeepChase.mBeaten++;
            self->mTarget.mDamage->mLife += LiquidLife();
        }
    }
}

static s32 LiquidIsThrown(JeepLiquid* self) {
    if (self->mOrders & kLiquidFalls) {
        LiquidSet(self, LiquidThrown);
        return 1;
    }
    return 0;
}

static s32 LiquidFalls(JeepLiquid* self) {
    if (LiquidIsThrown(self)) {
        self->mTarget.mFlags &= ~kFlagsHittable;
        return 1;
    }
    return 0;
}

/* Begins what he wants. 2: aims to the right, 1: something else */
static s32 LiquidNext(JeepLiquid* self) {
    s32 orders = self->mOrders;

    if (orders & kLiquidAims) {
        LiquidSet(self, LiquidAim);
        return 1;
    }
    if (orders & kLiquidAimsRight) {
        LiquidSet(self, LiquidAimRight);
        return 2;
    }
    if (orders & kLiquidAimsLeft) {
        LiquidSet(self, LiquidAimLeft);
        return 1;
    }
    if (orders & kLiquidReloads) {
        LiquidSet(self, LiquidReload);
        return 1;
    }
    if (orders & kLiquidDucks) {
        LiquidSet(self, LiquidDuck);
        return 1;
    }
    return 0;
}

static void LiquidEase(JeepLiquid* self) {
    EaseAnglesBy2(&self->mTurns[0], &self->mBackTo, 3);
    EaseAnglesBy2(&self->mTurns[8], &self->mHeadTo, 3);
}

/* Turns his upper body to Snake; how far depends on the stance. The pitch is computed for nothing. */
#define TURN_TO_SNAKE(self, stance)                                                                           \
    YawOf((self)->mSnakeDistance, gJeepChase.mSnakeBody->mObject->mParts[kPartFace].mMatrix.mRow[3].y -       \
                                      (self)->mBody.mObject->mParts[kPartFace].mMatrix.mRow[3].y);            \
    yaw = (self)->mSnakeYaw - ((self)->mJeep->mRotation.y stance);                                            \
    (self)->mBackTo.y = yaw;                                                                                  \
    (self)->mHeadTo.y = yaw

static void LiquidTurn(JeepLiquid* self) {
    s32 yaw;

    TURN_TO_SNAKE(self, + 0);
}

static void LiquidTurnRight(JeepLiquid* self) {
    s32 yaw;

    TURN_TO_SNAKE(self, - 0xCC0);
}

static void LiquidTurnLeft(JeepLiquid* self) {
    s32 yaw;

    TURN_TO_SNAKE(self, - 0x340);
}

static void LiquidFire(JeepLiquid* self) {
    Matrix matrix;
    Matrix* hand;
    s32 level;

    level = gState->mDifficulty / 10 - 1;
    hand = &self->mBody.mObject->mParts[kPartGun].mMatrix;
    TransformSet(hand);
    TransformMove(&sMuzzle);
    TransformGet(&matrix);
    fn_7F27727C(&matrix, 3, 1, 25, sShotSpread[level], 20000, 1000, 3);
    fn_7F260C24(&matrix);
    SoundPlayAt(0x2D, (Vec4*)&hand->mRow[3], 1);
}

static void LiquidStand(JeepLiquid* self, s32 time) {
    if (time == 0) {
        LiquidMotion(self, kMotionStand, 40);
    }
    if (LiquidFalls(self)) {
        return;
    }
    if (LiquidNext(self)) {
        return;
    }
    TargetAddFlags(&self->mTarget, kFlagsNow);
}

static void LiquidAim(JeepLiquid* self, s32 time) {
    s32 orders = self->mOrders;

    if (time == 0) {
        LiquidMotion(self, kMotionAim, 40);
    }
    LiquidTurn(self);
    if (!(orders & kLiquidAims)) {
        LiquidSet(self, LiquidStand);
        self->mBackTo = gNoAngles;
        self->mHeadTo = gNoAngles;
    } else if (orders & kLiquidShoots) {
        LiquidSet(self, LiquidShoot);
    } else {
        if (LiquidFalls(self)) {
            return;
        }
        if (LiquidNext(self)) {
            return;
        }
        TargetAddFlags(&self->mTarget, kFlagsNow);
    }
}

static void LiquidAimRight(JeepLiquid* self, s32 time) {
    s32 orders = self->mOrders;

    if (time == 0) {
        LiquidMotion(self, kMotionAimRight, 40);
    }
    LiquidTurnRight(self);
    if (!(orders & kLiquidAimsRight)) {
        LiquidSet(self, LiquidStand);
        self->mBackTo = gNoAngles;
        self->mHeadTo = gNoAngles;
    } else if (orders & kLiquidShoots) {
        LiquidSet(self, LiquidShootRight);
    } else {
        s32 next;

        if (LiquidFalls(self)) {
            return;
        }
        next = LiquidNext(self);
        if (next != 0) {
            if (next == 2 && fn_7F09A598() == 2) {
                TargetAddFlags(&self->mTarget, kFlagsNow);
            }
            return;
        }
        TargetAddFlags(&self->mTarget, kFlagsNow);
    }
}

static void LiquidAimLeft(JeepLiquid* self, s32 time) {
    s32 orders = self->mOrders;

    if (time == 0) {
        LiquidMotion(self, kMotionAimLeft, 40);
    }
    LiquidTurnLeft(self);
    if (!(orders & kLiquidAimsLeft)) {
        LiquidSet(self, LiquidStand);
        self->mBackTo = gNoAngles;
        self->mHeadTo = gNoAngles;
    } else if (orders & kLiquidShoots) {
        LiquidSet(self, LiquidShootLeft);
    } else {
        if (LiquidFalls(self)) {
            return;
        }
        if (LiquidNext(self)) {
            return;
        }
        TargetAddFlags(&self->mTarget, kFlagsNow);
    }
}

static void LiquidShoot(JeepLiquid* self, s32 time) {
    if (time == 0) {
        LiquidFire(self);
    }
    if (LiquidFalls(self)) {
        return;
    }
    if (time == 1) {
        LiquidSet(self, LiquidAim);
    }
    TargetAddFlags(&self->mTarget, kFlagsNow);
}

static void LiquidShootRight(JeepLiquid* self, s32 time) {
    if (time == 0) {
        LiquidFire(self);
    }
    if (LiquidFalls(self)) {
        return;
    }
    if (time == 1) {
        LiquidSet(self, LiquidAimRight);
    }
    TargetAddFlags(&self->mTarget, kFlagsNow);
}

static void LiquidShootLeft(JeepLiquid* self, s32 time) {
    if (time == 0) {
        LiquidFire(self);
    }
    if (LiquidFalls(self)) {
        return;
    }
    if (time == 1) {
        LiquidSet(self, LiquidAimLeft);
    }
    TargetAddFlags(&self->mTarget, kFlagsNow);
}

#define MOTION_ENDED(self) ((self)->mBody.mMotion->mLayers->mFlags & 4)

static void LiquidReload(JeepLiquid* self, s32 time) {
    if (time < 16) {
        TargetAddFlags(&self->mTarget, kFlagsNow);
    }
    if (LiquidFalls(self)) {
        return;
    }
    if (time == 0) {
        LiquidMotion(self, kMotionReload, 40);
    }
    if (MOTION_ENDED(self)) {
        LiquidSet(self, LiquidReloadWait);
    }
}

static void LiquidReloadWait(JeepLiquid* self, s32 time) {
    if (!(self->mOrders & kLiquidReloads) && time != 0) {
        LiquidSet(self, LiquidReloadEnd);
        return;
    }
    if (LiquidFalls(self)) {
        return;
    }
    if (time == 0) {
        LiquidMotion(self, kMotionReloadWait, 40);
    }
    if (time > 180) {
        LiquidSet(self, LiquidReloadEnd);
    }
}

static void LiquidReloadEnd(JeepLiquid* self, s32 time) {
    if (time < 16) {
        if (self->mOrders & kLiquidReloads) {
            LiquidSet(self, LiquidReloadWait);
            return;
        }
    } else {
        TargetAddFlags(&self->mTarget, kFlagsNow);
    }
    if (LiquidFalls(self)) {
        return;
    }
    if (self->mIsHurried != 0 && time > 20) {
        LiquidSet(self, LiquidStand);
        self->mIsHurried = 0;
    }
    if (time == 0) {
        LiquidMotion(self, kMotionReloadEnd, 40);
    }
    if (MOTION_ENDED(self)) {
        LiquidSet(self, LiquidStand);
    }
}

static void LiquidDuck(JeepLiquid* self, s32 time) {
    if (time == 0) {
        LiquidMotion(self, kMotionDuck, 40);
    }
    if (MOTION_ENDED(self)) {
        LiquidSet(self, LiquidDucked);
    }
}

static void LiquidDucked(JeepLiquid* self, s32 time) {
    if (time == 0) {
        LiquidMotion(self, kMotionDuck, 40);
    }
    if (MOTION_ENDED(self)) {
        LiquidSet(self, LiquidDucked);
    }
}

static void LiquidHurt(JeepLiquid* self, s32 time) {
    if (time == 0) {
        LiquidMotion(self, kMotionHurt, 40);
        SoundPlayVolume(&self->mControl.mPosition, 0x78D, 63);
        LiquidBleed(self, 11, 1);
        *self->mJeepFlags |= 1;
    }
    if (MOTION_ENDED(self)) {
        LiquidSet(self, LiquidStand);
        self->mSafeTime = 90;
        self->mIsHurried = 0;
    }
}

static void LiquidGrazed(JeepLiquid* self, s32 time) {
    if (LiquidNext(self)) {
        return;
    }
    if (time == 0) {
        LiquidBleed(self, 11, 1);
        *self->mJeepFlags |= 1;
    }
    if (time > 32) {
        LiquidSet(self, LiquidStand);
    }
}

static void LiquidThrown(JeepLiquid* self, s32 time) {
    TargetAddFlags(&self->mTarget, kFlagsNow);
    if (LiquidFalls(self)) {
        return;
    }
    if (time == 0) {
        LiquidMotion(self, kMotionThrown, 40);
    }
    if (MOTION_ENDED(self)) {
        LiquidSet(self, LiquidStand);
    }
}

static void LiquidRun(JeepLiquid* self) {
    LiquidFunc update;
    s32 time;

    self->mTarget.mFlags &= ~kFlagsHittable;
    update = self->mUpdate;
    time = self->mTime++;
    if (update == NULL) {
        update = self->mUpdate = LiquidStand;
    }
    update(self, time);
    LiquidEase(self);
    if (self->mSafeTime != 0) {
        self->mTarget.mFlags &= ~kFlagsHittable;
        self->mSafeTime--;
    }
}

static void LiquidSet(JeepLiquid* self, LiquidFunc update) {
    self->mUpdate = update;
    self->mTime = 0;
    self->mControl.mTurn.x = self->mControl.mTurn.z = 0;
}

static void LiquidMotion(JeepLiquid* self, s32 motion, s32 frames) {
    if (self->mMotion == motion && !sMotionOnce || self->mMotion != motion) {
        self->mMotion = motion;
        fn_7F042C94(&self->mBody, 0, motion, 0, 0, frames);
    }
}

static void LiquidTurnBones(JeepLiquid* self);

static void JeepLiquidUpdate(JeepLiquid* self) {
    Control* control = &self->mControl;
    Object* object;

    fn_7F04291C(&self->mBody);
    control->mTurn = gNoAngles;
    control->mRotation = control->mTurn;
    control->mPosition = sSeat;
    fn_7F023170(control);
    TransformSet(self->mJeepMatrix);
    TransformMove(&sSeat);
    fn_7F0429C4(&self->mBody);
    object = self->mBody.mObject;
    control->mPosition.x = object->mMatrix.mRow[3].x;
    control->mPosition.y = object->mMatrix.mRow[3].y;
    control->mPosition.z = object->mMatrix.mRow[3].z;
    object = self->mBody.mObject;
    gJeepChase.mLiquidHead[0] = object->mParts[kPartFace].mMatrix.mRow[3].x;
    gJeepChase.mLiquidHead[1] = object->mParts[kPartFace].mMatrix.mRow[3].y;
    gJeepChase.mLiquidHead[2] = object->mParts[kPartFace].mMatrix.mRow[3].z;
    TargetSetMatrix(&self->mTarget, &object->mMatrix, gCurrentMap);
    LiquidThink(self);
    self->mTurns[8].x = self->mLean.x;
    LiquidTurnBones(self);
    LightsAt(&control->mPosition, &self->mLight, &self->mBody.mObject->mLights);
    self->mBody.mObject->mFlags &= ~0x3000;
}

static void LiquidTurnBones(JeepLiquid* self) {
    BodyTurnBone(&self->mBody, &self->mTurns[0], 4);
    BodyTurnBone(&self->mBody, &self->mTurns[8], 12);
}

static void LiquidMakeTarget(JeepLiquid* self) {
    Matrix matrix;
    Target* target = &self->mTarget;
    s32 life = LiquidLife();

    TargetInit(target, kFlagsNow, gCurrentMap, 2, &sSize, &sOffset);
    TargetSetDamage(target, &self->mDamage, 1, life, 7, 0, &lbl_7F493220);
    TargetSetFunc(target, LiquidHit, self);
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    TransformGet2(&matrix);
    TargetSetMatrix(target, &matrix, gCurrentMap);
    TargetAdd(target);
}

static void LiquidMakeAim(JeepLiquid* self) {
    AimTargetSet(&self->mAim, &self->mBody.mObject->mParts[kPartChest].mMatrix, &self->mBody, &self->mControl.mMap, &self->mControl, 2);
    AimTargetSetTarget(&self->mAim, &self->mTarget);
    AimTargetAdd(&self->mAim);
}

static s32 JeepLiquidInit(JeepLiquid* self, s32 name) {
    Control* control = &self->mControl;
    Body* body;
    Body* gun;

    if (fn_7F022FB4(control, name, gCurrentMap, 0) < 0) {
        return -1;
    }
    control->mPosition = self->mJeep->mPosition;
    control->mRotation = self->mJeep->mRotation;
    fn_7F024060(control, 3);
    body = &self->mBody;
    gun = &self->mGun;
    fn_7F04272C(body, 0x4138DF, 0x1000122);
    fn_7F042C2C(body, 1, 0x406B1A, 0x20000);
    fn_7F042B6C(body, &control->mStep);
    fn_7F042B20(body, &self->mLight);
    fn_7F042C94(body, 0, kMotionStand, 0, 0, 0);
    self->mHair = fn_7F2FDAF0(0x4328C8, 0x290CBA, 17, body, &lbl_7F493220, &gNoAngles, 0, 0, 0x5E05F4, 0x20, 1.0f);
    self->mCoat = fn_7F2FDAF0(0x1DCE8E, 0x11FD24, 12, body, &lbl_7F493220, &gNoAngles, 0, 0, 0xFAB74F, 0x20, 1.0f);
    fn_7F04272C(gun, 0x1A613, 0x12);
    fn_7F042B20(gun, &self->mLight);
    fn_7F042B74(gun, body, kPartGun);
    LiquidMakeTarget(self);
    LiquidMakeAim(self);
    gJeepChase.mLiquidBody = body;
    control->x40_ = 0;
    control->mFlags |= 1;
    self->x5d0_[0] = 0;
    self->x5d0_[1] = 0;
    self->x5d0_[2] = 0;
    return 0;
}

static void JeepLiquidEnd(JeepLiquid* self) {
    if (self->mHair != NULL) {
        ActorEndIfAlive(self->mHair);
        self->mHair = NULL;
    }
    if (self->mCoat != NULL) {
        ActorEndIfAlive(self->mCoat);
        self->mCoat = NULL;
    }
    TargetEnd(&self->mTarget);
    AimTargetRemove(&self->mAim);
    fn_7F042AAC(&self->mGun);
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    sLiquid = NULL;
}

void* NewJeepLiquid(Control* jeep, Matrix* matrix, s32* flags) {
    JeepLiquid* self = ActorNew(8, 0x2000, sizeof(JeepLiquid), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)JeepLiquidUpdate, (ActorFunc)JeepLiquidEnd);
        self->mJeep = jeep;
        self->mJeepMatrix = matrix;
        self->mJeepFlags = flags;
        if (JeepLiquidInit(self, 0xCA6262) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sLiquid = self;
    }
    return self;
}
