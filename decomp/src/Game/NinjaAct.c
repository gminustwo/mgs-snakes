#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Refraction.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/HitEffects.h"
#include "Game/LipSync.h"
#include "Game/Ninja.h"
#include "Game/SoundPlace.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* What the ninja does. NinjaThink sets mAction, NinjaBegin starts the act that goes with it, and an act's function runs every frame until
 * its motion is over or he is hit. */


extern s32 lbl_805618C0, lbl_805618C4;      /* calls of the two tasks that end after sixteen */

/* Target.mKind of what hits him, guesses */
#define kHitShots 0x0000030100000000ULL
#define kHitBlast 0x0000000200000000ULL
#define kHitHold 0x0000000400000000ULL
#define kHitBullets 0x000800000004801EULL
#define kHitHard 0x00000000000203E0ULL

#define OBJECT_HIDE(body) (body).mObject->mFlags |= 0x3000
#define OBJECT_SHOW(body) (body).mObject->mFlags &= ~0x3000
#define PART(n) self->mBody.mObject->mParts[n].mMatrix
#define MOTION_ENDED() (self->mBody.mMotion->mLayers->mFlags & 4)
#define FRAME() self->mBody.mMotion->mLayers->mFrame
#define SOUND(number) SoundPlayAt(number, &self->mControl.mPosition, 1)
#define STAND_STILL()           \
    self->mControl.mStep.x = 0.0f; \
    self->mControl.mStep.z = 0.0f

static s16 sMotions[40] = {
    0, 2, 18, 10, 39, 3, 4, 5, 1, 0, 11, 12, 19, 20, 21, 22, 33, 30, 23, 24,
    27, 28, 42, 13, 14, 15, 25, 26, 34, 35, 36, 37, 32, 38, 25, 40, 41, 43, 44, 0
};

static void NinjaLook(Ninja* self);
static void NinjaSetEye(Ninja* self, s32 light, s32 frames);
static void NinjaDo(Ninja* self);
static void NinjaSetAct(Ninja* self, NinjaActFunc act);
static void NinjaStopAct2(Ninja* self);
static void NinjaPlay2(Ninja* self, s32 which, s32 frames, s32 bones);
static void NinjaPlay(Ninja* self, s32 which, s32 frames);
static void NinjaSplinters(Ninja* self, s32 part);
static void NinjaRunTasks(Ninja* self);

static void NinjaStand(Ninja* self, s32 time);
static void NinjaWalk(Ninja* self, s32 time);
static void NinjaJump(Ninja* self, s32 time);
static void NinjaJump2(Ninja* self, s32 time);
static void NinjaJump3(Ninja* self, s32 time);
static void NinjaJump4(Ninja* self, s32 time);
static void NinjaVanish(Ninja* self, s32 time);
static void NinjaVanish2(Ninja* self, s32 time);
static void fn_7F0BDB38(Ninja* self, s32 time);
static void fn_7F0BDBF4(Ninja* self, s32 time);
static void fn_7F0BDC9C(Ninja* self, s32 time);
static void fn_7F0BDD44(Ninja* self, s32 time);
static void fn_7F0BDEB4(Ninja* self, s32 time);
static void fn_7F0BE0EC(Ninja* self, s32 time);
static void fn_7F0BE17C(Ninja* self, s32 time);
static void fn_7F0BE310(Ninja* self, s32 time);
static void fn_7F0BE448(Ninja* self, s32 time);
static void fn_7F0BE55C(Ninja* self, s32 time);
static void fn_7F0BE648(Ninja* self, s32 time);
static void fn_7F0BE738(Ninja* self, s32 time);
static void fn_7F0BE7D8(Ninja* self, s32 time);
static void NinjaStrike(Ninja* self, s32 time);
static void NinjaStrike2(Ninja* self, s32 time);
static void NinjaStrike3(Ninja* self, s32 time);
static void NinjaStrike4(Ninja* self, s32 time);
static void NinjaStrike5(Ninja* self, s32 time);
static void NinjaStrike6(Ninja* self, s32 time);
static void NinjaStrikeJump(Ninja* self, s32 time);
static void NinjaStrike7(Ninja* self, s32 time);
static void NinjaSpin(Ninja* self, s32 time);
static void NinjaHurt(Ninja* self, s32 time);
static void NinjaThrown(Ninja* self, s32 time);
static void NinjaHeld(Ninja* self, s32 time);
static void NinjaHeldLong(Ninja* self, s32 time);
static void fn_7F0BFDD4(Ninja* self, s32 time);
static void NinjaGuard(Ninja* self, s32 time);

static void NinjaLook(Ninja* self) {
    Vec4 way;

    VecSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
    way.y = 0.0f;
    self->mSnakeYaw = VecYaw(&way);
    self->mSnakeDistance = VecLength(&way);
    self->x27c8_ = 0;
    if (gFrames % 8 == 0) {
        if (fn_7F10B744(self->mControl.mMap, &gSnakePosition, &self->mControl.mPosition, 15, 0x20, 0)) {
            self->x27c8_ = 0;
        } else {
            self->x27c8_ = 1;
        }
    }
}

void NinjaFrame(Ninja* self) {
    NinjaLook(self);
    fn_7F0C2CDC(self);
    NinjaThink(self);
    NinjaDo(self);
    NinjaRunTasks(self);
}

/* The force of a hit; what it takes from Snake's side is x16_, see TargetDamage. */
#define SET_FORCE(n)                                    \
    attack->mDamage->mForce = self->mWeak[n];           \
    attack->mDamage->x16_ = -self->mWeak[n]

void NinjaTargetFunc(Target* attack, Target* target, void* data) {
    Ninja* self = data;

    if (target->mHit & 1) {
        self->mHit = target->mKind;
        self->mTarget.mFlags = 0x10;
        self->mHurtKind = attack->mKind;
        if (attack->mKind & kHitShots) {
            attack->mDamage->x00_ = lbl_7F493220;
            if (gState->mWeapon == 1 || gState->mWeapon == 2 || gState->mWeapon == 3 || gState->mWeapon == 18) {
                SET_FORCE(3);
            } else {
                SET_FORCE(0);
            }
            NinjaSetAct(self, NinjaHurt);
            self->mHits++;
        } else if (attack->mKind & kHitBlast) {
            if (gState->mWeapon == 6) {
                SET_FORCE(2);
            } else {
                SET_FORCE(1);
            }
            NinjaSetAct(self, NinjaThrown);
            self->mHits++;
        } else if (attack->mKind & kHitBullets) {
            attack->mDamage->x00_ = lbl_7F493220;
            SET_FORCE(0);
            self->mHits++;
            if (self->x2824_) {
                NinjaSetAct(self, NinjaHurt);
            } else {
                attack->mDamage->mForce = 0;
                attack->mDamage->x16_ = 0;
                NinjaSetAct(self, NinjaGuard);
            }
        } else if (attack->mKind & kHitHard) {
            if (self->x2824_) {
                SET_FORCE(1);
                NinjaSetAct(self, NinjaThrown);
            } else {
                attack->mDamage->mForce = 0;
                attack->mDamage->x16_ = 0;
                self->mSafeTime = 60;
                NinjaSetAct(self, NinjaStand);
            }
        }
        TargetHurt(attack, target);
        TargetForget(target);
    } else if (target->mHit & 2) {
        self->mTarget.mFlags = 0x10;
        self->mHit = kHitHold;
        if (attack->mKind & kHitHold) {
            self->mHurtKind = kHitHold;
            if (self->x2824_) {
                NinjaSetAct(self, NinjaHeldLong);
            } else {
                NinjaSetAct(self, NinjaHeld);
            }
        }
        TargetForget(target);
    }
}

static void NinjaSetEye(Ninja* self, s32 light, s32 frames) {
    self->mEyeFrames = frames;
    self->mEyeLight = light;
    ActorSend(self->mEye, 2, (s32)&self->mEyeTime);
}

static void NinjaAttackFunc(Target* attack, Target* target, void* data) {
    Ninja* self = data;

    if (target->mHit & 1) {
        self->mHasHit = 1;
    }
}

/* Rings that spread on the ground around him. */

static void NinjaRingByDifficulty(Ninja* self) {
    Matrix at = {0};

    at.mRow[3].x = self->mControl.mPosition.x;
    at.mRow[3].y = 20.0f;
    at.mRow[3].z = self->mControl.mPosition.z;
    switch (gState->mDifficulty) {
    case 30:
        fn_7F0CB158(&at, 200, 100, 150, 20);
        break;
    case 40:
    case 50:
        fn_7F0CB158(&at, 200, 100, 200, 20);
        break;
    default:
        fn_7F0CB158(&at, 200, 100, 100, 20);
        break;
    }
}

static void NinjaRingSmall(Ninja* self) {
    Matrix at = {0};

    at.mRow[3].x = self->mControl.mPosition.x;
    at.mRow[3].y = 20.0f;
    at.mRow[3].z = self->mControl.mPosition.z;
    fn_7F0CB158(&at, 200, 100, 100, 20);
}

static void NinjaRingBig(Ninja* self) {
    Matrix at = {0};

    at.mRow[3].x = self->mControl.mPosition.x;
    at.mRow[3].y = 20.0f;
    at.mRow[3].z = self->mControl.mPosition.z;
    fn_7F0CB158(&at, 400, 400, 200, 20);
}

/* Starts what mAction asks for. 0: it asks for nothing. */
static s32 NinjaBegin(Ninja* self) {
    switch ((u32)self->mAction) {
    case 1:
        NinjaSetAct(self, NinjaJump);
        return 1;
    case 2:
        NinjaSetAct(self, NinjaJump2);
        return 1;
    case 3:
        NinjaSetAct(self, NinjaJump3);
        return 1;
    case 4:
        NinjaSetAct(self, NinjaJump4);
        return 1;
    case 5:
        NinjaSetAct(self, NinjaVanish);
        return 1;
    case 6:
        NinjaSetAct(self, NinjaVanish2);
        return 1;
    case 7:
        NinjaSetAct(self, fn_7F0BDB38);
        return 1;
    case 8:
        NinjaSetAct(self, fn_7F0BDBF4);
        return 1;
    case 9:
        NinjaSetAct(self, fn_7F0BDC9C);
        return 1;
    case 21:
        NinjaSetAct(self, fn_7F0BDD44);
        return 1;
    case 10:
        NinjaSetAct(self, fn_7F0BDEB4);
        return 1;
    case 22:
        NinjaSetAct(self, fn_7F0BE0EC);
        return 1;
    case 23:
        NinjaSetAct(self, fn_7F0BE17C);
        return 1;
    case 24:
        NinjaSetAct(self, fn_7F0BE310);
        return 1;
    case 12:
        NinjaSetAct(self, NinjaStrike);
        return 1;
    case 13:
        NinjaSetAct(self, NinjaStrike2);
        return 1;
    case 14:
        NinjaSetAct(self, NinjaStrike3);
        return 1;
    case 15:
        NinjaSetAct(self, NinjaStrike4);
        return 1;
    case 16:
        NinjaSetAct(self, NinjaStrike5);
        return 1;
    case 17:
        NinjaSetAct(self, NinjaStrike6);
        return 1;
    case 18:
        NinjaSetAct(self, NinjaStrikeJump);
        return 1;
    case 19:
        NinjaSetAct(self, NinjaStrike7);
        return 1;
    case 20:
        NinjaSetAct(self, NinjaSpin);
        return 1;
    case 25:
        NinjaSetAct(self, fn_7F0BFDD4);
        return 1;
    case 26:
        NinjaSetAct(self, fn_7F0BE448);
        return 1;
    case 27:
        NinjaSetAct(self, fn_7F0BE55C);
        return 1;
    case 28:
        NinjaSetAct(self, fn_7F0BE648);
        return 1;
    case 29:
        NinjaSetAct(self, fn_7F0BE7D8);
        return 1;
    case 30:
        NinjaSetAct(self, fn_7F0BE738);
        return 1;
    }
    return 0;
}

/* The lower half of the kind of what hit him, -1: nothing did. */
static s32 NinjaTakeHit(Ninja* self) {
    Target* target = &self->mTarget;
    s32 kind;

    if ((s32)target->mHit & 1) {
        kind = target->mKind;
        TargetForget(target);
        return kind;
    }
    return -1;
}

static s32 NinjaWasHit(Ninja* self) {
    return self->mHit ? 1 : 0;
}

/* Puts his attack in front of him for this frame. */
static s32 NinjaAttack(Ninja* self, s32 which, s32 isKick) {
    Vec4 at;
    Vec4 place1 = {-200.0f, 200.0f, 200.0f, 0.0f};
    Vec4 place2 = {-200.0f, -500.0f, 400.0f, 0.0f};
    Vec4 place3 = {0.0f, -500.0f, 0.0f, 0.0f};
    Vec4 place4 = {0.0f, 0.0f, 0.0f, 0.0f};
    Vec4 place5 = {-200.0f, 200.0f, 600.0f, 0.0f};
    Vec4 size = {500.0f, 400.0f, 800.0f, 0.0f};
    Vec4 sizeRing = {3000.0f, 2000.0f, 3000.0f, 0.0f};
    Vec4 sizeEasy = {1000.0f, 2000.0f, 1000.0f, 0.0f};
    Vec4 sizeHard = {1500.0f, 2000.0f, 1500.0f, 0.0f};
    Vec4 sizeExtreme = {2000.0f, 2000.0f, 2000.0f, 0.0f};
    Vec4 sizeShort = {500.0f, 400.0f, 600.0f, 0.0f};
    Vec4 push = {5.0f, 0.0f, 50.0f, 0.0f};
    Target* attack;

    if (self->x4ec_) {
        return 0;
    }
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    attack = &self->mAttack;
    switch (which) {
    case 5:
        TargetInit(attack, 0x1004004, self->mControl.mMapBit, 1, &sizeRing, &lbl_7F493220);
        break;
    case 6:
        switch (gState->mDifficulty) {
        case 30:
            TargetInit(attack, 0x1004004, self->mControl.mMapBit, 1, &sizeHard, &lbl_7F493220);
            break;
        case 40:
        case 50:
            TargetInit(attack, 0x1004004, self->mControl.mMapBit, 1, &sizeExtreme, &lbl_7F493220);
            break;
        case 10:
        case 20:
        default:
            TargetInit(attack, 0x1004004, self->mControl.mMapBit, 1, &sizeEasy, &lbl_7F493220);
            break;
        }
        break;
    case 7:
        TargetInit(attack, 0x1004004, self->mControl.mMapBit, 1, &sizeShort, &lbl_7F493220);
        break;
    default:
        TargetInit(attack, 0x1004004, self->mControl.mMapBit, 1, &size, &lbl_7F493220);
        break;
    }
    TransformDirections(&push, &at, 1);
    TargetSetFunc(attack, NinjaAttackFunc, self);
    switch (which) {
    case 0:
        TargetSetDamage(attack, &self->mAttackDamage, 0, 255, 0, self->mForce[0], &at);
        TransformPoints(&place1, &at, 1);
        break;
    case 1:
        TargetSetDamage(attack, &self->mAttackDamage, 0, 255, 0, self->mForce[0], &at);
        TransformPoints(&place2, &at, 1);
        break;
    case 2:
        TargetSetDamage(attack, &self->mAttackDamage, 0, 255, 0, self->mForce[2], &at);
        TransformPoints(&place3, &at, 1);
        break;
    case 3:
        TargetSetDamage(attack, &self->mAttackDamage, 0, 255, 0, self->mForce[1], &at);
        TransformPoints(&place1, &at, 1);
        break;
    case 4:
        TargetSetDamage(attack, &self->mAttackDamage, 0, 255, 0, self->mForce[1], &at);
        TransformPoints(&place2, &at, 1);
        break;
    case 5:
    case 6:
        TargetSetDamage(attack, &self->mAttackDamage, 0, 255, 0, self->mForce[3], &at);
        TransformPoints(&place4, &at, 1);
        break;
    case 7:
        TargetSetDamage(attack, &self->mAttackDamage, 0, 255, 0, self->mForce[1], &at);
        TransformPoints(&place5, &at, 1);
        break;
    default:
        TargetSetDamage(attack, &self->mAttackDamage, 0, 255, 0, 5, &at);
        TransformPoints(&place2, &at, 1);
        break;
    }
    TargetSetMatrix(attack, &self->mBody.mObject->mMatrix, gCurrentMap);
    attack->mPosition = at;
    if (isKick) {
        TargetSetKind(attack, 0x1000000100000000ULL);
    } else {
        TargetSetKind(attack, 0x1000100100000000ULL);
    }
    if (!lbl_805618C8) {
        TargetAdd(attack);
    }
    lbl_805618C8++;
    return 0;
}

static Vec4 sSparkColor = {32.0f, 100.0f, 190.0f, 64.0f};
static Vec4 sSparkPlace = {0.0f, 25.0f, 0.0f, 0.0f};

/* A spark from one of his parts to the next, now and then. 1: it is one that is heard. */
static s32 NinjaSpark(Body* body) {
    Vec4 middle;
    Vec4 off;
    s32 isHeard = 0;
    Vec4* from;
    Vec4* to;

    if (gFrames % 16 == 0) {
        switch (RandomUnsigned(8)) {
        case 0:
            from = &body->mObject->mParts[5].mMatrix.mRow[3];
            to = &body->mObject->mParts[2].mMatrix.mRow[3];
            MatrixApply(&body->mObject->mParts[5].mMatrix, &sSparkPlace, &off);
            isHeard = 1;
            break;
        case 1:
            from = &body->mObject->mParts[11].mMatrix.mRow[3];
            to = &body->mObject->mParts[12].mMatrix.mRow[3];
            MatrixApply(&body->mObject->mParts[11].mMatrix, &sSparkPlace, &off);
            isHeard = 1;
            break;
        case 2:
            from = &body->mObject->mParts[8].mMatrix.mRow[3];
            to = &body->mObject->mParts[9].mMatrix.mRow[3];
            MatrixApply(&body->mObject->mParts[8].mMatrix, &sSparkPlace, &off);
            isHeard = 0;
            break;
        case 3:
            from = &body->mObject->mParts[9].mMatrix.mRow[3];
            to = &body->mObject->mParts[10].mMatrix.mRow[3];
            MatrixApply(&body->mObject->mParts[9].mMatrix, &sSparkPlace, &off);
            isHeard = 0;
            break;
        case 4:
            from = &body->mObject->mParts[0].mMatrix.mRow[3];
            to = &body->mObject->mParts[11].mMatrix.mRow[3];
            MatrixApply(&body->mObject->mParts[0].mMatrix, &sSparkPlace, &off);
            isHeard = 0;
            break;
        default:
            return 0;
        }
        PSVEC4Subtract(from, to, &middle);
        PSVEC4Scale(&middle, &middle, 0.5f);
        PSVEC4Add(&middle, to, &middle);
        PSVEC4Add(&middle, &off, &middle);
        fn_7F188BE8(from, &middle, to, 10.0f, 1.0f, &sSparkColor, 0, 8);
    }
    return isHeard;
}

static void NinjaStand(Ninja* self, s32 time) {
    TargetAddFlags(&self->mTarget, 0x4017);
    if (time == 0) {
        NinjaPlay(self, 0, 4);
    }
    if (!NinjaWasHit(self)) {
        if (NinjaBegin(self)) {
            NinjaStopAct2(self);
        } else if (self->mTurnTo >= 0) {
            NinjaSetAct(self, NinjaWalk);
        }
    }
}

/* Two places of the room; everywhere else a walk sets mStuck to 1 (what the places are for is a guess: gaps between the walls). */
static s32 NinjaIsInGap(Vec4* at) {
    if (at->x > 5000.0f && at->x < 5750.0f && at->z > -500.0f && at->z < 6000.0f) {
        return 1;
    }
    if (at->x > -3250.0f && at->x < 2500.0f && at->z > -250.0f && at->z < 250.0f) {
        return 1;
    }
    return 0;
}

static void NinjaWalk(Ninja* self, s32 time) {
    Control* control;
    s32 yaw;

    if (self->x27d4_ != 3) {
        TargetAddFlags(&self->mTarget, 0x4017);
    }
    yaw = self->mTurnTo;
    control = &self->mControl;
    if (time == 0) {
        switch (self->x27d4_) {
        case 1:
            if (self->x51c_ == 1) {
                NinjaPlay(self, 2, 4);
            } else {
                NinjaPlay(self, 1, 4);
            }
            break;
        case 0:
            NinjaPlay(self, 3, 4);
            break;
        case 2:
            NinjaPlay(self, 8, 4);
            break;
        case 3:
            NinjaPlay(self, 4, 4);
            break;
        }
    }
    switch (self->mMotion) {
    case 3:
        if (self->x27d4_ == 1) {
            if (self->x51c_ == 1) {
                NinjaPlay(self, 2, 4);
            } else {
                NinjaPlay(self, 1, 4);
            }
        } else if (self->x27d4_ == 2) {
            NinjaPlay(self, 8, 4);
        }
        break;
    case 1:
    case 2:
        if (self->x27d4_ == 0) {
            NinjaPlay(self, 3, 4);
        } else if (self->x27d4_ == 2) {
            NinjaPlay(self, 8, 4);
        }
        break;
    case 8:
        if (self->x27d4_ == 0) {
            NinjaPlay(self, 3, 4);
        } else if (self->x27d4_ == 1) {
            NinjaPlay(self, 1, 4);
        }
        break;
    }
    if (!NinjaWasHit(self)) {
        if (NinjaBegin(self)) {
            NinjaStopAct2(self);
        } else if (yaw < 0) {
            NinjaSetAct(self, NinjaStand);
            NinjaStopAct2(self);
        } else {
            if (self->mBody.mObject->x60_ == 0) {
                control->mRotation.y = yaw;
                control->mTurn.y = yaw;
            } else {
                control->mTurn.y = yaw;
            }
            if (!NinjaIsInGap(&control->mPosition)) {
                self->mStuck = 1;
            }
        }
    }
}

/* His way to mGoal while he is in the air. */
#define FLY_TO(goal)                                                                    \
    self->mControl.mStep.x = ((goal).x - self->mActFrom.x) / 18.0f;                       \
    self->mControl.mStep.z = ((goal).z - self->mActFrom.z) / 18.0f

static void NinjaJump(Ninja* self, s32 time) {
    s32 yaw = self->mTurnTo;
    s32 frame = FRAME();

    if (time == 0) {
        NinjaPlay(self, 5, 4);
        self->mActFrom = self->mControl.mPosition;
        self->mControl.mTurn.y = yaw;
        NinjaSetEye(self, 255, 60);
    }
    self->mEyeOn = 1;
    if (time == 52) {
        SOUND(0x77C);
        NinjaRingSmall(self);
    }
    if (time == 26) {
        SOUND(0x38);
    }
    if (time > 14) {
        self->mIsActive = 1;
    }
    if (MOTION_ENDED()) {
        NinjaSetAct(self, NinjaStand);
        self->mIsDone = 1;
        return;
    }
    if (time != 0) {
        if (frame >= 32 && frame <= 50) {
            FLY_TO(self->mGoal);
        } else if (frame == 51) {
            STAND_STILL();
        } else {
            STAND_STILL();
        }
    } else {
        STAND_STILL();
    }
    self->mControl.mPosition.y = self->mBody.mHeight;
    self->mControl.x9c_ = 0x40;
}

static void NinjaJump2(Ninja* self, s32 time) {
    s32 frame = FRAME();

    self->mIsActive = 1;
    if (time == 0) {
        NinjaPlay(self, 7, 4);
        self->mActFrom = self->mControl.mPosition;
        NinjaSetEye(self, 255, 60);
    }
    self->mEyeOn = 1;
    if (time == 36) {
        SOUND(0x77C);
        NinjaRingSmall(self);
    }
    if (time == 16) {
        SOUND(0x38);
    }
    if (MOTION_ENDED()) {
        NinjaSetAct(self, NinjaStand);
        self->mIsDone = 1;
        return;
    }
    if (time != 0) {
        if (frame >= 32 && frame <= 50) {
            FLY_TO(self->mGoal);
        } else if (frame == 51) {
            STAND_STILL();
        } else {
            STAND_STILL();
        }
    } else {
        STAND_STILL();
    }
    self->mControl.mPosition.y = self->mBody.mHeight;
    self->mControl.x9c_ = 0x40;
}

static void NinjaJump3(Ninja* self, s32 time) {
    s32 frame = FRAME();

    self->mIsActive = 1;
    if (time == 0) {
        NinjaPlay(self, 6, 4);
        self->mActFrom = self->mControl.mPosition;
        NinjaSetEye(self, 255, 60);
    }
    self->mEyeOn = 1;
    if (time == 36) {
        SOUND(0x77C);
        NinjaRingSmall(self);
    }
    if (time == 16) {
        SOUND(0x38);
    }
    if (MOTION_ENDED()) {
        NinjaSetAct(self, NinjaStand);
        self->mIsDone = 1;
        return;
    }
    if (time != 0) {
        if (frame >= 32 && frame <= 50) {
            FLY_TO(self->mGoal);
        } else if (frame == 51) {
            STAND_STILL();
        } else {
            STAND_STILL();
        }
    } else {
        STAND_STILL();
    }
    self->mControl.mPosition.y = self->mBody.mHeight;
    self->mControl.x9c_ = 0x40;
}

static void NinjaJump4(Ninja* self, s32 time) {
    s32 frame = FRAME();

    self->mIsActive = 1;
    if (time == 0) {
        NinjaPlay(self, 20, 4);
        self->mActFrom = self->mControl.mPosition;
        NinjaSetEye(self, 255, 60);
    }
    self->mEyeOn = 1;
    if (time == 34) {
        SOUND(0x77C);
        NinjaRingSmall(self);
    }
    if (time == 80) {
        SOUND(0x77C);
        NinjaRingSmall(self);
    }
    if (time == 34) {
        SOUND(0x778);
    }
    if (time == 16 || time == 56) {
        SOUND(0x38);
    }
    if (MOTION_ENDED()) {
        NinjaSetAct(self, NinjaStand);
        self->mIsDone = 1;
        return;
    }
    if (frame >= 7 && frame <= 25) {
        FLY_TO(self->mGoal);
    } else if (frame == 26) {
        STAND_STILL();
    } else {
        STAND_STILL();
    }
    self->mControl.mPosition.y = self->mBody.mHeight;
    self->mControl.x9c_ = 0x40;
}

/* He jumps out of sight, and comes down at mGoal. */
static void NinjaVanish(Ninja* self, s32 time) {
    s32 yaw = self->mTurnTo;

    if (time == 0) {
        NinjaPlay(self, 5, 4);
        self->mActFrom = self->mControl.mPosition;
        self->mControl.mTurn.y = yaw;
        NinjaSetEye(self, 255, 60);
    }
    self->mEyeOn = 1;
    if (NinjaWasHit(self)) {
        return;
    }
    if (time == 1) {
        SOUND(0x77C);
    }
    if (time == 70) {
        SOUND(0x77C);
        NinjaRingSmall(self);
    }
    if (time == 6 || time == 60) {
        SOUND(0x77B);
    }
    if (MOTION_ENDED()) {
        NinjaSetAct(self, NinjaStand);
        self->mIsDone = 1;
        return;
    }
    if (time < 69) {
        self->mFlags |= 2;
        self->mSwordShown = 0;
        if (time == 9) {
            OBJECT_HIDE(self->mBody);
        }
        if (time == 65) {
            OBJECT_SHOW(self->mBody);
        }
    }
    if (NinjaBegin(self)) {
        return;
    }
    if (time == 39) {
        self->mControl.mPosition.x = self->mGoal.x;
        self->mControl.mPosition.z = self->mGoal.z;
    }
    if ((time >= 7 && time <= 15) || (time >= 56 && time <= 65)) {
        self->mControl.mPosition.y = 2.0f * self->mBody.mHeight + self->mControl.mGround;
    } else if (time > 15 && time < 56) {
        self->mControl.mPosition.y = 6000.0f;
        self->mControl.mStep.y = 0.0f;
    } else {
        self->mControl.mPosition.y = self->mBody.mHeight + self->mControl.mGround;
    }
    if (time > 66) {
        TargetAddFlags(&self->mTarget, 0x4017);
    }
    STAND_STILL();
}

static void NinjaVanish2(Ninja* self, s32 time) {
    self->mIsActive = 1;
    if (time == 0) {
        NinjaPlay(self, 5, 4);
        self->mActFrom = self->mControl.mPosition;
        NinjaSetEye(self, 255, 60);
    }
    self->mEyeOn = 1;
    if (time == 14) {
        SOUND(0x77C);
    }
    if (time == 52) {
        SOUND(0x77C);
        NinjaRingSmall(self);
    }
    if (time == 26) {
        SOUND(0x77B);
    }
    if (MOTION_ENDED()) {
        self->mIsDone = 1;
        NinjaSetAct(self, NinjaStand);
        return;
    }
    if (time > 12 && time < 58) {
        self->mFlags |= 2;
        if (time == 18) {
            OBJECT_HIDE(self->mBody);
        }
        if (time == 50) {
            OBJECT_SHOW(self->mBody);
        }
    }
    if (time == 30) {
        self->mControl.mPosition.x = self->mGoal.x;
        self->mControl.mPosition.z = self->mGoal.z;
    }
    if (time >= 18 && time <= 50) {
        self->mControl.mPosition.y = 2.0f * self->mBody.mHeight + self->mControl.mGround;
    } else {
        self->mControl.mPosition.y = self->mBody.mHeight + self->mControl.mGround;
    }
    STAND_STILL();
}

static void fn_7F0BDB38(Ninja* self, s32 time) {
    s32 kind;

    if (time == 0) {
        NinjaPlay(self, 8, 4);
    }
    if (self->mTurnTo >= 0) {
        self->mControl.mTurn.y = self->mTurnTo;
    }
    kind = NinjaTakeHit(self);
    if (kind > 0) {
        if (kind & 0x0000030310000000LL) {
            SOUND(0x77D);
        }
    }
    if (self->mAction != 7) {
        NinjaSetAct(self, NinjaStand);
    }
    TargetAddFlags(&self->mTarget, 0x4017);
}

static void fn_7F0BDBF4(Ninja* self, s32 time) {
    TargetAddFlags(&self->mTarget, 0x4017);
    if (time == 0) {
        NinjaPlay(self, 9, 4);
    }
    if (!NinjaWasHit(self)) {
        if (self->mTurnTo >= 0) {
            self->mControl.mTurn.y = self->mTurnTo;
        }
        if (self->mAction != 8) {
            if (NinjaBegin(self)) {
                NinjaStopAct2(self);
            } else {
                NinjaSetAct(self, NinjaStand);
            }
        }
    }
}

static void fn_7F0BDC9C(Ninja* self, s32 time) {
    TargetAddFlags(&self->mTarget, 0x4017);
    if (time == 0) {
        NinjaPlay(self, 8, 4);
    }
    if (!NinjaWasHit(self)) {
        if (self->mTurnTo >= 0) {
            self->mControl.mTurn.y = self->mTurnTo;
        }
        if (self->mAction != 9) {
            if (NinjaBegin(self)) {
                NinjaStopAct2(self);
            } else {
                NinjaSetAct(self, NinjaStand);
            }
        }
    }
}

/* His eye goes bright and darker again. */
#define EYE_FLICKER()                                       \
    self->mEyeTime = rand() % 10 + 10;               \
    if (self->mEyeLight == 255) {                           \
        NinjaSetEye(self, rand() % 129 + 100, 10);   \
    } else {                                                \
        NinjaSetEye(self, 255, 10);                         \
    }

/* the same without a pattern */
#define EYE_FLICKER_WILD()                              \
    self->mEyeTime--;                                   \
    if (self->mEyeTime == 0) {                          \
        self->mEyeTime = rand() % 5 + 5;         \
        NinjaSetEye(self, rand() % 255, 4);      \
    }

static void fn_7F0BDD44(Ninja* self, s32 time) {
    if (time == 0) {
        NinjaPlay(self, 31, 4);
        self->mEyeTime = 1;
    }
    self->mSwordShown = 2;
    if ((time > 0 && time < 14) || (time > 38 && time < 72) || (time > 200 && time < 212)) {
        self->mIsActive = 1;
    }
    if (time >= 0 && time < 155) {
        self->mEyeOn = 1;
    }
    self->mEyeTime--;
    if (self->mEyeTime == 0) {
        EYE_FLICKER();
    }
    if (time == 44 || time == 60 || time == 200) {
        SoundPlay(0, 63, 0x777);
    }
    if (!NinjaBegin(self)) {
        if (MOTION_ENDED()) {
            NinjaSetAct(self, NinjaStand);
        }
    }
}

/* He throws the sword away, and appears first. */
static void fn_7F0BDEB4(Ninja* self, s32 time) {
    self->mIsActive = 0;
    if (time == 0) {
        NinjaPlay(self, 31, 4);
        self->mEyeTime = 1;
        OBJECT_SHOW(self->mBody);
    }
    if (self->mTurnTo >= 0) {
        self->mControl.mTurn.y = self->mTurnTo;
    }
    if ((time >= 40 && time < 230) || (time >= 280 && time < 445) || (time > 465 && time < 595) || (time >= 620 && time < 785)) {
        self->mEyeOn = 1;
    }
    self->mEyeTime--;
    if (time == 280) {
        self->mEyeTime = 50;
        NinjaSetEye(self, 255, 50);
    } else if (self->mEyeTime == 0) {
        EYE_FLICKER();
    }
    if ((time > 365 && time < 434) || ((time > 601) & (time < 814))) {
        self->mIsActive = 1;
    }
    if (time == 365 || time == 395) {
        SoundPlay(0, 63, 0x777);
        self->mSwordShown = 2;
    }
    if (time == 410) {
        SoundPlay(0, 63, 0x776);
        self->x51c_ = 1;
    }
    if (!NinjaBegin(self)) {
        if (MOTION_ENDED()) {
            NinjaSetAct(self, NinjaStand);
        }
        if (time < 20) {
            self->mFlags |= 2;
            self->mSwordShown = 0;
        }
    }
}

static void fn_7F0BE0EC(Ninja* self, s32 time) {
    if (time == 0) {
        NinjaPlay(self, 27, 4);
        NinjaSetEye(self, 255, 60);
    }
    self->mEyeOn = 1;
    if (self->mAction != 22) {
        if (NinjaBegin(self)) {
            return;
        }
        NinjaSetAct(self, NinjaStand);
    }
    STAND_STILL();
}

static void fn_7F0BE17C(Ninja* self, s32 time) {
    if (time == 0) {
        OBJECT_SHOW(self->mBody);
        NinjaPlay(self, 28, 4);
        self->mEyeTime = 1;
    }
    self->mSparks = 1;
    self->mTurnTo = (self->mSnakeYaw + 2048) % 4096;
    self->mControl.mTurn.y = self->mTurnTo;
    if ((time >= 58 && time < 150) || (time >= 210 && time < 400)) {
        self->mEyeOn = 1;
    }
    self->mEyeTime--;
    if (self->mEyeTime == 0) {
        EYE_FLICKER();
    }
    if (self->mAction != 23) {
        if (!NinjaBegin(self)) {
            NinjaSetAct(self, NinjaStand);
        }
        return;
    }
    if (time > 210 && time < 270) {
        self->mIsActive = 1;
    }
    if (time < 20 || time > 400) {
        self->mFlags |= 2;
    }
    TargetAddFlags(&self->mTarget, 0x4017);
}

static void fn_7F0BE310(Ninja* self, s32 time) {
    if (time == 0) {
        OBJECT_SHOW(self->mBody);
        NinjaPlay(self, 29, 4);
        self->mEyeTime = 1;
    }
    self->mSparks = 1;
    if ((time >= 60 && time < 160) || (time >= 280 && time < 430)) {
        self->mEyeOn = 1;
    }
    self->mEyeTime--;
    if (self->mEyeTime == 0) {
        EYE_FLICKER();
    }
    if (self->mAction != 24) {
        if (!NinjaBegin(self)) {
            NinjaSetAct(self, NinjaStand);
        }
        return;
    }
    TargetAddFlags(&self->mTarget, 0x4017);
}

static void fn_7F0BE448(Ninja* self, s32 time) {
    if (time == 0) {
        NinjaPlay(self, 32, 4);
        SoundPlay(0, 63, 0x7D8);
        self->mEyeTime = 1;
    }
    self->mEyeOn = 1;
    EYE_FLICKER_WILD();
    if (NinjaWasHit(self)) {
        return;
    }
    self->mSparks = 1;
    if (self->mAction != 26) {
        if (NinjaBegin(self)) {
            return;
        }
        NinjaSetAct(self, NinjaStand);
    }
    STAND_STILL();
    TargetAddFlags(&self->mTarget, 0x4017);
}

static void fn_7F0BE55C(Ninja* self, s32 time) {
    if (time == 0) {
        NinjaPlay(self, 27, 4);
        self->mEyeTime = 1;
    }
    self->mEyeOn = 1;
    EYE_FLICKER_WILD();
    self->mSparks = 1;
    if (self->mAction != 27) {
        if (NinjaBegin(self)) {
            return;
        }
        self->mSafeTime = 60;
        NinjaSetAct(self, NinjaStand);
    }
    STAND_STILL();
}

/* These two: lightning around him. */
static void fn_7F0BE648(Ninja* self, s32 time) {
    if (time == 0) {
        NinjaPlay(self, 33, 4);
        NinjaAttack(self, 5, 0);
        NinjaRingBig(self);
        NinjaSetEye(self, 255, 60);
    }
    self->mEyeOn = 1;
    if (time % 4 == 0) {
        SOUND(0x779);
        NinjaRingByDifficulty(self);
    }
    self->mSparks = 2;
    if (self->mAction != 28) {
        if (NinjaBegin(self)) {
            return;
        }
        NinjaSetAct(self, NinjaStand);
    }
    NinjaAttack(self, 6, 0);
    STAND_STILL();
}

static void fn_7F0BE738(Ninja* self, s32 time) {
    if (time == 0) {
        NinjaPlay(self, 34, 4);
    }
    if (NinjaWasHit(self)) {
        return;
    }
    self->mSparks = 1;
    if (self->mAction != 30) {
        if (NinjaBegin(self)) {
            return;
        }
        NinjaSetAct(self, NinjaStand);
    }
    STAND_STILL();
    TargetAddFlags(&self->mTarget, 0x4017);
}

static void fn_7F0BE7D8(Ninja* self, s32 time) {
    if (time == 0) {
        NinjaPlay(self, 33, 4);
        NinjaSetEye(self, 255, 60);
    }
    self->mEyeOn = 1;
    if (NinjaWasHit(self)) {
        return;
    }
    if (time % 4 == 0) {
        SOUND(0x779);
        NinjaRingByDifficulty(self);
    }
    if (self->mAction != 29) {
        if (NinjaBegin(self)) {
            return;
        }
        NinjaSetAct(self, NinjaStand);
    }
    NinjaAttack(self, 6, 0);
    STAND_STILL();
    TargetAddFlags(&self->mTarget, 0x4017);
}

/* What all his strikes begin with, */
#define STRIKE_BEGIN(motion)                            \
    self->mHasHit = 0;                                  \
    NinjaPlay(self, motion, 4);                         \
    self->mControl.mRotation.y = self->mSnakeYaw;       \
    self->mControl.mTurn.y = self->mSnakeYaw;           \
    self->mHitSound = 1;                                \
    NinjaSetEye(self, 255, 60)

/* the sound when one hits, */
#define STRIKE_SOUND(number)                    \
    if (self->mHasHit && self->mHitSound) {     \
        SOUND(number);                          \
        self->mHitSound = 0;                    \
    }

/* and how he goes after Snake with it. */
#define STRIKE_STEP()                                                       \
    switch (gState->mDifficulty) {                                          \
    case 10:                                                                \
    case 20:                                                                \
    case 30:                                                                \
        self->mControl.mStep.x = 2.0f * self->mControl.mStep.x;             \
        self->mControl.mStep.z = 2.0f * self->mControl.mStep.z;             \
        break;                                                              \
    case 40:                                                                \
        self->mControl.mStep.x = 3.0f * self->mControl.mStep.x / 2.0f;      \
        self->mControl.mStep.z = 3.0f * self->mControl.mStep.z / 2.0f;      \
        if (time % 4 == 0) {                                                \
            self->mControl.mTurn.y = self->mSnakeYaw;                       \
        }                                                                   \
        break;                                                              \
    case 50:                                                                \
        self->mControl.mStep.x = 2.0f * self->mControl.mStep.x;             \
        self->mControl.mStep.z = 2.0f * self->mControl.mStep.z;             \
        self->mControl.mTurn.y = self->mSnakeYaw;                           \
        break;                                                              \
    }

static void NinjaStrike(Ninja* self, s32 time) {
    self->mSwordShown = 2;
    if (time == 0) {
        STRIKE_BEGIN(10);
    }
    self->mEyeOn = 1;
    if (NinjaWasHit(self)) {
        return;
    }
    if (time == 6) {
        SOUND(0x51);
    }
    if (time == 10) {
        SOUND(0x777);
    }
    if (time == 32) {
        SOUND(0x51);
    }
    if (time > 8 && time < 40) {
        self->mIsActive = 1;
        NinjaAttack(self, 0, 1);
    }
    STRIKE_SOUND(0x774);
    if (MOTION_ENDED()) {
        if (self->x51c_ == 1) {
            SoundPlay(0, 63, 0x776);
        }
        NinjaSetAct(self, NinjaStand);
        self->mIsDone = 1;
        self->mHasHit = 0;
        return;
    }
    TargetAddFlags(&self->mTarget, 0x4017);
    STRIKE_STEP();
}

static void NinjaStrike2(Ninja* self, s32 time) {
    self->mSwordShown = 2;
    if (time == 0) {
        STRIKE_BEGIN(11);
    }
    self->mEyeOn = 1;
    if (NinjaWasHit(self)) {
        return;
    }
    if (time == 12 || time == 34) {
        SOUND(0x777);
    }
    if (time > 12 && time < 60) {
        self->mIsActive = 1;
        NinjaAttack(self, 0, 1);
    }
    STRIKE_SOUND(0x774);
    if (MOTION_ENDED()) {
        if (self->x51c_ == 1) {
            SoundPlay(0, 63, 0x776);
        }
        NinjaSetAct(self, NinjaStand);
        self->mIsDone = 1;
        self->mHasHit = 0;
        return;
    }
    TargetAddFlags(&self->mTarget, 0x4017);
}

static void NinjaStrike3(Ninja* self, s32 time) {
    TargetAddFlags(&self->mTarget, 0x4017);
    if (time == 0) {
        STRIKE_BEGIN(12);
    }
    self->mEyeOn = 1;
    if (NinjaWasHit(self)) {
        return;
    }
    if (time == 17 || time == 54 || time == 85) {
        SOUND(0x38);
    }
    if (time > 17 && time < 29) {
        self->mIsActive = 1;
        NinjaAttack(self, 3, 0);
    }
    if (time > 54 && time < 72) {
        self->mIsActive = 1;
        NinjaAttack(self, 3, 0);
    }
    if (time > 85 && time < 121) {
        self->mIsActive = 1;
        NinjaAttack(self, 4, 0);
    }
    STRIKE_SOUND(0x34);
    if (MOTION_ENDED()) {
        self->mHasHit = 0;
        NinjaSetAct(self, NinjaStand);
        self->mIsDone = 1;
    }
}

static void NinjaStrike4(Ninja* self, s32 time) {
    if (time == 0) {
        STRIKE_BEGIN(13);
    }
    self->mEyeOn = 1;
    if (NinjaWasHit(self)) {
        return;
    }
    if (time == 22 || time == 68 || time == 100) {
        SOUND(0x38);
    }
    if (time > 22 && time < 49) {
        self->mIsActive = 1;
        NinjaAttack(self, 3, 0);
    }
    if (time > 68 && time < 102) {
        self->mIsActive = 1;
        NinjaAttack(self, 7, 0);
    }
    STRIKE_SOUND(0x34);
    if (MOTION_ENDED()) {
        self->mHasHit = 0;
        NinjaSetAct(self, NinjaStand);
        self->mIsDone = 1;
        return;
    }
    TargetAddFlags(&self->mTarget, 0x4017);
    STRIKE_STEP();
}

static void NinjaStrike5(Ninja* self, s32 time) {
    if (time == 0) {
        STRIKE_BEGIN(14);
    }
    self->mEyeOn = 1;
    if (NinjaWasHit(self)) {
        return;
    }
    if (time == 26) {
        SOUND(0x38);
    }
    if (time > 26 && time < 42) {
        self->mIsActive = 1;
        NinjaAttack(self, 0, 0);
    }
    STRIKE_SOUND(0x34);
    if (MOTION_ENDED()) {
        self->mHasHit = 0;
        NinjaSetAct(self, NinjaStand);
        self->mIsDone = 1;
        return;
    }
    TargetAddFlags(&self->mTarget, 0x4017);
}

static void NinjaStrike6(Ninja* self, s32 time) {
    if (time == 0) {
        STRIKE_BEGIN(15);
    }
    self->mEyeOn = 1;
    if (time == 12) {
        SOUND(0x778);
    }
    if (time == 20) {
        SOUND(0x39);
    }
    if (time == 48) {
        SOUND(0x77C);
    }
    if (time > 20 && time < 56) {
        NinjaAttack(self, 0, 0);
        self->mIsActive = 1;
    }
    STRIKE_SOUND(0x34);
    if (NinjaWasHit(self)) {
        return;
    }
    if (MOTION_ENDED()) {
        self->mHasHit = 0;
        NinjaSetAct(self, NinjaStand);
        self->mIsDone = 1;
        return;
    }
    TargetAddFlags(&self->mTarget, 0x4017);
    STRIKE_STEP();
}

/* He comes down where Snake is. */
static void NinjaStrikeJump(Ninja* self, s32 time) {
    s32 frame = FRAME();
    s32 last;

    if (time == 0) {
        self->mHasHit = 0;
        NinjaPlay(self, 16, 4);
        self->mActFrom = self->mControl.mPosition;
        self->mControl.mTurn.y = self->mControl.mRotation.y = self->mSnakeYaw;
        self->mHitSound = 1;
        NinjaSetEye(self, 255, 60);
    }
    self->mEyeOn = 1;
    if (NinjaWasHit(self)) {
        return;
    }
    switch (gState->mDifficulty) {
    case 10:
    case 20:
    case 30:
        last = 130;
        break;
    case 40:
    case 50:
        last = 110;
        break;
    default:
        last = 130;
        break;
    }
    if (MOTION_ENDED() || time > last) {
        self->mHasHit = 0;
        self->mIsDone = 1;
        NinjaSetAct(self, NinjaStand);
        return;
    }
    if (time == 20) {
        SOUND(0x77B);
    }
    if (time == 78) {
        SOUND(0x39);
    }
    if (time == 85) {
        SOUND(0x77C);
        NinjaRingBig(self);
    }
    if (time > 20 && time < 43) {
        self->mIsActive = 1;
    }
    if (time > 85 && time < 92) {
        NinjaAttack(self, 2, 0);
    }
    STRIKE_SOUND(0x35);
    if (time != 0) {
        if (frame >= 32 && frame <= 50) {
            FLY_TO(gSnakePosition);
        } else if (frame == 51) {
            STAND_STILL();
        } else {
            TargetAddFlags(&self->mTarget, 0x4017);
            STAND_STILL();
        }
    }
    self->mControl.mPosition.y = self->mBody.mHeight;
}

static void NinjaStrike7(Ninja* self, s32 time) {
    if (time == 0) {
        STRIKE_BEGIN(17);
    }
    self->mEyeOn = 1;
    if (NinjaWasHit(self)) {
        return;
    }
    if (time == 32) {
        SOUND(0x38);
    }
    if (time >= 36 && time < 46) {
        self->mIsActive = 1;
        NinjaAttack(self, 0, 0);
    }
    STRIKE_SOUND(0x34);
    if (MOTION_ENDED()) {
        self->mHasHit = 0;
        NinjaSetAct(self, NinjaStand);
        self->mIsDone = 1;
        return;
    }
    TargetAddFlags(&self->mTarget, 0x4017);
}

static Angles sSpinTurn = {0, 0, 0, 0};

static void NinjaSpin(Ninja* self, s32 time) {
    Matrix at;

    if (time == 0) {
        NinjaPlay(self, 9, 4);
        NinjaSetEye(self, 255, 60);
    }
    self->mEyeOn = 1;
    self->mIsActive = 1;
    if (time < 300) {
        TransformSet(&PART(6));
        TransformTurn(&sSpinTurn);
        TransformGet(&at);          /* for an effect that is gone */
        SOUND(0x83F);
    }
    if (NinjaWasHit(self)) {
        return;
    }
    if (MOTION_ENDED()) {
        NinjaSetAct(self, NinjaStand);
        self->mIsDone = 1;
        return;
    }
    TargetAddFlags(&self->mTarget, 0x4017);
    self->mControl.mRotation.y += 128;
    self->mControl.mTurn.y += 128;
    STAND_STILL();
}

static void NinjaHurt(Ninja* self, s32 time) {
    Vec4 middle;
    Vec4 off;
    s32 part, next;
    Vec4* from;
    Vec4* to;

    self->mIsActive = 1;
    if (time == 0) {
        if ((gState->mWeapon == 1 || gState->mWeapon == 2 || gState->mWeapon == 3 || gState->mWeapon == 18) &&
            (self->mHurtKind & kHitShots)) {
            self->mLife -= self->mWeak[3];
        } else {
            self->mLife -= self->mWeak[0];
        }
        NinjaPlay(self, 18, 4);
        SOUND(0x773);
        if (self->mHurtKind & kHitShots) {
            SOUND(0x34);
        }
        self->mControl.mRotation.y = self->mSnakeYaw;
        self->mControl.mTurn.y = self->mSnakeYaw;
        part = rand() % 21;
        next = part + 2;
        if (next >= 21) {
            next -= 21;
        }
        from = &PART(part).mRow[3];
        to = &PART(next).mRow[3];
        MatrixApply(&PART(part), &sSparkPlace, &off);
        PSVEC4Subtract(from, to, &middle);
        PSVEC4Scale(&middle, &middle, 0.5f);
        PSVEC4Add(&middle, to, &middle);
        PSVEC4Add(&middle, &off, &middle);
        fn_7F188BE8(from, &middle, to, 10.0f, 1.0f, &sSparkColor, 0, 8);
    }
    if (MOTION_ENDED()) {
        self->mIsDone = 1;
        self->mHits = 0;
        self->mSafeTime = 60;
        NinjaSetAct(self, NinjaStand);
    }
    if (self->mHits < 3 && time < 60) {
        TargetAddFlags(&self->mTarget, 0x4015);
    }
}

static void NinjaThrown(Ninja* self, s32 time) {
    if (time == 0) {
        if (gState->mWeapon == 6 && (self->mHurtKind & kHitBlast)) {
            self->mLife -= self->mWeak[2];
        } else {
            self->mLife -= self->mWeak[1];
        }
        NinjaPlay(self, 19, 4);
        SOUND(0x7D1);
        SOUND(0x34);
        self->mControl.mRotation.y = self->mSnakeYaw;
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (MOTION_ENDED()) {
        self->mIsDone = 1;
        self->mHits = 0;
        self->mSafeTime = 60;
        NinjaSetAct(self, NinjaStand);
    }
}

static void NinjaHeld(Ninja* self, s32 time) {
    if (time == 0) {
        NinjaPlay(self, 21, 4);
    }
    self->mIsActive = 1;
    if (time == 60) {
        SOUND(0x778);
    }
    if (time == 72) {
        SOUND(0x778);
    }
    if (time == 120) {
        SOUND(0x77C);
        NinjaRingSmall(self);
    }
    if (MOTION_ENDED()) {
        self->mTarget.mTouch->xc_ = 0;
        NinjaSetAct(self, NinjaStand);
        self->mIsDone = 1;
    }
}

static void NinjaHeldLong(Ninja* self, s32 time) {
    if (time == 0) {
        NinjaPlay(self, 22, 4);
    }
    if (time == 48) {
        SOUND(0x33);
    }
    if (time == 60) {
        NinjaPlay(self, 37, 4);
    }
    if (time == 120) {
        NinjaPlay(self, 38, 4);
    }
    if (MOTION_ENDED()) {
        self->mTarget.mTouch->xc_ = 0;
        NinjaSetAct(self, NinjaStand);
        self->mIsDone = 1;
    }
}

static void fn_7F0BFDD4(Ninja* self, s32 time) {
    if (time == 0) {
        NinjaPlay(self, 26, 4);
    }
    if (time == 120) {
        SOUND(0x33);
    }
    if (!NinjaBegin(self)) {
        if (MOTION_ENDED()) {
            self->mIsDone = 1;
            NinjaSetAct(self, NinjaStand);
        }
    }
}

/* His sword stops the bullets. */
static void NinjaGuard(Ninja* self, s32 time) {
    s32 motion;
    Control* control;

    TargetAddFlags(&self->mTarget, 0x4017);
    control = &self->mControl;
    self->mFlags &= ~2;
    self->mIsActive = 1;
    self->mSwordShown = 2;
    if (time == 0) {
        SoundPlayAt(0x77D, &control->mPosition, 1);
        NinjaSplinters(self, 6);
        self->mTarget.mDamage->mForce = 0;
        self->mTarget.mHit = 0;
        if (gFrames & 1) {
            NinjaPlay(self, 23, 0);
        } else {
            NinjaPlay(self, 24, 0);
        }
    }
    motion = self->mMotion;
    if ((s32)self->mTarget.mHit & 1) {
        self->mTarget.mDamage->x00_ = lbl_7F493220;
        self->mTarget.mDamage->mForce = 0;
        self->mTarget.mHit = 0;
        if (self->mTarget.mKind == 0x000800000004801CULL) {
            SOUND(0x77D);
        } else {
            SOUND(0x777);
        }
        NinjaSplinters(self, 6);
        if (motion == 23) {
            NinjaPlay(self, 24, 0);
        } else if (motion == 24) {
            NinjaPlay(self, 25, 0);
        } else {
            NinjaPlay(self, 23, 0);
        }
    }
    if (MOTION_ENDED()) {
        self->mIsDone = 1;
        NinjaSetAct(self, NinjaStand);
        SOUND(0x7D0);
    }
    control->mRotation.y = self->mSnakeYaw;
    control->mTurn.y = self->mSnakeYaw;
}

/* How the head moves while somebody of that name speaks. */
static void HeadSpeaks(u32 name, Angles* turn) {
    s32 loud = (u8)LipSyncMouth((u16)name);

    if (loud == 1) {
        turn->x += 32;
        if (turn->x >= 128) {
            turn->x = 128;
            if (turn->z == 0) {
                turn->z = RandomSigned(32);
            }
        }
    } else if (loud == 2) {
        if (turn->x < 64) {
            turn->x += 16;
            if (turn->x >= 64) {
                turn->x = 64;
                if (turn->z == 0) {
                    turn->z = RandomSigned(16);
                }
            }
        } else {
            turn->x -= 16;
            if (turn->x <= 64) {
                turn->x = 64;
                if (turn->z == 0) {
                    turn->z = RandomSigned(16);
                }
            }
        }
    } else if (turn->x > 0) {
        turn->x -= 8;
    }
    if (turn->z != 0) {
        if (turn->z > 0) {
            turn->z -= 8;
            if (turn->z < 0) {
                turn->z = 0;
            }
        } else {
            turn->z += 8;
            if (turn->z > 0) {
                turn->z = 0;
            }
        }
    }
}

static void NinjaTurnHead(Ninja* self) {
    HeadSpeaks(self->mControl.mName, &self->mTurns2[12]);
    self->mBody.mMotion->mTurns[12].x = self->mTurns2[12].x;
    self->mBody.mMotion->mTurns[12].y = self->mTurns2[12].y;
    self->mBody.mMotion->mTurns[12].z = rand() % 1024;
}

/* The light of his eye goes where his head is. */
static void NinjaMoveEye(Ninja* self) {
    Matrix head;
    Vec4 way;
    Vec4 at = {0.0f, 20.0f, 0.0f, 1.0f};

    PSMTX44Copy(&PART(12), &head);
    MatrixApply(&PART(12), &at, &at);
    head.mRow[3] = at;
    way = head.mRow[2];
    VecNormalize(&way, &way);
    PSVEC4Scale(&way, &way, 150.0f);
    PSVEC4Add(&head.mRow[3], &way, &head.mRow[3]);
    ActorSend(self->mEye, 0x8000, (s32)&head);
    if (!self->mEyeOn && self->mEyeLight) {
        NinjaSetEye(self, 0, 120);
    }
}

static void NinjaShowSword(Ninja* self) {
    if (self->mSwordShown == 0) {
        OBJECT_HIDE(self->mSword);
    } else {
        OBJECT_SHOW(self->mSword);
    }
}

static void NinjaCountSafe(Ninja* self) {
    if (self->mSafeTime > 0) {
        self->mTarget.mFlags = 0x10;
        self->mSafeTime--;
    } else {
        self->mSafeTime = 0;
    }
}

/* His camouflage: on while mFlags has 2, but not for somebody with the goggles that show warmth (the item 13, a guess). */
static void NinjaCamouflage(Ninja* self) {
    if (self->mFlags & 2) {
        if (gState->mItem == 13) {
            if (self->x27d8_) {
                SOUND(0x7CF);
                RefractionRemove(self->mBody.mObject);
                self->x27d8_ = 0;
                self->mAimTarget.mFlags &= ~kAimTargetNotNearest;
            }
        } else if (!self->x27d8_) {
            GXColor color = {0x14, 0x14, 0x28, 0x80};

            self->x27d8_ = RefractionAdd(self->mBody.mObject, color, 3);
            SOUND(0x7CF);
            self->mAimTarget.mFlags |= kAimTargetNotNearest;
        }
        self->mEyeOn = 0;
    } else if (self->x27d8_) {
        SOUND(0x7CF);
        RefractionRemove(self->mBody.mObject);
        self->x27d8_ = 0;
        self->mAimTarget.mFlags &= ~kAimTargetNotNearest;
    }
}

static void NinjaMakeSparks(Ninja* self) {
    switch (self->mSparks) {
    case 1:
        if (NinjaSpark(&self->mBody)) {
            SOUND(0x775);
        }
        break;
    case 2:
        return;
    default:
        if (self->mLife < 90) {
            self->mSparks = 1;
        }
        break;
    }
}

static void NinjaDo(Ninja* self) {
    NinjaActFunc act;
    s32 time;

    self->mTarget.mFlags = 0x10;
    self->mIsDone = 0;
    self->mIsActive = 0;
    self->mSparks = 0;
    self->mStuck = 0;
    self->mEyeOn = 0;
    if (self->x51c_ == 1) {
        self->mSwordShown = 0;
    } else {
        self->mSwordShown = 1;
    }
    act = self->mAct;
    self->mControl.x9c_ = 0x20;
    time = self->mActTime++;
    if (act == NULL) {
        self->mAct = act = NinjaStand;
    }
    act(self, time);
    act = self->mAct2;
    if (act != NULL) {
        act(self, self->mAct2Time++);
    }
    self->mTarget.mHit = 0;
    if (self->x2830_) {
        TargetClearFlags(&self->mTarget, 2);
        self->mIsActive = 0;
    }
    NinjaTurnHead(self);
    NinjaMoveEye(self);
    NinjaShowSword(self);
    NinjaCountSafe(self);
    NinjaCamouflage(self);
    NinjaMakeSparks(self);
    if (gState->mItem == 13) {
        self->mIsActive = 0;
    }
    if (self->mFlags & 4) {
        if (self->x4ec_ == 0 && self->mActors[0] == NULL && self->mActors[1] == NULL) {
            OBJECT_SHOW(self->mBody);
        } else if (self->x4ec_ == gFrames % 6) {
            OBJECT_SHOW(self->mBody);
        } else {
            OBJECT_HIDE(self->mBody);
        }
    }
    self->mControl.mHeight = self->mBody.mHeight;
    if (self->mControl.mPosition.y > 3800.0f) {
        self->mStuck = 2;
    }
    switch (self->mStuck) {
    case 1:
        self->mControl.mFlags &= ~2;
        self->mControl.mFlags |= 1;
        break;
    case 2:
        self->mControl.mFlags |= 3;
        break;
    default:
        self->mControl.mFlags &= ~2;
        self->mControl.mFlags &= ~1;
        self->mControl.x40_ = EaseBy2(self->mControl.x40_, 450);
        break;
    }
    if (self->mSpeedUp < 0 && self->mControl.mOnGround) {
        self->mSpeedUp = 0;
    }
    self->mSpeedUp -= 16;
    self->mControl.mStep.y = self->mSpeedUp;
}

static void NinjaSetAct(Ninja* self, NinjaActFunc act) {
    self->mAct = act;
    self->mActTime = 0;
    self->mControl.mTurn.z = 0;
    self->mControl.mTurn.x = 0;
}

static void NinjaStopAct2(Ninja* self) {
    NinjaPlay2(self, 0, 4, 0);
    self->mAct2 = NULL;
    self->mAct2Time = 0;
    self->mControl.mTurn.z = 0;
    self->mControl.mTurn.x = 0;
}

/* The second layer: only some bones. */
static void NinjaPlay2(Ninja* self, s32 which, s32 frames, s32 bones) {
    fn_7F042C94(&self->mBody, 1, sMotions[which], 0, bones, frames);
}

static void NinjaPlay(Ninja* self, s32 which, s32 frames) {
    self->mMotion = which;
    fn_7F042C94(&self->mBody, 0, sMotions[which], 0, 0, frames);
}

static s32 Most(s32 a, s32 b, s32 c) {
    if (a > b) {
        b = a;
    }
    if (b > c) {
        c = b;
    }
    return c;
}

static s32 Least(s32 a, s32 b, s32 c) {
    if (a < b) {
        b = a;
    }
    if (b < c) {
        c = b;
    }
    return c;
}

/* A box around his hands and head. The first four copies go the wrong way round: places that were never set go into his parts. That is
 * the game's mistake; it never adds the task that would do it. */
static void NinjaMakeCorners(Ninja* self) {
    Vec4 middle;
    Vec4 at[3];
    Angles turn;
    s32 length, width;

    PART(0).mRow[3] = middle;
    PART(6).mRow[3] = at[0];
    PART(12).mRow[3] = at[1];
    PART(15).mRow[3] = at[2];
    middle.y = at[0].y = at[1].y = at[2].y = 0.0f;
    turn = gNoAngles;
    turn.y = -self->mControl.mRotation.y;
    TransformMake(&middle, &turn);
    TransformDirections(at, at, 3);
    length = Most(at[0].z, at[1].z, at[2].z);
    length = (length - Least(at[0].z, at[1].z, at[2].z)) / 2;
    width = Most(at[0].x, at[1].x, at[2].x);
    width = (width - Least(at[0].x, at[1].x, at[2].x)) / 2;
    if (length > 500) {
        self->mCorners[0].x = self->mCorners[2].x = -(width + 100);
        self->mCorners[1].x = self->mCorners[3].x = width + 100;
        self->mCorners[0].z = self->mCorners[1].z = -(length - 10);
        self->mCorners[2].z = self->mCorners[3].z = length + 50;
    } else {
        self->mCorners[0].x = self->mCorners[2].x = -(width + 200);
        self->mCorners[1].x = self->mCorners[3].x = width + 200;
        self->mCorners[0].z = self->mCorners[1].z = -(length + 200);
        self->mCorners[2].z = self->mCorners[3].z = length + 200;
    }
}

static Vec4 sSplinterPlace = {0.0f, 0.0f, 100.0f, 0.0f};
static Angles sSplinterTurn = {-1024, 0, 0, 0};

static void NinjaSplinters(Ninja* self, s32 part) {
    Matrix at;

    TransformSet(&PART(part));
    TransformMove(&sSplinterPlace);
    TransformTurn(&sSplinterTurn);
    TransformGet(&at);
    fn_7F1E088C(&at);
}

/* His tasks. The init adds the second one; nothing found so far adds others. */

static void NinjaTaskSound(Ninja* self);
static void NinjaTaskSteps(Ninja* self);
static void NinjaTaskCorners(Ninja* self);
static void NinjaTaskNothing(Ninja* self);
static void NinjaTaskSwordGone(Ninja* self);
static void NinjaTaskShowSword(Ninja* self);

static NinjaTask sTasks[6] = {
    NinjaTaskSound, NinjaTaskSteps, NinjaTaskCorners, NinjaTaskNothing, NinjaTaskSwordGone, NinjaTaskShowSword
};
static Vec4 sSwordPlace = {5.0f, -500.0f, 80.0f, 0.0f};

static void NinjaTaskSound(Ninja* self) {
    Matrix at;

    TransformSet(&PART(6));
    TransformMove(&sSwordPlace);
    TransformGet(&at);              /* for an effect that is gone */
    SoundPlayFull(&self->mControl.mPosition, 0x83F);
    NinjaRemoveTask(self, NinjaTaskSound);
}

/* His steps. */
static void NinjaTaskSteps(Ninja* self) {
    s32 frame = FRAME();

    switch (self->mMotion) {
    case 3:
        if (frame == 2) {
            SOUND(0x7D7);
        } else if (frame == 35) {
            SOUND(0x7D7);
        }
        break;
    case 1:
    case 2:
        if (frame == 24) {
            SOUND(0x7D7);
        } else if (frame == 1) {
            SOUND(0x7D7);
        }
        break;
    case 4:
        if (frame == 22 || frame == 74 || frame == 120) {
            SOUND(0x7D7);
        } else if (frame == 44 || frame == 90 || frame == 142) {
            SOUND(0x7D7);
        }
        break;
    }
}

static void NinjaTaskCorners(Ninja* self) {
    NinjaMakeCorners(self);
}

static void NinjaTaskNothing(Ninja* self) {
    if (lbl_805618C0 >= 16) {
        lbl_805618C0 = 0;
        NinjaRemoveTask(self, NinjaTaskNothing);
    }
    lbl_805618C0++;
}

static void NinjaTaskSwordGone(Ninja* self) {
    if (lbl_805618C4 == 16) {
        lbl_805618C4 = 0;
        NinjaRemoveTask(self, NinjaTaskSwordGone);
        self->x51c_ = 1;
    }
    lbl_805618C4++;
}

static void NinjaTaskShowSword(Ninja* self) {
    OBJECT_SHOW(self->mSword);
    NinjaRemoveTask(self, NinjaTaskSwordGone);
}

s32 NinjaAddTask(Ninja* self, s32 number) {
    s32 i;

    for (i = 0; i < kNinjaTasks; i++) {
        if (self->mTasks[i] == NULL) {
            self->mTasks[i] = sTasks[number];
            return 1;
        }
    }
    return 0;
}

s32 NinjaRemoveTask(Ninja* self, NinjaTask task) {
    s32 i;

    for (i = 0; i < kNinjaTasks; i++) {
        if (self->mTasks[i] == task) {
            self->mTasks[i] = NULL;
            return 1;
        }
    }
    return 0;
}

static void NinjaRunTasks(Ninja* self) {
    s32 i;

    for (i = 0; i < kNinjaTasks; i++) {
        if (self->mTasks[i] != NULL) {
            self->mTasks[i](self);
        }
    }
}
