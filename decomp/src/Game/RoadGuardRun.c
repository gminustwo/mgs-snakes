#include "Engine/GameState.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/RoadGuard.h"
#include "Game/SoundPlace.h"
#include "Runtime/String.h"

/* What a guard on the road does: stands, runs, aims, shoots, is hit, falls and lies there until he vanishes. */

enum { kFlagsHittable = 0x2050001 };

enum { kPartChest = 2, kPartGun = 6, kPartHead = 11 };      /* the last one: a guess */

#define kKindsShots 0x000800000004801CULL
#define kKindsJeep 0x203E0ULL

/* Numbers for GuardMotion; what they show is a guess where it isn't seen from the code. */
enum { kMotionStand = 0, kMotionRun = 2, kMotionAim = 3, kMotionStartle = 16, kMotionGetUp = 42, kMotionGetUp2 = 43, kMotionLie = 50 };

static s16 sMotions[] = {
    0, 1, 105, 63, 63, 63, 63, 36, 137, 13, 12, 26, 15, 14, 16, 8,
    21, 30, 31, 32, 33, 37, 25, 5, 2, 42, 4, 39, 40, 128, 138, 138,
    115, 41, 17, 18, 116, 134, 134, 134, 134, 0, 1, 51, 17, 18, 116, 63,
};
static s16 sHurtMotions[] = {112, 111, 113};

/* How he falls, and how he turns while he does. */
typedef struct GuardFall {
    s16 mMotion;                    /* 0x0 */
    s16 mFrames;                    /* 0x2  for the next motion */
    s16 mTurn;                      /* 0x4 */
    s16 x6_;
} GuardFall;

enum { kFalls = 7, kFallsRunOver = 2 };

static GuardFall sFallsRunOver[kFallsRunOver] = {{141, 320, 0, 0}, {142, 320, 0, 0}};
static GuardFall sFalls[kFalls] = {
    {128, 40, 0x800, 0}, {168, 40, 0, 0}, {169, 40, 0x800, 0}, {170, 40, 0, 0}, {171, 40, 0, 0}, {172, 40, -0x400, 0}, {173, 40, 0x400, 0},
};
static s16 sLying[2] = {212, 116};              /* on his back, on his front (a guess) */
static Vec4 sMuzzle = {17.26f, -470.23f, 68.968f, 0.0f};
static Vec4 sBarrel = {17.26f, -528.25f, 68.968f, 0.0f};
static Vec4 sBreech = {-20.0f, -200.0f, 100.0f, 1.0f};

static void GuardStand(RoadGuard* self, s32 time);
static void GuardStartle(RoadGuard* self, s32 time);
static void GuardRun(RoadGuard* self, s32 time);
static void GuardAim(RoadGuard* self, s32 time);
static void GuardShoot(RoadGuard* self, s32 time);
static void GuardHurt(RoadGuard* self, s32 time);
static void GuardFalls(RoadGuard* self, s32 time);
static void GuardGetsUp(RoadGuard* self, s32 time);
static void GuardLies(RoadGuard* self, s32 time);
static void GuardGoes(RoadGuard* self, s32 time);
static void GuardDo(RoadGuard* self);
static void GuardSet(RoadGuard* self, RoadGuardFunc update);
static void GuardMotion(RoadGuard* self, s32 motion, s32 frames);

static void GuardLookForSnake(RoadGuard* self) {
    Vec4 way;

    VecSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
    way.y = 0.0f;
    self->mSnakeYaw = VecYaw(&way);
    self->mSnakeDistance = VecLength(&way);
}

void RoadGuardFrame(RoadGuard* self) {
    GuardLookForSnake(self);
    RoadGuardThink(self);
    GuardDo(self);
    fn_7F0B1F28(self->mTargets, NULL, &self->mBody, &self->mControl);
}

#define ABS(x) ((x) < 0 ? -(x) : (x))

/* The strength of a push; nobody uses it. */
static s32 PushSize(TargetDamage* damage) {
    Angles push;

    FloatsToShorts(&damage->x00_.x, &push.x);
    return ABS(push.x) + ABS(push.y) + ABS(push.z);
}

/* What hit him since the last frame. 1: something did, and he does something else now. */
static s32 GuardTakeHits(RoadGuard* self) {
    Target* target;
    s32 i;
    s32 isHit = 0;

    for (i = kFigureTargets - 1; i >= 0; i--) {
        target = &self->mTargets[i];
        if ((s32)target->mHit & 1) {
            target->mDamage->x00_ = lbl_7F493220;
            if (gJeepChase.mStepBefore.z < 400) {
                self->mFalls = 1;
            }
            if (target->mKind & kKindsShots) {
                if (target->mDamage->mLife <= 0 || i == 3 || i == 2) {
                    target->mDamage->mLife = 0;
                    self->mHow = kGuardIsShot;
                    GuardSet(self, GuardFalls);
                } else {
                    GuardSet(self, GuardHurt);
                }
            }
            if (target->mKind & kKindsJeep) {
                PushSize(target->mDamage);
                self->mIsThrown = 1;
                self->mHow = kGuardIsRunOver;
                GuardSet(self, GuardFalls);
                self->mTargets[0].mDamage->mLife = 0;
            }
            isHit = 1;
            target->mHit = 0;
        }
    }
    if (isHit == 1) {
        if (self->mName == kNameLastGuard && self->mTargets[0].mDamage->mLife >= 10) {
            FloatsToShorts(&self->mPoints[1].x, &self->mGoal.x);
        } else {
            FloatsToShorts(&self->mPoints[rand() * self->mPointCount >> 15].x, &self->mGoal.x);
        }
        gJeepChase.x84_ = 1;
    }
    return isHit;
}

static s32 GuardIsHit(RoadGuard* self) {
    return GuardTakeHits(self) != 0;
}

/* Begins what he wants. */
static s32 GuardNext(RoadGuard* self) {
    s32 orders = self->mOrders;

    if (orders & kGuardRuns) {
        GuardSet(self, GuardRun);
        return 1;
    }
    if (orders & kGuardAims) {
        GuardSet(self, GuardAim);
        return 1;
    }
    if (orders & kGuardIsAlarmed) {
        GuardSet(self, GuardStartle);
        return 1;
    }
    return 0;
}

static void GuardTurnToSnake(RoadGuard* self) {
    s32 pitch = (YawOf(self->mSnakeDistance, SnakeActorPtr->mObject->mParts[kPartGun].mMatrix.mRow[3].y -
                                                 self->mBody.mObject->mParts[kPartGun].mMatrix.mRow[3].y) & 0xFFF) - 0x400;

    self->x354_.y = self->x334_.y = pitch;
    if (pitch < 0) {
        self->x35c_.y = pitch * 3;
    } else {
        self->x35c_.y = pitch * 3 / 2;
    }
}

static void GuardFire(RoadGuard* self) {
    Matrix* hand = &self->mBody.mObject->mParts[kPartGun].mMatrix;
    Matrix matrix = *hand;
    Matrix breech;
    Vec4 muzzle, barrel;
    Angles turn;

    TransformSet(hand);
    TransformPoints(&sMuzzle, &muzzle, 1);
    TransformPoints(&sBarrel, &barrel, 1);
    fn_7F173EC4(&muzzle, &matrix);
    TransformSet(&matrix);
    turn.x = fn_7F173B8C(8);
    turn.y = fn_7F173B8C(0x20);
    turn.z = fn_7F173B8C(0x20);
    TransformTurn(&turn);
    TransformGet2(&matrix);
    fn_7F27727C(&matrix, 3, 1, 25, self->mSpread, 20000, 1000, 3);
    SoundPlayAt(0x2D, &self->mControl.mPosition, 1);
    fn_7F2615E8(hand, 0, 0);
    TransformSet(hand);
    TransformGet2(&breech);
    TransformPoints(&sBreech, &breech.mRow[3], 1);
    fn_7F26E954(&breech, gFrames % 6);
}

#define MOTION_ENDED(self) ((self)->mBody.mMotion->mLayers->mFlags & 4)

static void GuardStand(RoadGuard* self, s32 time) {
    if (time == 0) {
        GuardMotion(self, kMotionStand, 40);
    }
    if (GuardIsHit(self)) {
        return;
    }
    if (GuardNext(self)) {
        return;
    }
    self->mControl.mTurn.y = self->mGoalYaw;
    TargetAddFlags(self->mTargets, kFlagsHittable);
}

static void GuardStartle(RoadGuard* self, s32 time) {
    if (time == 0) {
        GuardMotion(self, kMotionStartle, 40);
        fn_7F22DA88(self->mHeadActor, 0x20008010);
        gJeepChase.x84_ = 1;
    }
    TargetAddFlags(self->mTargets, kFlagsHittable);
    if (GuardIsHit(self)) {
        return;
    }
    self->mControl.mTurn.y = self->mGoalYaw;
    if (MOTION_ENDED(self)) {
        GuardSet(self, GuardStand);
    }
}

static void GuardRun(RoadGuard* self, s32 time) {
    s32 yaw = self->mGoalYaw;

    if (time == 0) {
        GuardMotion(self, kMotionRun, 40);
    }
    TargetAddFlags(self->mTargets, kFlagsHittable);
    if (GuardIsHit(self)) {
        return;
    }
    if (!(self->mOrders & kGuardRuns)) {
        if (!GuardNext(self)) {
            GuardSet(self, GuardStand);
        }
        return;
    }
    self->mControl.mTurn.y = yaw;
}

static void GuardAim(RoadGuard* self, s32 time) {
    s32 orders = self->mOrders;

    if (time == 0) {
        GuardMotion(self, kMotionAim, 40);
    }
    GuardTurnToSnake(self);
    TargetAddFlags(self->mTargets, kFlagsHittable);
    if (GuardIsHit(self)) {
        return;
    }
    if (!(orders & kGuardAims)) {
        GuardSet(self, GuardStand);
    } else if (orders & kGuardShoots) {
        GuardSet(self, GuardShoot);
    } else {
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
}

static void GuardShoot(RoadGuard* self, s32 time) {
    if (time == 0) {
        GuardMotion(self, kMotionAim, 40);
    }
    if (time == 10 || time == 16 || time == 22) {
        GuardFire(self);
    }
    TargetAddFlags(self->mTargets, kFlagsHittable);
    if (GuardIsHit(self)) {
        return;
    }
    GuardTurnToSnake(self);
    self->mControl.mTurn.y = self->mSnakeYaw;
    if (time > 36) {
        GuardSet(self, GuardAim);
    }
}

#define BLEED(self, matrix, at) ActorLink(self, fn_7F1E50F0(matrix, at, &(self)->mTargets[0].mDamage->x00_, 1, 0))

static void GuardHurt(RoadGuard* self, s32 time) {
    if (GuardIsHit(self)) {
        return;
    }
    if (time == 0) {
        fn_7F042C94(&self->mBody, 0, sHurtMotions[(u32)rand() % 3], 0, 0xFFFFF, 40);
        BLEED(self, &self->mTargets[0].mMatrix, &self->mTargets[0].mPosition);
        self->mTargets[0].mKind = 0;
        TargetClearFlags(self->mTargets, kFlagsHittable);
    }
    if (time > 16) {
        TargetAddFlags(self->mTargets, kFlagsHittable);
    }
    if (MOTION_ENDED(self)) {
        GuardSet(self, GuardStand);
    }
}

static void GuardFalls(RoadGuard* self, s32 time) {
    Vec4 head;
    Vec4 at;
    s32 number;

    self->mControl.mStep = lbl_7F493220;
    self->mControl.x40_ = 0;
    head.x = self->mBody.mObject->mParts[kPartHead].mMatrix.mRow[3].x;
    head.y = self->mBody.mObject->mParts[kPartHead].mMatrix.mRow[3].y;
    head.z = self->mBody.mObject->mParts[kPartHead].mMatrix.mRow[3].z;
    if (time == 0) {
        switch (self->mHow) {
        case kGuardIsShot:
            number = (u32)rand() % kFalls;
            self->mMotion = sFalls[number].mMotion;
            fn_7F042C94(&self->mBody, 0, self->mMotion, 0, 0xFFFFF, 40);
            self->mControl.mTurn.y += sFalls[number].mTurn;
            if (self->mTargets[0].mDamage->mLife <= 0) {
                BLEED(self, &self->mTargets[0].mMatrix, &self->mTargets[0].mPosition);
                TargetEnd(self->mTargets);
                AimTargetRemove(&self->mAim);
            } else {
                BLEED(self, &self->mTargets[0].mMatrix, &self->mTargets[0].mPosition);
            }
            self->mFallTime = 92;
            gState->x16c_++;
            break;
        case kGuardIsDown:
            number = 144;
            if (self->mControl.mRotation.y % 2) {
                number = 143;
            }
            self->mMotion = number;
            fn_7F042C94(&self->mBody, 0, self->mMotion, 0, 0xFFFFF, 40);
            BLEED(self, &self->mBody.mObject->mParts[kPartHead].mMatrix, &head);
            self->mFallTime = 34;
            break;
        case kGuardIsRunOver:
            number = 144;
            if (self->mControl.mRotation.y % 2) {
                number = 143;
            }
            self->mMotion = number;
            fn_7F042C94(&self->mBody, 0, self->mMotion, 0, 0xFFFFF, 40);
            BLEED(self, &self->mBody.mObject->mParts[kPartHead].mMatrix, &head);
            self->mFallTime = 44;
            break;
        }
    }
    switch (self->mHow) {
    case kGuardIsShot:
        if (time == 48) {
            MatrixReadPlace(&self->mBody.mObject->mParts[0].mMatrix, &at);
            fn_7F1E1F58(&at, 3000, 0, 500.0f, self->mControl.mMapBit);
            MatrixReadPlace(&self->mBody.mObject->mParts[kPartChest].mMatrix, &at);
            fn_7F1E1F58(&at, 3000, 0, 500.0f, self->mControl.mMapBit);
            MatrixReadPlace(&self->mBody.mObject->mParts[kPartHead].mMatrix, &at);
            fn_7F1E1F58(&at, 3000, 0, 500.0f, self->mControl.mMapBit);
        }
        break;
    case kGuardIsDown:
        if (time == 34) {
            self->mIsThrown = 0;
        }
        break;
    case kGuardIsRunOver:
        if (time <= 25) {
            self->mControl.mPosition.x += self->mSide * 20;
        }
        if (time == 74) {
            self->mIsThrown = 0;
        }
        break;
    }
    if (time > 32 && self->mControl.mOnGround) {
        self->mControl.mStep = lbl_7F493220;
    }
    if (MOTION_ENDED(self)) {
        self->mControl.x40_ = -1;
        self->mTargets[0].mDamage->x00_ = lbl_7F493220;
        if (self->mTargets[0].mDamage->mLife <= 0) {
            GuardSet(self, GuardLies);
        } else {
            GuardSet(self, GuardGetsUp);
        }
    }
}

static void GuardGetsUp(RoadGuard* self, s32 time) {
    TargetAddFlags(self->mTargets, kFlagsHittable);
    if (GuardIsHit(self)) {
        return;
    }
    if (time == 0) {
        switch (self->mHow) {
        case kGuardIsDown:
            GuardMotion(self, kMotionGetUp, 40);
            break;
        case kGuardIsRunOver:
            GuardMotion(self, kMotionGetUp2, 40);
            break;
        }
    }
    if (MOTION_ENDED(self)) {
        GuardSet(self, GuardStand);
    }
}

static void GuardLies(RoadGuard* self, s32 time) {
    if (time == 0) {
        if (self->mHow <= 1) {
            if (self->mHow == kGuardIsShot) {
                GuardFall* falls = self->mHow == kGuardIsShot ? sFalls : sFallsRunOver;
                s32 count = self->mHow == kGuardIsShot ? kFalls : kFallsRunOver;
                s32 lying;
                s32 i;

                for (i = 0; i < count; i++) {
                    if (self->mMotion == falls[i].mMotion) {
                        break;
                    }
                }
                self->mControl.mTurn.y += falls[i].mTurn;
                self->mControl.mRotation.y = self->mControl.mTurn.y;
                switch (self->mMotion) {
                case 141:
                case 168:
                case 169:
                    lying = 0;
                    break;
                default:
                    lying = 1;
                    break;
                }
                self->mMotion = sLying[lying];
                fn_7F042C94(&self->mBody, 0, self->mMotion, 0, 0xFFFFF, falls[i].mFrames);
            } else {
                self->mMotion = 212;
                fn_7F042C94(&self->mBody, 0, self->mMotion, 0, 0xFFFFF, 40);
                fn_7F22DA88(self->mHeadActor, 0x20000001);
            }
        } else {
            GuardMotion(self, kMotionLie, 0);
        }
        self->mGun.mObject->mFlags |= 0x3000;
        fn_7F024060(&self->mControl, 0);
        self->mTargets[0].mFlags = 0;
        if (gJeepChase.x114_) {
            gJeepChase.x114_--;
        }
    }
    if (time > 96) {
        if (time & 4) {
            self->mBody.mObject->mFlags |= 0x3000;
        } else {
            self->mBody.mObject->mFlags &= ~0x3000;
        }
    }
    if (time > 144) {
        GuardSet(self, GuardGoes);
    }
}

static void GuardGoes(RoadGuard* self, s32 time) {
    ActorEnd(self);
}

static void GuardDo(RoadGuard* self) {
    RoadGuardFunc update = self->mUpdate;
    s32 time = self->mTime++;

    if (update == NULL) {
        update = self->mUpdate = GuardStand;
    }
    update(self, time);
    self->mControl.mHeight = self->mBody.mHeight;
    if (self->mFall < 0 && self->mControl.mOnGround) {
        self->mFall = 0;
    }
    self->mFall -= 16;
    self->mControl.mStep.y = self->mFall;
    if (!self->mFalls) {
        self->mControl.mStep.y = 0.0f;
    }
}

static void GuardSet(RoadGuard* self, RoadGuardFunc update) {
    self->mUpdate = update;
    self->mTime = 0;
    self->mControl.mTurn.x = self->mControl.mTurn.z = 0;
}

static void GuardMotion(RoadGuard* self, s32 motion, s32 frames) {
    self->mMotion = motion;
    fn_7F042C94(&self->mBody, 0, sMotions[motion], 0, 0, frames);
}
