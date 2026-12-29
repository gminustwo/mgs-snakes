#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Pad.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Ground.h"
#include "Game/LiquidFight.h"
#include "Game/Meryl.h"
#include "Game/PadVibration.h"
#include "Game/SoundPlace.h"
#include "Game/SpeechQueue.h"
#include "Game/Status.h"
#include "Game/Walls.h"
#include "Runtime/Math.h"
#include "Sdk/MTX.h"

/* What Liquid does in the fist fight on top of Rex: one function for each move. A twin of LiquidMoves.c, which has the actor's
 * frame; from outside only the three functions after a blow of Snake's are started, and what they lead to stays in this file.
 * The names of the moves are guesses from motions and sounds. */


enum {                              /* Liquid.mMotion */
    kMotionStand = 0,
    kMotionToLeft = 0xC,
    kMotionToRight = 0xD,
    kMotionLeftFist = 0xE,
    kMotionRightFist = 0xF,
    kMotionKick = 0x10,
    kMotionSpinKick = 0x11
};

enum { kBones = 0xFFFFFF, kTouched = 0x97, kButtons = 0xF818 };     /* mBody's, what his target is hit by, all but the directions' */

#define COMES_TO_END(self) ((self)->mBody.mMotion->mLayers->mFlags & 4)
/* a step in that direction */
#define STEP_X(speed, yaw) ((speed) * AngleSin(yaw) / 4096)
#define STEP_Z(speed, yaw) ((speed) * AngleCos(yaw) / 4096)

static s16 sMotions[] = {0, 0, 1, 2, 37, 2, 36, 38, 3, 4, 23, 7, 5, 6, 9, 8, 11, 10, 29, 12, 13, 17, 18, 19, 15, 16, 20, 21, 22, 27, 24, 25, 26,
                         30, 31, 32, 33, 34, 35, 28, 39, 40};
const u8 gLiquidShakes1[] = {4, 20, 7, 15, 5, 15, 3, 10, 2, 30, 0, 0};
const u8 gLiquidShakes2[] = {4, 20, 7, 15, 5, 15, 3, 10, 2, 30, 0, 0};

static void LiquidSetBySnake(Liquid* self, LiquidFunc act);
static void LiquidEndSecond(Liquid* self);
static void LiquidPlayMotion(Liquid* self, s32 motion, s32 frames);
static void TargetTurnOn(Target* target, s32 kinds);
static void TargetTurnOff(Target* target, s32 kinds);
static void LiquidHitFunc(Target* attack, Target* target, void* data);
static void LiquidStandUp(Liquid* self, s32 time);

/* Which edge of the place he is at, by his x and z. Puts him right on it: his height goes to mEdgeHeight, *yaw is the way outward. */
static s32 LiquidEdgeAt(Liquid* self, Vec4* at, s16* yaw) {
    s32 x, z;

    x = at->x;
    z = at->z;
    self->mControl.mTurn.z = 0;
    self->mControl.mTurn.x = 0;

    if (z > 6500) {
        self->mControl.mTurn.x = 250;
        *yaw = 0x800;
        self->mEdgeHeight = 8675.0f;
        self->mControl.mPosition.x = 1400.0f;
        self->mControl.mPosition.z = 7250.0f;
        return 0;
    } else if (z < -650) {
        self->mControl.mTurn.x = 250;
        *yaw = 0xFE8;
        if (x < -1375) {
            self->mEdgeHeight = 12375.0f;
            self->mControl.mPosition.z = -1100.0f;
            self->mControl.mPosition.x = -1675.0f;
        } else if (x < -750) {
            self->mEdgeHeight = 12200.0f;
            self->mControl.mPosition.z = -1100.0f;
        } else if (x < -125) {
            self->mEdgeHeight = 12125.0f;
            self->mControl.mPosition.z = -1100.0f;
        } else if (x < 500) {
            self->mEdgeHeight = 12050.0f;
            self->mControl.mPosition.z = -1100.0f;
        } else if (x < 1125) {
            self->mEdgeHeight = 11975.0f;
            self->mControl.mPosition.z = -1100.0f;
        } else if (x < 2000) {
            self->mEdgeHeight = 11900.0f;
            self->mControl.mPosition.z = -1100.0f;
        } else if (x < 2775) {
            self->mEdgeHeight = 11775.0f;
            self->mControl.mPosition.z = -1125.0f;
        } else if (x < 3400) {
            self->mEdgeHeight = 11625.0f;
            self->mControl.mPosition.z = -1125.0f;
        } else if (x < 4000) {
            self->mEdgeHeight = 11400.0f;
            self->mControl.mPosition.z = -825.0f;
        } else if (x < 4650) {
            self->mEdgeHeight = 11275.0f;
            self->mControl.mPosition.z = -825.0f;
        } else if (x < 5275) {
            self->mEdgeHeight = 11125.0f;
            self->mControl.mPosition.z = -850.0f;
        } else {
            self->mEdgeHeight = 11000.0f;
            self->mControl.mPosition.z = -850.0f;
            self->mControl.mPosition.x = 5575.0f;
        }
        return 4;
    } else if (x < -2000) {
        self->mControl.mTurn.x = 312;
        *yaw = 0x400;
        if (z < -300) {
            self->mEdgeHeight = 12300.0f;
            self->mControl.mPosition.x = -2600.0f;
            self->mControl.mPosition.z = -300.0f;
        } else if (z < 550) {
            self->mEdgeHeight = 12200.0f;
            self->mControl.mPosition.x = -2560.0f;
            self->mControl.mPosition.z = 125.0f;
        } else if (z < 1250) {
            self->mEdgeHeight = 12000.0f;
            self->mControl.mPosition.x = -2600.0f;
            self->mControl.mPosition.z = 800.0f;
        } else if (z < 1975) {
            self->mEdgeHeight = 11800.0f;
            self->mControl.mPosition.x = -2675.0f;
            self->mControl.mPosition.z = 1575.0f;
        } else if (z < 2750) {
            self->mEdgeHeight = 11650.0f;
            self->mControl.mPosition.x = -2750.0f;
            self->mControl.mPosition.z = 2325.0f;
        } else {
            self->mEdgeHeight = 11450.0f;
            self->mControl.mPosition.x = -2725.0f;
            self->mControl.mPosition.z = 2800.0f;
        }
        return 3;
    } else if (x < 400) {
        self->mControl.mTurn.x = 200;
        *yaw = 0x79A;
        if (x < -1550) {
            self->mEdgeHeight = 11075.0f;
            self->mControl.mPosition.x = -1825.0f;
            self->mControl.mPosition.z = 3900.0f;
        } else if (x < -750) {
            self->mEdgeHeight = 10850.0f;
            self->mControl.mPosition.z = 4025.0f;
        } else if (x < -75) {
            self->mEdgeHeight = 10750.0f;
            self->mControl.mPosition.z = 4125.0f;
        } else {
            self->mEdgeHeight = 10650.0f;
            self->mControl.mPosition.z = 4175.0f;
            self->mControl.mPosition.x = 200.0f;
        }
        return 2;
    } else if (x < 1175) {
        self->mControl.mTurn.x = 200;
        *yaw = 0x480;
        if (z < 5125) {
            self->mEdgeHeight = 10300.0f;
            self->mControl.mPosition.x = 550.0f;
            self->mControl.mPosition.z = 4775.0f;
        } else if (z < 5800) {
            self->mEdgeHeight = 9900.0f;
            self->mControl.mPosition.x = 550.0f;
            self->mControl.mPosition.z = 5450.0f;
        } else {
            self->mEdgeHeight = 9250.0f;
            self->mControl.mPosition.x = 600.0f;
            self->mControl.mPosition.z = 6125.0f;
        }
        return 1;
    } else if (x < 2625) {
        self->mControl.mTurn.x = 100;
        *yaw = 0xB42;
        if (z < 5125) {
            self->mEdgeHeight = 10100.0f;
            self->mControl.mPosition.x = 2700.0f;
            self->mControl.mPosition.z = 4775.0f;
        } else if (z < 5800) {
            self->mEdgeHeight = 9500.0f;
            self->mControl.mPosition.x = 2450.0f;
            self->mControl.mPosition.z = 5450.0f;
        } else {
            self->mEdgeHeight = 9250.0f;
            self->mControl.mPosition.x = 2250.0f;
            self->mControl.mPosition.z = 6125.0f;
        }
        return 7;
    } else if (x < 5775) {
        self->mControl.mTurn.x = 100;
        *yaw = 0x866;
        if (x < 3375) {
            self->mEdgeHeight = 10200.0f;
            self->mControl.mPosition.x = 3000.0f;
            self->mControl.mPosition.z = 4050.0f;
        } else if (x < 4175) {
            self->mEdgeHeight = 10100.0f;
            self->mControl.mPosition.z = 3800.0f;
        } else if (x < 4975) {
            self->mEdgeHeight = 10050.0f;
            self->mControl.mPosition.z = 3700.0f;
        } else {
            self->mEdgeHeight = 9900.0f;
            self->mControl.mPosition.x = 5350.0f;
            self->mControl.mPosition.z = 3600.0f;
        }
        return 6;
    } else {
        *yaw = 0xBE8;
        if (z < -425) {
            self->mEdgeHeight = 10750.0f;
            self->mControl.mPosition.x = 6250.0f;
            self->mControl.mPosition.z = -600.0f;
        } else if (z < 325) {
            self->mEdgeHeight = 10625.0f;
            self->mControl.mPosition.x = 6200.0f;
        } else if (z < 1250) {
            self->mEdgeHeight = 10475.0f;
            self->mControl.mPosition.x = 6175.0f;
        } else if (z < 2075) {
            self->mEdgeHeight = 10300.0f;
            self->mControl.mPosition.x = 6150.0f;
        } else if (z < 2725) {
            self->mEdgeHeight = 10050.0f;
            self->mControl.mPosition.x = 6100.0f;
        } else {
            self->mEdgeHeight = 9875.0f;
            self->mControl.mPosition.x = 6075.0f;
        }
        return 5;
    }
}

static void LiquidRaiseGuard(Liquid* self, s32 time);
static void LiquidLowerGuard(Liquid* self, s32 time);
static void LiquidWalk(Liquid* self, s32 time);
static void LiquidRun(Liquid* self, s32 time);
static void LiquidCircle(Liquid* self, s32 time);
static void LiquidGuard(Liquid* self, s32 time);
static void LiquidCircle2(Liquid* self, s32 time);
static void LiquidGuardStep(Liquid* self, s32 time);
static void LiquidGuardHit(Liquid* self, s32 time);
static void LiquidDodgeLeft(Liquid* self, s32 time);
static void LiquidDodgeRight(Liquid* self, s32 time);
static void LiquidWatch(Liquid* self, s32 time);
static void LiquidDash(Liquid* self, s32 time);
static void LiquidStepsLeft(Liquid* self, s32 time);
static void LiquidStepsRight(Liquid* self, s32 time);
static void LiquidPunch(Liquid* self, s32 time);
static void LiquidPunch2(Liquid* self, s32 time);
static void LiquidTwoPunches(Liquid* self, s32 time);
static void LiquidKick(Liquid* self, s32 time);
static void LiquidHighKick(Liquid* self, s32 time);
static void LiquidThrust(Liquid* self, s32 time);
static void LiquidCharge(Liquid* self, s32 time);
static void LiquidSwing(Liquid* self, s32 time);
static void LiquidCombo(Liquid* self, s32 time);
static void LiquidSlowCombo(Liquid* self, s32 time);
static void LiquidLeftCombo(Liquid* self, s32 time);
static void LiquidRightCombo(Liquid* self, s32 time);
static void LiquidLie(Liquid* self, s32 time);
static void LiquidGetUp(Liquid* self, s32 time);
static void LiquidThrown(Liquid* self, s32 time);
static void LiquidHang(Liquid* self, s32 time);
static void LiquidHeld(Liquid* self, s32 time);
static void LiquidDodge(Liquid* self, s32 time);
static void LiquidGo(Liquid* self, s32 time);

/* Begins what he has decided to do. 0: nothing. */
static s32 LiquidObey(Liquid* self) {
    if (self->mCommand == 0) {
        return 0;
    }
    switch (self->mCommand) {
    case 1:
        LiquidSet(self, LiquidRaiseGuard);
        return 1;
    case 2:
        LiquidSet(self, LiquidLowerGuard);
        return 1;
    case 3:
        LiquidSet(self, LiquidWalk);
        return 1;
    case 4:
        LiquidSet(self, LiquidRun);
        return 1;
    case 5:
        LiquidSet(self, LiquidCircle);
        return 1;
    case 6:
        LiquidSet(self, LiquidGuard);
        return 1;
    case 7:
        LiquidSet(self, LiquidCircle2);
        return 1;
    case 8:
        LiquidSet(self, LiquidGuardStep);
        return 1;
    case 9:
        LiquidSet(self, LiquidGuardHit);
        return 1;
    case 10:
        LiquidSet(self, LiquidDodgeLeft);
        return 1;
    case 11:
        LiquidSet(self, LiquidDodgeRight);
        return 1;
    case 12:
        LiquidSet(self, LiquidWatch);
        return 1;
    case 13:
        LiquidSet(self, LiquidDash);
        return 1;
    case 14:
        LiquidSet(self, LiquidStepsLeft);
        return 1;
    case 15:
        LiquidSet(self, LiquidStepsRight);
        return 1;
    case 16:
        LiquidSet(self, LiquidPunch);
        return 1;
    case 17:
        LiquidSet(self, LiquidPunch2);
        return 1;
    case 18:
        LiquidSet(self, LiquidTwoPunches);
        return 1;
    case 19:
        LiquidSet(self, LiquidKick);
        return 1;
    case 20:
        LiquidSet(self, LiquidHighKick);
        return 1;
    case 21:
        LiquidSet(self, LiquidThrust);
        return 1;
    case 22:
        return 1;
    case 23:
        LiquidSet(self, LiquidCharge);
        return 1;
    case 30:
        LiquidSet(self, LiquidSwing);
        return 1;
    case 24:
        LiquidSet(self, LiquidCombo);
        return 1;
    case 25:
        LiquidSet(self, LiquidSlowCombo);
        return 1;
    case 26:
        LiquidSet(self, LiquidLeftCombo);
        return 1;
    case 27:
        LiquidSet(self, LiquidRightCombo);
        return 1;
    }
    return 0;
}

/* 1: a blow has hit him, which is forgotten. */
static s32 LiquidForgetHit(Liquid* self) {
    if (((u32)self->mTarget.mHit & 1) && (self->mHitBy.mFlags & 1)) {
        self->mTarget.mDamage->mForce = 0;
        self->mTarget.mHit = 0;
        return 1;
    }
    return 0;
}

static Vec4 sMiddle = {2500.0f, 7000.0f, 500.0f, 0.0f};

/* 1: he has gone over the edge of the place and hangs on it now. */
static s32 LiquidFellOff(Liquid* self) {
    Vec4 way;

    if (self->mControl.mPosition.y < 5000.0f) {
        self->mControl.mPosition.x = 2000.0f;
        self->mControl.mPosition.y = 12100.0f;
        self->mControl.mPosition.z = 500.0f;
        self->mFall = 0;
        return 0;
    }
    if (fn_7F10B744(self->mControl.mMap, &sMiddle, &self->mControl.mPosition, 0x204, 0, 8)) {
        fn_7F10B7A4(&way);
        if (way.x == 0.0f && way.z == 0.0f) {
            return 0;
        }
        LiquidSet(self, LiquidHang);
        self->mLeftGround = 1;
        if (self->mTarget.mHit & 1) {
            self->mTarget.mDamage->mForce = 0;
        }
        self->mBody.mFlags |= 1;
        self->mControl.mStep.x = 0.0f;
        self->mControl.mStep.y = 0.0f;
        self->mControl.mStep.z = 0.0f;
        return 1;
    }
    return 0;
}

/* 1: Snake throws him (0x8000) or takes him by the neck (0x1000). */
static s32 LiquidIsGrabbed(Liquid* self) {
    if (self->mTouch.mOther == NULL) {
        return 0;
    }
    if (self->mTouch.xc_ & 0x8000) {
        LiquidSetBySnake(self, LiquidThrown);
        self->mHitKind = 0x8000;
        self->mTouch.xc_ &= ~0x8000;
        return 1;
    }
    if (self->mTouch.xc_ & 0x1000) {
        LiquidSetBySnake(self, LiquidHeld);
        self->mTouch.xc_ &= ~0x1000;
        return 1;
    }
    if (self->mTouch.xc_ & 1) {
        self->mTouch.xc_ &= ~1;
    }
    return 0;
}

/* The same as LiquidWasHit for one who is on his guard: he jumps down or steps aside. */
static s32 LiquidWasHitOnGuard(Liquid* self) {
    if ((u32)self->mTarget.mHit & 1) {
        if (self->mHitBy.mFlags & 1) {
            if (self->mHitBy.mKind & 0x30100000000ULL) {
                self->mTarget.mDamage->x00_ = lbl_7F493220;
                LiquidSet(self, LiquidGuardHit);
            }
            if (self->mHitBy.mKind & 0x200000000ULL) {
                LiquidSet(self, LiquidDodge);
            }
        }
        self->mTarget.mDamage->mForce = 0;
        self->mTarget.mHit = 0;
        return 1;
    }
    return LiquidIsGrabbed(self) != 0;
}

/* 1: hit or held; what he does now is over. */
static s32 LiquidWasHit(Liquid* self) {
    if (LiquidForgetHit(self)) {
        TargetTurnOff(&self->mTarget, kTouched);
        return 1;
    }
    if (LiquidIsGrabbed(self)) {
        TargetTurnOff(&self->mTarget, kTouched);
        return 1;
    }
    return 0;
}

/* His blows: where each one is, how big, and where it pushes. */
static Vec4 sLeftFist = {-200.0f, 700.0f, 800.0f, 0.0f};
static Vec4 sRightFist = {200.0f, 700.0f, 800.0f, 0.0f};
static Vec4 sKick = {0.0f, 600.0f, 850.0f, 0.0f};
static Vec4 sLowKick = {0.0f, 0.0f, 900.0f, 0.0f};
static Vec4 sSpinKick = {0.0f, 800.0f, 900.0f, 0.0f};
static Vec4 sGetUpKick = {0.0f, 800.0f, 900.0f, 0.0f};
static Vec4 sStomp = {0.0f, -1000.0f, 600.0f, 0.0f};
static Vec4 sStompLow = {0.0f, -2000.0f, 500.0f, 0.0f};
static Vec4 sCharge = {0.0f, 700.0f, 500.0f, 0.0f};
static Vec4 sBody = {0.0f, 700.0f, 0.0f, 0.0f};
static Vec4 sSize = {200.0f, 400.0f, 550.0f, 0.0f};
static Vec4 sSizeHard = {200.0f, 400.0f, 300.0f, 0.0f};
static Vec4 sSizeKick = {200.0f, 500.0f, 700.0f, 0.0f};
static Vec4 sSizeStomp = {400.0f, 500.0f, 700.0f, 0.0f};
static Vec4 sPush = {0.0f, 0.0f, 50.0f, 0.0f};
static Vec4 sPushNone = {0.0f, 0.0f, 0.0f, 0.0f};
static Vec4 sPushUp = {5.0f, 200.0f, 100.0f, 0.0f};

/* For this frame he strikes. Returns 1 if a charge (6) has met something before. */
static s32 LiquidStrike(Liquid* self, s32 kind) {
    Target* target;
    Vec4 push;

    if (kind != 6) {
        self->mHasHit = 0;
    }
    target = &self->mAttack;
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    switch (kind) {
    case 0:
        TargetInit(target, kTargetAttacks | 1, self->mControl.mMap, 1, &sSize, &lbl_7F493220);
        TransformDirections(&sPush, &push, 1);
        TargetSetDamage(target, &self->mAttackDamage, 0, 0, 0, self->mForces[0], &push);
        TransformPoints(&sLeftFist, &target->mPosition, 1);
        TargetSetFunc(target, LiquidHitFunc, self);
        TargetSetKind(target, 0x10000000000ULL);
        break;
    case 1:
        TargetInit(target, kTargetAttacks | 1, self->mControl.mMap, 1, &sSize, &lbl_7F493220);
        TransformDirections(&sPush, &push, 1);
        TargetSetDamage(target, &self->mAttackDamage, 0, 0, 0, self->mForces[0], &push);
        TransformPoints(&sRightFist, &target->mPosition, 1);
        TargetSetFunc(target, LiquidHitFunc, self);
        TargetSetKind(target, 0x20000000000ULL);
        break;
    case 2:
        TargetInit(target, kTargetAttacks | 1, self->mControl.mMap, 1, &sSizeKick, &lbl_7F493220);
        TransformDirections(&sPush, &push, 1);
        TargetSetDamage(target, &self->mAttackDamage, 0, 0, 0, self->mForces[1], &push);
        TransformPoints(&sKick, &target->mPosition, 1);
        TargetSetKind(target, 0x203E0);
        TargetSetFunc(target, LiquidHitFunc, self);
        break;
    case 3:
        TargetInit(target, kTargetAttacks | 1, self->mControl.mMap, 1, &sSizeKick, &lbl_7F493220);
        TransformDirections(&sPush, &push, 1);
        TargetSetDamage(target, &self->mAttackDamage, 0, 0, 0, self->mForces[1], &push);
        TransformPoints(&sSpinKick, &target->mPosition, 1);
        TargetSetFunc(target, LiquidHitFunc, self);
        TargetSetKind(target, 0x203E0);
        break;
    case 4:
        TargetInit(target, kTargetAttacks | 1, self->mControl.mMap, 1, &sSize, &lbl_7F493220);
        TransformDirections(&sPushUp, &push, 1);
        TargetSetDamage(target, &self->mAttackDamage, 0, 0, 0, self->mForces[2], &push);
        TransformPoints(&sGetUpKick, &target->mPosition, 1);
        TargetSetFunc(target, LiquidHitFunc, self);
        TargetSetKind(target, 0x203E0);
        break;
    case 5:
        TargetInit(target, kTargetAttacks | 1, self->mControl.mMap, 1, &sSizeStomp, &lbl_7F493220);
        TransformDirections(&sPushNone, &push, 1);
        TargetSetDamage(target, &self->mAttackDamage, 0, 0, 0, self->mForces[3], &push);
        TransformPoints(&sStomp, &target->mPosition, 1);
        TargetSetFunc(target, LiquidHitFunc, self);
        TargetSetKind(target, 0x100000000ULL);
        break;
    case 6:
        switch (gState->mDifficulty) {
        case 30:
        case 40:
        case 50:
            TargetInit(target, kTargetAttacks | 1, self->mControl.mMap, 1, &sSizeHard, &lbl_7F493220);
            break;
        default:
            TargetInit(target, kTargetAttacks | 1, self->mControl.mMap, 1, &sSize, &lbl_7F493220);
            break;
        }
        TransformDirections(&sPush, &push, 1);
        TargetSetDamage(target, &self->mAttackDamage, 0, 0, 0, self->mForces[4], &push);
        TransformPoints(&sCharge, &target->mPosition, 1);
        TargetSetKind(target, 0x203E0);
        TargetSetFunc(target, LiquidHitFunc, self);
        break;
    case 7:
        TargetInit(target, kTargetAttacks | 1, self->mControl.mMap, 1, &sSize, &lbl_7F493220);
        TransformDirections(&sPush, &push, 1);
        TargetSetDamage(target, &self->mAttackDamage, 0, 0, 0, 100, &push);
        TargetSetFunc(target, LiquidHitFunc, self);
        TransformPoints(&sBody, &target->mPosition, 1);
        break;
    case 8:
        TargetInit(target, kTargetAttacks | 1, self->mControl.mMap, 1, &sSize, &lbl_7F493220);
        TransformDirections(&sPushNone, &push, 1);
        TargetSetDamage(target, &self->mAttackDamage, 0, 0, 0, self->mForces[3], &push);
        TransformPoints(&sStompLow, &target->mPosition, 1);
        TargetSetFunc(target, LiquidHitFunc, self);
        TargetSetKind(target, 0x100000000ULL);
        break;
    case 9:
        TargetInit(target, kTargetAttacks | 1, self->mControl.mMap, 1, &sSizeKick, &lbl_7F493220);
        TransformDirections(&sPush, &push, 1);
        TargetSetDamage(target, &self->mAttackDamage, 0, 0, 0, self->mForces[1], &push);
        TransformPoints(&sLowKick, &target->mPosition, 1);
        TargetSetFunc(target, LiquidHitFunc, self);
        TargetSetKind(target, 0x203E0);
        break;
    }
    TargetAdd(&self->mAttack);
    return self->mHasHit;
}

/* A push to the front, or with 1 a wider one behind him. */
static s32 LiquidStrikeWide(Liquid* self, s32 kind) {
    Vec4 size = {400.0f, 200.0f, 400.0f, 0.0f};
    Vec4 at = {0.0f, 0.0f, 500.0f, 0.0f};
    Vec4 sizeBehind = {1000.0f, 200.0f, 1000.0f, 0.0f};
    Vec4 behind = {0.0f, 0.0f, -500.0f, 0.0f};
    Vec4 push = {0.0f, 0.0f, 0.0f, 0.0f};
    Target* target = &self->mAttack;
    Vec4* itsPlace;
    Vec4* itsSize;

    switch (kind) {
    case 1:
        itsSize = &sizeBehind;
        itsPlace = &behind;
        break;
    default:
        itsSize = &size;
        itsPlace = &at;
        break;
    }
    TargetInit(target, kTargetAttacks | 1, self->mControl.mMap, 1, itsSize, &lbl_7F493220);
    TargetSetDamage(target, &self->mAttackDamage, 0, 0, 0, self->mForces[0], &push);
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    TransformPoints(itsPlace, &target->mPosition, 1);
    TargetAdd(target);
    return 0;
}

/* His head turns to Snake's. */
static void LiquidTurnToSnake(Liquid* self) {
    s32 up, pitch, way;

    up = SnakeActorPtr->mObject->mParts[12].mMatrix.mRow[3].y - self->mBody.mObject->mParts[12].mMatrix.mRow[3].y;
    pitch = (YawOf(self->mSnakeDistance, up) & 0xFFF) - 0x400;
    if (pitch > 0x200) {
        pitch = 0x200;
    } else if (pitch < -0x200) {
        pitch = -0x200;
    }
    self->mTurn.x = pitch;
    way = AngleWay(self->mControl.mRotation.y, self->mSnakeYaw);
    if (way < 0x200 && way > -0x200) {
        self->mTurn.y = way;
    }
}

static void LiquidStandUp(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, kMotionStand, 40);
    }
    if (time % 10 == 0) {
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (LiquidFellOff(self)) {
        return;
    }
    LiquidTurnToSnake(self);
    BodyTurnBone(&self->mBody, &self->mTurn, 12);
    if (LiquidWasHit(self)) {
        return;
    }
    if (LiquidObey(self)) {
        LiquidEndSecond(self);
        return;
    }
    if (self->mWay >= 0) {
        if (self->x858_) {
            LiquidSet(self, LiquidGo);
        } else {
            LiquidSet(self, LiquidGo);
        }
    }
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidGo(Liquid* self, s32 time) {
    s32 way = self->mWay;

    if (time == 0) {
        LiquidPlayMotion(self, 8, 40);
    }
    LiquidTurnToSnake(self);
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (LiquidObey(self)) {
        LiquidEndSecond(self);
        return;
    }
    if (way < 0) {
        LiquidSet(self, LiquidStandUp);
        LiquidEndSecond(self);
        return;
    }
    self->mControl.mTurn.y = way;
    self->mControl.mStep.x = STEP_X(64, way);
    self->mControl.mStep.z = STEP_Z(64, way);
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidRaiseGuard(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 6, 40);
    }
    if (time == 53) {
        SoundPlayFull(&self->mControl.mPosition, 0x32);
    }
    if (COMES_TO_END(self)) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidGuard);
    }
}

static void LiquidLowerGuard(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 7, 40);
    }
    if (COMES_TO_END(self)) {
        LiquidPlayMotion(self, 4, 40);
    }
    if (self->mCommand != 2) {
        if (LiquidObey(self)) {
            LiquidEndSecond(self);
            return;
        }
        LiquidSet(self, LiquidStandUp);
        return;
    }
}

static void LiquidWalk(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 1, 40);
    }
    LiquidTurnToSnake(self);
    BodyTurnBone(&self->mBody, &self->mTurn, 12);
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (self->mWay >= 0) {
        self->mControl.mTurn.y = self->mWay;
    }
    if (self->mCommand != 3) {
        if (LiquidObey(self)) {
            LiquidEndSecond(self);
            return;
        }
        LiquidSet(self, LiquidStandUp);
        return;
    }
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidRun(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 2, 40);
    }
    LiquidTurnToSnake(self);
    BodyTurnBone(&self->mBody, &self->mTurn, 12);
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (self->mWay >= 0) {
        self->mControl.mTurn.y = self->mWay;
    }
    if (self->mCommand != 4) {
        if (LiquidObey(self)) {
            LiquidEndSecond(self);
            return;
        }
        LiquidSet(self, LiquidStandUp);
        return;
    }
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidCircle(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 3, 40);
    }
    LiquidTurnToSnake(self);
    BodyTurnBone(&self->mBody, &self->mTurn, 12);
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (AngleBetween(self->mControl.mRotation.y, self->mSnakeYaw) >= 0x400) {
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (self->mCommand != 5) {
        if (LiquidObey(self)) {
            LiquidEndSecond(self);
            return;
        }
        LiquidSet(self, LiquidStandUp);
        return;
    }
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidGuard(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 4, 40);
    }
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHitOnGuard(self)) {
        return;
    }
    self->mControl.mTurn.y = self->mSnakeYaw;
    if (self->mCommand != 6) {
        if (LiquidObey(self)) {
            LiquidEndSecond(self);
            return;
        }
        LiquidSet(self, LiquidStandUp);
        return;
    }
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidCircle2(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 3, 40);
    }
    LiquidTurnToSnake(self);
    BodyTurnBone(&self->mBody, &self->mTurn, 12);
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (AngleBetween(self->mControl.mRotation.y, self->mSnakeYaw) >= 0x400) {
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (self->mCommand != 7) {
        if (LiquidObey(self)) {
            LiquidEndSecond(self);
            return;
        }
        LiquidSet(self, LiquidStandUp);
        return;
    }
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidGuardStep(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 5, 40);
    }
    LiquidTurnToSnake(self);
    BodyTurnBone(&self->mBody, &self->mTurn, 12);
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHitOnGuard(self)) {
        return;
    }
    if (AngleBetween(self->mControl.mRotation.y, self->mSnakeYaw) >= 0x400) {
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (self->mCommand != 8) {
        if (LiquidObey(self)) {
            LiquidEndSecond(self);
            return;
        }
        LiquidSet(self, LiquidStandUp);
        return;
    }
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidWatch(Liquid* self, s32 time) {
    if (time == 0) {
        if (self->mSnakeDistance < 1000) {
            LiquidPlayMotion(self, 0xA, 40);
        } else {
            LiquidPlayMotion(self, 0x28, 40);
        }
        self->mControl.mTurn.y = self->mWay;
    }
    LiquidTurnToSnake(self);
    if (time % 10 == 0) {
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (self->mCommand != 12) {
        LiquidSet(self, LiquidStandUp);
    }
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidDash(Liquid* self, s32 time) {
    if (time == 0) {
        if (self->mSnakeDistance < 1000) {
            LiquidPlayMotion(self, 0xB, 40);
        } else {
            LiquidPlayMotion(self, 0x29, 40);
        }
        LiquidSetWalls(self, 1);
    }
    LiquidTurnToSnake(self);
    BodyTurnBone(&self->mBody, &self->mTurn, 12);
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (self->mWay >= 0) {
        self->mControl.mTurn.y = self->mWay;
    }
    if (COMES_TO_END(self) || self->mCommand != 13 || (s8)self->mControl.mWallCount >= 1) {
        LiquidSetWalls(self, 0);
        self->mIsDone = 1;
        LiquidSet(self, LiquidStandUp);
        return;
    }
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidStepsLeft(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, kMotionToLeft, 40);
    }
    if (time == 28) {
        LiquidPlayMotion(self, kMotionToLeft, 40);
    }
    self->mControl.mRotation.y = self->mControl.mTurn.y = self->mSnakeYaw;
    LiquidTurnToSnake(self);
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (time > 56) {
        if (self->mCommand == 14) {
            self->mIsDone = 1;
        }
        LiquidSet(self, LiquidStandUp);
        return;
    }
    if (self->mBody.mMotion->mLayers->mFrame < 8) {
        self->mControl.mStep.x += STEP_X(12, self->mSnakeYaw);
        self->mControl.mStep.z += STEP_Z(12, self->mSnakeYaw);
    }
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidStepsRight(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, kMotionToRight, 40);
    }
    if (time == 28) {
        LiquidPlayMotion(self, kMotionToRight, 40);
    }
    self->mControl.mRotation.y = self->mControl.mTurn.y = self->mSnakeYaw;
    LiquidTurnToSnake(self);
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (time > 56 || self->mCommand != 15) {
        if (self->mCommand == 15) {
            self->mIsDone = 1;
        }
        LiquidSet(self, LiquidStandUp);
        return;
    }
    if (self->mBody.mMotion->mLayers->mFrame < 8) {
        self->mControl.mStep.x += STEP_X(12, self->mSnakeYaw);
        self->mControl.mStep.z += STEP_Z(12, self->mSnakeYaw);
    }
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidDodgeLeft(Liquid* self, s32 time) {
    s32 side;

    if (time == 0) {
        LiquidPlayMotion(self, kMotionToLeft, 40);
    }
    self->mControl.mRotation.y = self->mControl.mTurn.y = self->mSnakeYaw;
    LiquidTurnToSnake(self);
    if (LiquidFellOff(self)) {
        return;
    }
    if (self->mCommand != 10) {
        if (LiquidObey(self)) {
            LiquidEndSecond(self);
            return;
        }
        LiquidSet(self, LiquidStandUp);
        return;
    }
    if (self->mBody.mMotion->mLayers->mFrame < 8) {
        self->mControl.mStep.x += STEP_X(64, self->mSnakeYaw);
        self->mControl.mStep.z += STEP_Z(64, self->mSnakeYaw);
        side = (self->mSnakeYaw - 0x400) & 0xFFF;
        self->mControl.mStep.x += STEP_X(48, side);
        self->mControl.mStep.z += STEP_Z(48, side);
    }
}

static void LiquidDodgeRight(Liquid* self, s32 time) {
    s32 side;

    if (time == 0) {
        LiquidPlayMotion(self, kMotionToRight, 40);
    }
    self->mControl.mRotation.y = self->mControl.mTurn.y = self->mSnakeYaw;
    LiquidTurnToSnake(self);
    if (LiquidFellOff(self)) {
        return;
    }
    if (self->mCommand != 11) {
        if (LiquidObey(self)) {
            LiquidEndSecond(self);
            return;
        }
        LiquidSet(self, LiquidStandUp);
        return;
    }
    if (self->mBody.mMotion->mLayers->mFrame < 8) {
        self->mControl.mStep.x += STEP_X(64, self->mSnakeYaw);
        self->mControl.mStep.z += STEP_Z(64, self->mSnakeYaw);
        side = (self->mSnakeYaw + 0x400) & 0xFFF;
        self->mControl.mStep.x += STEP_X(48, side);
        self->mControl.mStep.z += STEP_Z(48, side);
    }
}

static void LiquidPunch(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, kMotionLeftFist, 40);
        self->mControl.mTurn.y = self->mWay;
    }
    if (time == 6) {
        LiquidStrike(self, 0);
    }
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (COMES_TO_END(self)) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidStandUp);
        return;
    }
    if (time < 8) {
        self->mControl.mStep.x = STEP_X(128, self->mSnakeYaw);
        self->mControl.mStep.z = STEP_Z(128, self->mSnakeYaw);
    }
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidPunch2(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, kMotionRightFist, 40);
        self->mControl.mTurn.y = self->mWay;
    }
    if (time == 14) {
        LiquidStrike(self, 1);
    }
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (COMES_TO_END(self)) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidStandUp);
        return;
    }
    if (time < 16) {
        self->mControl.mStep.x = STEP_X(24, self->mSnakeYaw);
        self->mControl.mStep.z = STEP_Z(24, self->mSnakeYaw);
    }
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidTwoPunches(Liquid* self, s32 time) {
    if (time == 0) {
        self->mControl.mTurn.y = self->mSnakeYaw;
        LiquidPlayMotion(self, kMotionRightFist, 40);
    }
    if (time == 12) {
        LiquidStrike(self, 1);
        SoundPlayFull(&self->mControl.mPosition, 0x38);
    }
    if (time == 60) {
        LiquidPlayMotion(self, kMotionLeftFist, 40);
    }
    if (time == 68) {
        LiquidStrike(self, 0);
        SoundPlayFull(&self->mControl.mPosition, 0x38);
    }
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (self->mHasHit) {
        SoundPlayFull(&self->mControl.mPosition, 0x34);
        self->mHasHit = 0;
    }
    if (COMES_TO_END(self)) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidStandUp);
        return;
    }
    /* Both by the sine: the authors' mistake, he slides askew. */
    self->mControl.mStep.x = STEP_X(5, self->mSnakeYaw);
    self->mControl.mStep.z = STEP_X(5, self->mSnakeYaw);
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidKick(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, kMotionKick, 40);
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (time == 8) {
        LiquidStrike(self, 9);
        SoundPlayFull(&self->mControl.mPosition, 0x39);
    }
    if (self->mHasHit) {
        SoundPlayFull(&self->mControl.mPosition, 0x34);
        self->mHasHit = 0;
    }
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (COMES_TO_END(self)) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidStandUp);
    }
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidHighKick(Liquid* self, s32 time) {
    Control* control = &self->mControl;

    if (time == 0) {
        LiquidPlayMotion(self, kMotionSpinKick, 40);
        control->mTurn.y = self->mSnakeYaw;
    }
    if (time == 20) {
        SoundPlayFull(&control->mPosition, 0x39);
    }
    if (time == 24) {
        LiquidStrike(self, 3);
    }
    if (self->mHasHit == 1) {
        SoundPlayFull(&control->mPosition, 0x35);
        self->mHasHit = 0;
    }
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (COMES_TO_END(self)) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidStandUp);
        return;
    }
    control->mStep.x = 0.0f;
    control->mStep.z = 0.0f;
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidThrust(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 0x12, 40);
        self->mControl.mTurn.y = self->mWay;
        LiquidSetWalls(self, 1);
    }
    if (time == 24) {
        if (gSnakeStatus & 0x1000) {
            LiquidStrike(self, 8);
        } else {
            LiquidStrike(self, 5);
        }
        SoundPlayFull(&self->mControl.mPosition, 0x7FF);
    }
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (COMES_TO_END(self)) {
        LiquidSetWalls(self, 0);
        self->mIsDone = 1;
        LiquidSet(self, LiquidStandUp);
        return;
    }
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidCharge(Liquid* self, s32 time) {
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (time == 0) {
        LiquidPlayMotion(self, 0x1D, 40);
        SoundPlayAt(0x809, &self->mControl.mPosition, 1);
    }
    if (time < 30) {
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (time == 30) {
        LiquidPlayMotion(self, 0x1E, 40);
    }
    if (time == 34) {
        SoundPlayFull(&self->mControl.mPosition, 0x39);
    }
    if (time == 122) {
        LiquidPlayMotion(self, kMotionStand, 40);
    }
    if (time > 34 && time < 121) {
        LiquidStrike(self, 6);
    }
    if (self->mHasHit) {
        SoundPlayFull(&self->mControl.mPosition, 0x800);
        self->mHasHit = 0;
        self->mTime = 121;
    }
    if (time > 38 && time < 121) {
        Vec4 ahead = {0.0f, 800.0f, 500.0f, 0.0f};
        Vec4 end, way, here;
        f32 angle;

        angle = 3.1415937f * self->mControl.mTurn.y / 2048.0;
        way.x = self->mControl.mTurn.y > 0x800 ? -1.0f : 1.0f;
        way.y = 0.0f;
        if (cos(angle) == 0.0) {
            way.z = 0.0f;
            way.x = sin(angle);
        } else {
            way.z = (1.0 - way.x * sin(angle)) / cos(angle);
        }
        VecSetLength(&way, &way, 100.0f, 100000.0f);
        VecAdd(&self->mControl.mPosition, &way, &end);
        TransformMove(&ahead);
        if (fn_7F10B744(self->mControl.mMap, &self->mControl.mPosition, &end, 0x10F, ~0x40000, ~0x40000)) {
            fn_7F10B7C4(&end);
        }
        here = self->mControl.mPosition;
        here.y = 0.0f;
        end.y = 0.0f;
        VecSubtract(&end, &here, &here);
        if (VecLength(&here) < 1300.0f) {
            self->mTime = 121;
        }
    }
    if (time >= 121) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidStandUp);
        return;
    }
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidSwing(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 0x20, 40);
        LiquidStrikeWide(self, 0);
    }
    if (LiquidFellOff(self)) {
        return;
    }
    if (COMES_TO_END(self)) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidStandUp);
    }
}

static void LiquidCombo(Liquid* self, s32 time) {
    s32 frame;
    s32 speed = 0;

    if (time == 0) {
        LiquidPlayMotion(self, kMotionRightFist, 40);
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (time == 14) {
        LiquidStrike(self, 1);
        SoundPlayFull(&self->mControl.mPosition, 0x38);
    }
    if (time == 24) {
        LiquidPlayMotion(self, kMotionLeftFist, 40);
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (time == 34) {
        LiquidStrike(self, 0);
        SoundPlayFull(&self->mControl.mPosition, 0x38);
    }
    if (time == 42) {
        LiquidPlayMotion(self, kMotionKick, 40);
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (time == 50) {
        LiquidStrike(self, 2);
        SoundPlayFull(&self->mControl.mPosition, 0x39);
    }
    frame = self->mBody.mMotion->mLayers->mFrame;
    switch (self->mMotion) {
    case kMotionLeftFist:
        if (frame < 4) {
            speed = 128;
        } else {
            speed = 4;
        }
        break;
    case kMotionRightFist:
        if (frame < 8) {
            speed = 24;
        } else {
            speed = 4;
        }
        break;
    case kMotionKick:
        if (frame < 1) {
            speed = 128;
        } else {
            speed = 4;
        }
        break;
    case kMotionSpinKick:
        if (frame < 4) {
            speed = 48;
        } else {
            speed = 4;
        }
        break;
    }
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (time == 80) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidStandUp);
        return;
    }
    self->mControl.mStep.x = STEP_X(speed, self->mSnakeYaw);
    self->mControl.mStep.z = STEP_Z(speed, self->mSnakeYaw);
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidSlowCombo(Liquid* self, s32 time) {
    s32 frame;
    s32 speed = 0;

    if (time == 0) {
        self->mControl.mTurn.y = self->mSnakeYaw;
        LiquidPlayMotion(self, kMotionRightFist, 40);
    }
    if (time == 12) {
        LiquidStrike(self, 1);
        SoundPlayFull(&self->mControl.mPosition, 0x38);
    }
    if (time == 60) {
        LiquidPlayMotion(self, kMotionLeftFist, 40);
    }
    if (time == 68) {
        LiquidStrike(self, 0);
        SoundPlayFull(&self->mControl.mPosition, 0x38);
    }
    if (time == 96) {
        LiquidPlayMotion(self, kMotionKick, 40);
    }
    if (time == 104) {
        LiquidStrike(self, 2);
        SoundPlayFull(&self->mControl.mPosition, 0x39);
    }
    if (time == 176) {
        LiquidPlayMotion(self, kMotionStand, 40);
    }
    if (self->mHasHit) {
        self->mControl.mRotation.y = self->mSnakeYaw;
        self->mControl.mTurn.y = self->mSnakeYaw;
        if (time <= 30) {
            SoundPlayFull(&self->mControl.mPosition, 0x34);
        } else {
            SoundPlayFull(&self->mControl.mPosition, 0x35);
        }
        self->mHasHit = 0;
    }
    frame = self->mBody.mMotion->mLayers->mFrame;
    switch (self->mMotion) {
    case kMotionLeftFist:
        if (frame < 4) {
            speed = 128;
        } else {
            speed = 4;
        }
        break;
    case kMotionRightFist:
        if (frame < 8) {
            speed = 24;
        } else {
            speed = 4;
        }
        break;
    case kMotionKick:
        if (frame < 1) {
            speed = 128;
        } else {
            speed = 4;
        }
        break;
    case kMotionSpinKick:
        if (frame < 4) {
            speed = 48;
        } else {
            speed = 4;
        }
        break;
    }
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (time == 177) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidStandUp);
        return;
    }
    if (self->mMotion != 0xA && self->mMotion != 0x28) {
        self->mControl.mStep.x = STEP_X((speed / 2), self->mControl.mRotation.y);
        self->mControl.mStep.z = STEP_Z((speed / 2), self->mControl.mRotation.y);
    }
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidLeftCombo(Liquid* self, s32 time) {
    s32 frame, side;
    s32 speed = 0;

    if (time == 0) {
        LiquidPlayMotion(self, kMotionToLeft, 40);
    }
    if (time == 28) {
        LiquidPlayMotion(self, kMotionToLeft, 40);
    }
    if (time < 56) {
        speed = 24;
        self->mControl.mRotation.y = self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (time == 56) {
        LiquidPlayMotion(self, kMotionRightFist, 40);
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (time == 92) {
        LiquidPlayMotion(self, kMotionLeftFist, 40);
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (time == 114) {
        LiquidPlayMotion(self, kMotionKick, 40);
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    frame = self->mBody.mMotion->mLayers->mFrame;
    switch (self->mMotion) {
    case kMotionLeftFist:
        if (frame < 4) {
            speed = 128;
        } else {
            speed = 4;
        }
        break;
    case kMotionRightFist:
        if (frame < 8) {
            speed = 24;
        } else {
            speed = 4;
        }
        break;
    case kMotionKick:
        if (frame < 1) {
            speed = 128;
        } else {
            speed = 4;
        }
        break;
    case kMotionSpinKick:
        if (frame < 4) {
            speed = 48;
        } else {
            speed = 4;
        }
        break;
    }
    if (self->mHasHit) {
        self->mTime = 140;
    }
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (time == 150) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidStandUp);
        return;
    }
    if (time < 56) {
        self->mControl.mStep.x += STEP_X(speed, self->mSnakeYaw);
        self->mControl.mStep.z += STEP_Z(speed, self->mSnakeYaw);
        side = (self->mSnakeYaw - 0x400) & 0xFFF;
        self->mControl.mStep.x += STEP_X(48, side);
        self->mControl.mStep.z += STEP_Z(48, side);
    } else {
        self->mControl.mStep.x = STEP_X(speed, self->mSnakeYaw);
        self->mControl.mStep.z = STEP_Z(speed, self->mSnakeYaw);
    }
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidRightCombo(Liquid* self, s32 time) {
    s32 frame, side;
    s32 speed = 0;

    if (time == 0) {
        LiquidPlayMotion(self, kMotionToRight, 40);
    }
    if (time == 28) {
        LiquidPlayMotion(self, kMotionToRight, 40);
    }
    if (time < 56) {
        speed = 24;
        self->mControl.mRotation.y = self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (time == 56) {
        LiquidPlayMotion(self, kMotionRightFist, 40);
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (time == 92) {
        LiquidPlayMotion(self, kMotionLeftFist, 40);
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (time == 114) {
        LiquidPlayMotion(self, kMotionKick, 40);
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    frame = self->mBody.mMotion->mLayers->mFrame;
    switch (self->mMotion) {
    case kMotionLeftFist:
        if (frame < 4) {
            speed = 128;
        } else {
            speed = 4;
        }
        break;
    case kMotionRightFist:
        if (frame < 8) {
            speed = 24;
        } else {
            speed = 4;
        }
        break;
    case kMotionKick:
        if (frame < 1) {
            speed = 128;
        } else {
            speed = 4;
        }
        break;
    case kMotionSpinKick:
        if (frame < 4) {
            speed = 48;
        } else {
            speed = 4;
        }
        break;
    }
    if (self->mHasHit) {
        self->mTime = 140;
    }
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (time == 150) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidStandUp);
        return;
    }
    if (time < 56) {
        self->mControl.mStep.x += STEP_X(speed, self->mSnakeYaw);
        self->mControl.mStep.z += STEP_Z(speed, self->mSnakeYaw);
        side = (self->mSnakeYaw + 0x400) & 0xFFF;
        self->mControl.mStep.x += STEP_X(48, side);
        self->mControl.mStep.z += STEP_Z(48, side);
    } else {
        self->mControl.mStep.x = STEP_X(speed, self->mSnakeYaw);
        self->mControl.mStep.z = STEP_Z(speed, self->mSnakeYaw);
    }
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidDodge(Liquid* self, s32 time) {
    s32 speed, side;

    if (time == 0) {
        if (gFrames % 2) {
            LiquidPlayMotion(self, kMotionToLeft, 40);
        } else {
            LiquidPlayMotion(self, kMotionToRight, 40);
        }
    }
    self->mControl.mRotation.y = self->mControl.mTurn.y = self->mSnakeYaw;
    LiquidTurnToSnake(self);
    if (LiquidFellOff(self)) {
        return;
    }
    if (time > 28) {
        LiquidSet(self, LiquidStandUp);
        return;
    }
    if (self->mBody.mMotion->mLayers->mFrame < 8) {
        self->mControl.mStep.x += STEP_X(24, self->mSnakeYaw);
        self->mControl.mStep.z += STEP_Z(24, self->mSnakeYaw);
        if (self->mMotion == kMotionToLeft) {
            side = self->mSnakeYaw - 0x400;
        } else {
            side = self->mSnakeYaw + 0x400;
        }
        speed = self->mBody.mMotion->mLayers->mFrame < 2 ? 128 : 64;
        side &= 0xFFF;
        self->mControl.mStep.x += STEP_X(speed, side);
        self->mControl.mStep.z += STEP_Z(speed, side);
    }
    TargetTurnOn(&self->mTarget, kTouched);
}

void LiquidHurt(Liquid* self, s32 time) {
    Control* control = &self->mControl;

    if (time == 0) {
        LiquidPlayMotion(self, 0x13, 40);
        if (self->mLife < 0) {
            self->mLife = 0;
        }
        SpeechStop(3);
        SoundPlayFull(&control->mPosition, 0x34);
        SoundPlayAt(0x80B, &self->mControl.mPosition, 1);
    }
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidForgetHit(self)) {
        return;
    }
    if (time > 30) {
        self->mIsDone = 1;
        self->mHitKind = 0;
        LiquidSet(self, LiquidStandUp);
        self->mSafeTime = 30;
        return;
    }
    TargetTurnOn(&self->mTarget, kTouched);
}

void LiquidThrownBack(Liquid* self, s32 time) {
    Control* control;

    if (LiquidFellOff(self)) {
        return;
    }
    control = &self->mControl;
    if (time == 0) {
        LiquidPlayMotion(self, 0x14, 40);
        if (self->mLife < 0) {
            self->mLife = 0;
        }
        SpeechStop(3);
        SoundPlayFull(&control->mPosition, 0x35);
        SoundPlayAt(0x80B, &self->mControl.mPosition, 1);
    }
    if (time > 20) {
        self->mWasBeaten = 0;
        self->mIsDone = 1;
        self->mHitKind = 0;
        LiquidSet(self, LiquidStandUp);
        self->mSafeTime = 60;
        return;
    }
    if (time < 6) {
        control->mStep.x = -(AngleSin(self->mSnakeYaw) * 256) / 4096;
        control->mStep.z = -(AngleCos(self->mSnakeYaw) * 256) / 4096;
    }
    TargetTurnOn(&self->mTarget, kTouched);
}

static void LiquidGuardHit(Liquid* self, s32 time) {
    Control* control = &self->mControl;

    if (time == 0) {
        LiquidPlayMotion(self, 0x1F, 40);
        SoundPlayFull(&control->mPosition, 0x39);
    }
    self->mFall = -1000;
    if (LiquidFellOff(self)) {
        return;
    }
    if (self->mCommand == 9) {
        return;
    }
    self->mIsDone = 1;
    if (LiquidObey(self)) {
        LiquidEndSecond(self);
        return;
    }
    LiquidSet(self, LiquidStandUp);
}

void LiquidFall(Liquid* self, s32 time) {
    Control* control;

    if (LiquidFellOff(self)) {
        return;
    }
    control = &self->mControl;
    if (time == 0) {
        LiquidPlayMotion(self, 0x15, 40);
        if (self->mLife < 0) {
            self->mLife = 0;
        }
        SpeechStop(3);
        SoundPlayFull(&control->mPosition, 0x35);
        SoundPlayAt(0x80B, &self->mControl.mPosition, 1);
        control->mRotation.y = control->mTurn.y = self->mSnakeYaw;
    }
    self->x828_ = 1;
    if (time == 20) {
        SoundPlayFull(&self->mControl.mPosition, 0x7FC);
    }
    if (COMES_TO_END(self)) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidLie);
        return;
    }
    control->mStep.x *= 0.5f;
    control->mStep.z *= 0.5f;
}

static void LiquidLie(Liquid* self, s32 time) {
    s32 length;

    if (time == 0) {
        LiquidPlayMotion(self, 0x16, 40);
        if (self->mLife > 30) {
            self->mTime = 60;
        }
    }
    if (LiquidFellOff(self)) {
        return;
    }
    /* the less he has left, the longer he lies */
    length = (255 - self->mLife) / 25 * 2;
    self->x828_ = 1;
    if (time > length) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidGetUp);
    }
}

static void LiquidGetUp(Liquid* self, s32 time) {
    Control* control;

    if (LiquidFellOff(self)) {
        return;
    }
    control = &self->mControl;
    if (time == 0) {
        control->x40_ = 250;
        LiquidPlayMotion(self, 0x17, 40);
        LiquidSetWalls(self, 1);
    }
    if (time == 24) {
        SoundPlayFull(&control->mPosition, 0x801);
    }
    if (time == 105) {
        LiquidStrike(self, 4);
    }
    if (self->mHasHit) {
        SoundPlayFull(&control->mPosition, 0x35);
        self->mHasHit = 0;
    }
    if (time == 82) {
        SoundPlayAt(2, &control->mPosition, 0);
    }
    if (time == 86) {
        SoundPlayAt(3, &control->mPosition, 0);
    }
    if (COMES_TO_END(self)) {
        control->x40_ = 450;
        LiquidSetWalls(self, 0);
        self->mIsDone = 1;
        self->mHitKind = 0;
        LiquidSet(self, LiquidStandUp);
        return;
    }
    if (time < 64) {
        self->x828_ = 1;
    }
}

static void LiquidThrown(Liquid* self, s32 time) {
    if (time == 0) {
        SpeechStop(3);
        LiquidPlayMotion(self, 0x18, 40);
        SoundPlayAt(0x80B, &self->mControl.mPosition, 1);
        self->mTarget.mDamage->mLife -= self->mThrowLoss;
        self->mTarget.mDamage->x16_ -= self->mThrowLoss;
        if (self->mLife < 0) {
            self->mLife = 0;
        }
    }
    if (LiquidFellOff(self)) {
        return;
    }
    if (time == 42) {
        SpeechStop(3);
        SoundPlayFull(&self->mControl.mPosition, 0x7FC);
        SoundPlayAt(0x80C, &self->mControl.mPosition, 1);
    }
    if (COMES_TO_END(self)) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidStandUp);
        return;
    }
    self->x828_ = 1;
}

static void LiquidHang(Liquid* self, s32 time) {
    Control* control = &self->mControl;

    if (time == 0) {
        self->mBody.mFlags |= 1;
        self->mEdge = LiquidEdgeAt(self, &control->mPosition, &control->mTurn.y);
        if (self->mTag.mIsShown == 0 && self->mTag.mNumber >= 0 && self->mTag.mPocket.mCount == 0) {
            Vec4 at;

            switch (self->mEdge) {
            case 0:
                at.x = 1525.0f;
                at.y = 9575.0f;
                at.z = 5750.0f;
                break;
            case 1:
            case 7:
                at.z = control->mPosition.z;
                at.y = 500.0f + self->mEdgeHeight;
                at.x = 1575.0f;
                break;
            case 3:
                at.y = 500.0f + self->mEdgeHeight;
                at.x = -1550.0f;
                at.z = control->mPosition.z;
                break;
            case 4:
                at.y = 500.0f + self->mEdgeHeight;
                at.x = control->mPosition.x;
                at.z = -300.0f;
                break;
            case 5:
                at.y = 500.0f + self->mEdgeHeight;
                at.x = 5375.0f;
                at.z = control->mPosition.z;
                break;
            case 6:
                at.y = 500.0f + self->mEdgeHeight;
                at.z = 2500.0f;
                at.x = control->mPosition.x;
                break;
            case 2:
                at.y = 500.0f + self->mEdgeHeight;
                at.z = 2500.0f;
                at.x = control->mPosition.x;
                break;
            }
            if (at.x < 6100.0f && at.x > -2500.0f && at.z > -900.0f && at.z < 6500.0f) {
                fn_7F14B02C(&self->mTag.mPocket, &at, 0, self->mTag.mNumber, 1.0f);
                self->mTag.mIsShown = -1;
                ActorEnd(self->mTagChain);
            }
        }
        self->mDrop = kLiquidHangs;
        control->mStep.x = 0.0f;
        control->mStep.z = 0.0f;
        LiquidPlayMotion(self, 0x1A, 40);
        SoundPlayFull(&control->mPosition, 0x7FD);
        return;
    }
    if (time == 52) {
        self->mBody.mFlags &= ~1;
        LiquidPlayMotion(self, 0x1B, 40);
    } else if (time == 116) {
        switch (self->mEdge) {
        case 2:
            control->mPosition.z += 150.0f;
            break;
        case 0:
        case 6:
            control->mPosition.z += 250.0f;
            break;
        case 4:
            control->mPosition.z -= 100.0f;
            break;
        case 1:
            control->mPosition.x -= 150.0f;
            break;
        case 5:
        case 7:
            control->mPosition.x += 200.0f;
            break;
        }
        LiquidPlayMotion(self, 0x1C, 40);
        SoundPlayFull(&control->mPosition, 0x7FE);
    }
    if (time > 120 && COMES_TO_END(self)) {
        self->mControl.mHeight = self->mBody.mHeight = 838.0f;
        self->mControl.mTurn.x = 0;
        LiquidPlayMotion(self, kMotionStand, 40);
        self->mDrop = kLiquidStands;
        self->mIsDone = 1;
        self->mSafeTime = 60;
        LiquidSet(self, LiquidStandUp);
        return;
    }
    if (time < 155) {
        control->mStep.x = 0.0f;
        control->mStep.z = 0.0f;
    }
}

static Vec4 sHeld = {34.0f, 65.0f, 223.0f, 0.0f};

/* He goes where Snake's arm has him, but not through a wall. */
static void LiquidToSnake(Liquid* self) {
    Vec4 way, to, at;
    Control* holder = (Control*)self->mTouch.mOther->x0_;
    f32 length;

    at = holder->mPosition;
    TransformMake(&at, &holder->mRotation);
    TransformPoints(&sHeld, &to, 1);
    at.y = holder->x38_[1] + holder->x38_[0];
    if (fn_7F10B744(self->mControl.mMap, &at, &to, 0xF, 0x20, 0x20)) {
        fn_7F10B7A4(&way);
        length = VecLength(&way) - 8.0f;
        if (length <= 0.0f) {
            length = 0.0f;
        }
        VecSetLength(&way, &way, 1.0f, length);
        PSVEC4Add(&at, &way, &to);
    }
    self->mControl.mTurn.y = ((Control*)self->mTouch.mOther->x0_)->mRotation.y;
    self->mControl.mStep.x += to.x - self->mControl.mPosition.x;
    self->mControl.mStep.z += to.z - self->mControl.mPosition.z;
    self->mControl.mPosition.y = EaseFIn(self->mControl.mPosition.y, to.y, 0);
}

static void LiquidHeld(Liquid* self, s32 time) {
    gPads[0].mButtons |= kPadSquare;
    if (time == 0) {
        lbl_80561908 = 1;
        PadSetFlags(0, kPadMasked | kPadMaskedByScript);
        PadMaskOutMore(0, kButtons);
        LiquidPlayMotion(self, 0x19, 40);
        self->mControl.mTurn = gSnakeControl->mRotation;
        LiquidToSnake(self);
        fn_7F042C94(SnakeActorPtr, 0, 0x16E, 0, kBones, 4);
        SpeechStop(3);
        SoundPlayAt(0x80C, &self->mControl.mPosition, 1);
        self->mTarget.mFlags &= ~2;
        if (self->mTouch.mOther != NULL) {
            self->mTouch.mOther->xc_ |= 1;
            self->mTouch.mOther->xc_ &= ~0x8000;
            self->mTouch.mOther = NULL;
        }
        self->mTouch.xc_ = 0;
        LiquidSetWalls(self, 1);
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (self->mDrop == kLiquidHangs) {
        PadMaskIn(0, kButtons);
        PadClearFlags(0, kPadMasked | kPadMaskedByScript);
        self->mIsDone = 1;
        return;
    }
    if (time == 35) {
        SoundPlayFull(&self->mControl.mPosition, 0x811);
    }
    self->xa70_ |= 8;
    if (time == 130) {
        gPads[0].mButtons &= ~kPadSquare;
        lbl_80580B44->mDamage->mLife -= self->mForces[0];
        NewPadVibration(gLiquidShakes1, 1);
        NewPadVibration(gLiquidShakes2, 2);
        SoundPlayAt(0x33, &self->mControl.mPosition, 1);
    }
    if (time == 165 && !(gSnakeStatus & 0x1000)) {
        fn_7F042C94(SnakeActorPtr, 0, 0x7B, 0, kBones, 4);
    }
    if (COMES_TO_END(self)) {
        LiquidSetWalls(self, 0);
        PadMaskIn(0, kButtons);
        PadClearFlags(0, kPadMasked | kPadMaskedByScript);
        self->mIsDone = 1;
        LiquidSet(self, LiquidStandUp);
    }
}

static void LiquidHitFunc(Target* attack, Target* target, void* data) {
    ((Liquid*)data)->mHasHit = 1;
}

/* Such attacks hit a target, or don't. */
static void TargetTurnOn(Target* target, s32 kinds) {
    target->mFlags |= kinds;
    target->mHit |= kinds;
}

/* The same code as LiquidSet. */
static void LiquidSetBySnake(Liquid* self, LiquidFunc act) {
    self->mAct = act;
    self->mTime = 0;
    self->mControl.mTurn.z = 0;
    self->mControl.mTurn.x = 0;
}

static void TargetTurnOff(Target* target, s32 kinds) {
    target->mFlags &= ~kinds;
    target->mHit &= ~kinds;
}

static void LiquidEndSecond(Liquid* self) {
    self->mAct2 = NULL;
    self->mTime2 = 0;
    self->mControl.mTurn.z = 0;
    self->mControl.mTurn.x = 0;
}

static void LiquidPlayMotion(Liquid* self, s32 motion, s32 frames) {
    self->mMotion = motion;
    fn_7F042C94(&self->mBody, 0, sMotions[motion], 0, kBones, frames);
    fn_7F110BF4(self->mBody.mMotion, 5.0f);
    self->mBody.mMotion->mLayers->mFlags |= 0x80000000;
}