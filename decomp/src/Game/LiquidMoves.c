#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Pad.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Ground.h"
#include "Game/LiquidFight.h"
#include "Game/PadVibration.h"
#include "Game/SoundPlace.h"
#include "Game/SpeechQueue.h"
#include "Game/Status.h"
#include "Game/Walls.h"
#include "Runtime/Math.h"
#include "Sdk/MTX.h"

/* What Liquid does in the fight on top of Metal Gear Rex: one function for each move. A twin of LiquidActs.c, with stronger blows and other
 * moves in between (a guess: for later in the fight). The names of the moves are guesses from their motions. */

#define PI 3.1415937f                       /* the game's */

enum {
    kBlend = 40,                            /* frames from one motion to the next */
    kChest = 12,                            /* the bone that turns to Snake */
    kTouchable = 0x97,                      /* flags of his target that are on while a move leaves him open */
    kAtEnd = 4,                             /* MotionLayer.mFlags */
    kBlow = 0x1000001,                      /* Target.mFlags */
    kHeldButtons = 0xF818                   /* what Snake can't press while he holds him */
};



static void LiquidGo(Liquid* self, s32 time);
static void LiquidRaiseGuard(Liquid* self, s32 time);
static void LiquidLowerGuard(Liquid* self, s32 time);
static void LiquidWalk(Liquid* self, s32 time);
static void LiquidRun(Liquid* self, s32 time);
static void LiquidCircle(Liquid* self, s32 time);
static void LiquidGuard(Liquid* self, s32 time);
static void LiquidCircle2(Liquid* self, s32 time);
static void LiquidGuardStep(Liquid* self, s32 time);
static void LiquidWatch(Liquid* self, s32 time);
static void LiquidDash(Liquid* self, s32 time);
static void LiquidStepsLeft(Liquid* self, s32 time);
static void LiquidStepsRight(Liquid* self, s32 time);
static void LiquidDodgeLeft(Liquid* self, s32 time);
static void LiquidDodgeRight(Liquid* self, s32 time);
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
static void LiquidDodge(Liquid* self, s32 time);
static void LiquidGuardHit(Liquid* self, s32 time);
static void LiquidThrown(Liquid* self, s32 time);
static void LiquidHang(Liquid* self, s32 time);
static void LiquidHeld(Liquid* self, s32 time);
static void LiquidMove(Liquid* self);
static void LiquidHitFunc(Target* attack, Target* target, void* data);

static void LiquidFindSnake(Liquid* self) {
    Vec4 way;

    VecSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
    way.y = 0.0f;
    self->mSnakeYaw = VecYaw(&way);
    self->mSnakeDistance = (s32)VecLength(&way) - 100;
}

void LiquidAct(Liquid* self) {
    SpeechUpdate();
    LiquidFindSnake(self);
    LiquidThink(self);
    LiquidMove(self);
    LiquidEffectsRun(self);
}

static void TargetTurnOn(Target* target, s32 flags) {
    target->mFlags |= flags;
    target->mHit |= flags;
}

static void LiquidButtonHeld(Liquid* self, s32 on) {
}

/* The same code as LiquidSet, for what Snake does to him. */
static void LiquidSetBySnake(Liquid* self, LiquidFunc act) {
    self->mAct = act;
    self->mTime = 0;
    self->mControl.mTurn.z = 0;
    self->mControl.mTurn.x = 0;
}

static void TargetTurnOff(Target* target, s32 flags) {
    target->mFlags &= ~flags;
    target->mHit &= ~flags;
}

static void LiquidEndSecond(Liquid* self) {
    self->mAct2 = NULL;
    self->mTime2 = 0;
    self->mControl.mTurn.z = 0;
    self->mControl.mTurn.x = 0;
}

static s16 sMotions[] = {
    0, 0, 1, 2, 37, 2, 36, 38, 3, 4, 23, 7, 5, 6, 9, 8, 11, 10, 29, 12, 13,
    17, 18, 19, 15, 16, 20, 21, 22, 27, 24, 25, 26, 30, 31, 32, 33, 34, 35, 28, 39, 40
};

static void LiquidPlayMotion(Liquid* self, s32 motion, s32 frames) {
    self->mMotion = motion;
    fn_7F042C94(&self->mBody, 0, sMotions[motion], 0, 0xFFFFFF, frames);
    fn_7F110BF4(self->mBody.mMotion, 5.0f);
    self->mBody.mMotion->mLayers->mFlags |= 0x80000000;
}

/* Which edge he hangs on after his fall, and puts him there. Returns 0 to 7: around the place. */
static s32 LiquidEdgeAt(Liquid* self, Vec4* at, s16* yaw) {
    s32 x = (s32)at->x;
    s32 z = (s32)at->z;

    self->mControl.mTurn.z = 0;
    self->mControl.mTurn.x = 0;
    if (z > 6500) {
        self->mControl.mTurn.x = 250;
        *yaw = 0x800;
        self->mEdgeHeight = 8675.0f;
        self->mControl.mPosition.x = 1400.0f;
        self->mControl.mPosition.z = 7250.0f;
        return 0;
    }
    if (z < -650) {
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
    }
    if (x < -2000) {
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
    }
    if (x < 400) {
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
    }
    if (x < 1175) {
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
    }
    if (x < 2625) {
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
    }
    if (x < 5775) {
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
    }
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

/* Begins the move that he has decided on. 0: there is none. */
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

static s32 LiquidForgetHit(Liquid* self) {
    if (((s32)self->mTarget.mHit & 1) && (self->mHitBy.mFlags & 1)) {
        self->mTarget.mDamage->mForce = 0;
        self->mTarget.mHit = 0;
        return 1;
    }
    return 0;
}

static Vec4 sMiddle = {2500.0f, 7000.0f, 500.0f, 0.0f};
static Vec4 sBlow0 = {-200.0f, 700.0f, 800.0f, 0.0f};       /* where his blows hit, by the number LiquidStrike takes */
static Vec4 sBlow1 = {200.0f, 700.0f, 800.0f, 0.0f};
static Vec4 sBlow2 = {0.0f, 600.0f, 850.0f, 0.0f};
static Vec4 sBlow9 = {0.0f, 0.0f, 900.0f, 0.0f};
static Vec4 sBlow3 = {0.0f, 800.0f, 900.0f, 0.0f};
static Vec4 sBlow4 = {0.0f, 800.0f, 900.0f, 0.0f};
static Vec4 sBlow5 = {0.0f, -1000.0f, 600.0f, 0.0f};
static Vec4 sBlow8 = {0.0f, -2000.0f, 500.0f, 0.0f};
static Vec4 sBlow6 = {0.0f, 700.0f, 500.0f, 0.0f};
static Vec4 sBlow7 = {0.0f, 700.0f, 0.0f, 0.0f};
static Vec4 sSize = {200.0f, 400.0f, 550.0f, 0.0f};
static Vec4 sSizeLow = {200.0f, 400.0f, 300.0f, 0.0f};
static Vec4 sSizeKick = {200.0f, 500.0f, 700.0f, 0.0f};
static Vec4 sSizeWide = {400.0f, 500.0f, 700.0f, 0.0f};
static Vec4 sPush = {0.0f, 0.0f, 50.0f, 0.0f};
static Vec4 sNoPush = {0.0f, 0.0f, 0.0f, 0.0f};
static Vec4 sPushAside = {5.0f, 200.0f, 100.0f, 0.0f};
static Vec4 sHeld = {34.0f, 65.0f, 223.0f, 0.0f};           /* from Snake to him */

/* 1: he went over the edge, and hangs there now. */
static s32 LiquidFellOff(Liquid* self) {
    Vec4 to;

    if (self->mControl.mPosition.y < 5000.0f) {
        self->mControl.mPosition.x = 2000.0f;
        self->mControl.mPosition.y = 12100.0f;
        self->mControl.mPosition.z = 500.0f;
        self->mFall = 0;
        return 0;
    }
    if (fn_7F10B744(self->mControl.mMap, &sMiddle, &self->mControl.mPosition, 0x204, 0, 8)) {
        fn_7F10B7A4(&to);
        if (to.x == 0.0f && to.z == 0.0f) {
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

/* 1: Snake holds or throws him. */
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

static s32 LiquidWasHitOnGuard(Liquid* self) {
    if ((s32)self->mTarget.mHit & 1) {
        if (self->mHitBy.mFlags & 1) {
            if (self->mHitBy.mKind & 0x30100000000LL) {
                self->mTarget.mDamage->x00_ = lbl_7F493220;
                LiquidSet(self, LiquidGuardHit);
            }
            if (self->mHitBy.mKind & 0x200000000LL) {
                LiquidSet(self, LiquidDodge);
            }
        }
        self->mTarget.mDamage->mForce = 0;
        self->mTarget.mHit = 0;
        return 1;
    }
    return LiquidIsGrabbed(self) != 0;
}

static s32 LiquidWasHit(Liquid* self) {
    if (LiquidForgetHit(self)) {
        TargetTurnOff(&self->mTarget, kTouchable);
        return 1;
    }
    if (LiquidIsGrabbed(self)) {
        TargetTurnOff(&self->mTarget, kTouchable);
        return 1;
    }
    return 0;
}

/* A blow, for this frame. Returns 1 if one has hit. */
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
        TargetInit(target, kBlow, self->mControl.mMap, 1, &sSize, &lbl_7F493220);
        TransformDirections(&sPush, &push, 1);
        TargetSetDamage(target, &self->mAttackDamage, 0, 0, 0, self->mForces[0], &push);
        TransformPoints(&sBlow0, &target->mPosition, 1);
        TargetSetFunc(target, LiquidHitFunc, self);
        TargetSetKind(target, 0x10000000000LL);
        break;
    case 1:
        TargetInit(target, kBlow, self->mControl.mMap, 1, &sSize, &lbl_7F493220);
        TransformDirections(&sPush, &push, 1);
        TargetSetDamage(target, &self->mAttackDamage, 0, 0, 0, self->mForces[0], &push);
        TransformPoints(&sBlow1, &target->mPosition, 1);
        TargetSetFunc(target, LiquidHitFunc, self);
        TargetSetKind(target, 0x20000000000LL);
        break;
    case 2:
        TargetInit(target, kBlow, self->mControl.mMap, 1, &sSizeKick, &lbl_7F493220);
        TransformDirections(&sPush, &push, 1);
        TargetSetDamage(target, &self->mAttackDamage, 0, 0, 0, self->mForces[1], &push);
        TransformPoints(&sBlow2, &target->mPosition, 1);
        TargetSetKind(target, 0x203E0);
        TargetSetFunc(target, LiquidHitFunc, self);
        break;
    case 3:
        TargetInit(target, kBlow, self->mControl.mMap, 1, &sSizeKick, &lbl_7F493220);
        TransformDirections(&sPush, &push, 1);
        TargetSetDamage(target, &self->mAttackDamage, 0, 0, 0, self->mForces[1], &push);
        TransformPoints(&sBlow3, &target->mPosition, 1);
        TargetSetFunc(target, LiquidHitFunc, self);
        TargetSetKind(target, 0x203E0);
        break;
    case 4:
        TargetInit(target, kBlow, self->mControl.mMap, 1, &sSize, &lbl_7F493220);
        TransformDirections(&sPushAside, &push, 1);
        TargetSetDamage(target, &self->mAttackDamage, 0, 0, 0, self->mForces[2], &push);
        TransformPoints(&sBlow4, &target->mPosition, 1);
        TargetSetFunc(target, LiquidHitFunc, self);
        TargetSetKind(target, 0x203E0);
        break;
    case 5:
        TargetInit(target, kBlow, self->mControl.mMap, 1, &sSizeWide, &lbl_7F493220);
        TransformDirections(&sNoPush, &push, 1);
        TargetSetDamage(target, &self->mAttackDamage, 0, 0, 0, self->mForces[3], &push);
        TransformPoints(&sBlow5, &target->mPosition, 1);
        TargetSetFunc(target, LiquidHitFunc, self);
        TargetSetKind(target, 0x100000000LL);
        break;
    case 6:
        switch (gState->mDifficulty) {
        case 30:
        case 40:
        case 50:
            TargetInit(target, kBlow, self->mControl.mMap, 1, &sSizeLow, &lbl_7F493220);
            break;
        default:
            TargetInit(target, kBlow, self->mControl.mMap, 1, &sSize, &lbl_7F493220);
            break;
        }
        TransformDirections(&sPush, &push, 1);
        TargetSetDamage(target, &self->mAttackDamage, 0, 0, 0, self->mForces[4], &push);
        TransformPoints(&sBlow6, &target->mPosition, 1);
        TargetSetKind(target, 0x203E0);
        TargetSetFunc(target, LiquidHitFunc, self);
        break;
    case 7:
        TargetInit(target, kBlow, self->mControl.mMap, 1, &sSize, &lbl_7F493220);
        TransformDirections(&sPush, &push, 1);
        TargetSetDamage(target, &self->mAttackDamage, 0, 0, 0, 100, &push);
        TargetSetFunc(target, LiquidHitFunc, self);
        TransformPoints(&sBlow7, &target->mPosition, 1);
        break;
    case 8:
        TargetInit(target, kBlow, self->mControl.mMap, 1, &sSize, &lbl_7F493220);
        TransformDirections(&sNoPush, &push, 1);
        TargetSetDamage(target, &self->mAttackDamage, 0, 0, 0, self->mForces[3], &push);
        TransformPoints(&sBlow8, &target->mPosition, 1);
        TargetSetFunc(target, LiquidHitFunc, self);
        TargetSetKind(target, 0x100000000LL);
        break;
    case 9:
        TargetInit(target, kBlow, self->mControl.mMap, 1, &sSizeKick, &lbl_7F493220);
        TransformDirections(&sPush, &push, 1);
        TargetSetDamage(target, &self->mAttackDamage, 0, 0, 0, self->mForces[1], &push);
        TransformPoints(&sBlow9, &target->mPosition, 1);
        TargetSetFunc(target, LiquidHitFunc, self);
        TargetSetKind(target, 0x203E0);
        break;
    }
    TargetAdd(&self->mAttack);
    return self->mHasHit;
}

static s32 LiquidStrikeWide(Liquid* self, s32 which) {
    Vec4 size = {400.0f, 200.0f, 400.0f, 0.0f};
    Vec4 place = {0.0f, 0.0f, 500.0f, 0.0f};
    Vec4 size1 = {1000.0f, 200.0f, 1000.0f, 0.0f};
    Vec4 place1 = {0.0f, 0.0f, -500.0f, 0.0f};
    Vec4 push = {0.0f, 0.0f, 0.0f, 0.0f};
    Target* target = &self->mAttack;
    Vec4* from;
    Vec4* half;

    switch (which) {
    case 1:
        half = &size1;
        from = &place1;
        break;
    default:
        half = &size;
        from = &place;
        break;
    }
    TargetInit(target, kBlow, self->mControl.mMap, 1, half, &lbl_7F493220);
    TargetSetDamage(target, &self->mAttackDamage, 0, 0, 0, self->mForces[0], &push);
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    TransformPoints(from, &target->mPosition, 1);
    TargetAdd(target);
    return 0;
}

static void LiquidTurnToSnake(Liquid* self) {
    s32 pitch, way;

    pitch = (YawOf(self->mSnakeDistance, (s32)(SnakeActorPtr->mObject->mParts[kChest].mMatrix.mRow[3].y -
                                                self->mBody.mObject->mParts[kChest].mMatrix.mRow[3].y)) & 0xFFF) - 0x400;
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

void LiquidStand(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 0, kBlend);
    }
    if (time % 10 == 0) {
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (LiquidFellOff(self)) {
        return;
    }
    LiquidTurnToSnake(self);
    BodyTurnBone(&self->mBody, &self->mTurn, kChest);
    if (LiquidWasHit(self)) {
        return;
    }
    if (LiquidObey(self)) {
        LiquidEndSecond(self);
        return;
    }
    if (self->mWay >= 0) {
        if (self->x858_ != 0) {             /* the same either way */
            LiquidSet(self, LiquidGo);
        } else {
            LiquidSet(self, LiquidGo);
        }
    }
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidGo(Liquid* self, s32 time) {
    s32 way = self->mWay;

    if (time == 0) {
        LiquidPlayMotion(self, 8, kBlend);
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
        LiquidSet(self, LiquidStand);
        LiquidEndSecond(self);
        return;
    }
    self->mControl.mTurn.y = way;
    self->mControl.mStep.x = AngleSin(way) * 64 / 4096;
    self->mControl.mStep.z = AngleCos(way) * 64 / 4096;
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidRaiseGuard(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 6, kBlend);
    }
    if (time == 53) {
        SoundPlayFull(&self->mControl.mPosition, 0x32);
    }
    if (self->mBody.mMotion->mLayers->mFlags & kAtEnd) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidGuard);
    }
}

static void LiquidLowerGuard(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 7, kBlend);
    }
    if (self->mBody.mMotion->mLayers->mFlags & kAtEnd) {
        LiquidPlayMotion(self, 4, kBlend);
    }
    if (self->mCommand != 2) {
        if (LiquidObey(self)) {
            LiquidEndSecond(self);
        } else {
            LiquidSet(self, LiquidStand);
        }
    }
}

static void LiquidWalk(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 1, kBlend);
    }
    LiquidTurnToSnake(self);
    BodyTurnBone(&self->mBody, &self->mTurn, kChest);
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
        } else {
            LiquidSet(self, LiquidStand);
        }
        return;
    }
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidRun(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 2, kBlend);
    }
    LiquidTurnToSnake(self);
    BodyTurnBone(&self->mBody, &self->mTurn, kChest);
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
        } else {
            LiquidSet(self, LiquidStand);
        }
        return;
    }
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidCircle(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 3, kBlend);
    }
    LiquidTurnToSnake(self);
    BodyTurnBone(&self->mBody, &self->mTurn, kChest);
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
        } else {
            LiquidSet(self, LiquidStand);
        }
        return;
    }
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidGuard(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 4, kBlend);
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
        } else {
            LiquidSet(self, LiquidStand);
        }
        return;
    }
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidCircle2(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 3, kBlend);
    }
    LiquidTurnToSnake(self);
    BodyTurnBone(&self->mBody, &self->mTurn, kChest);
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
        } else {
            LiquidSet(self, LiquidStand);
        }
        return;
    }
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidGuardStep(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 5, kBlend);
    }
    LiquidTurnToSnake(self);
    BodyTurnBone(&self->mBody, &self->mTurn, kChest);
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
        } else {
            LiquidSet(self, LiquidStand);
        }
        return;
    }
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidWatch(Liquid* self, s32 time) {
    if (time == 0) {
        if (self->mSnakeDistance < 1000) {
            LiquidPlayMotion(self, 10, kBlend);
        } else {
            LiquidPlayMotion(self, 40, kBlend);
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
        LiquidSet(self, LiquidStand);
    }
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidDash(Liquid* self, s32 time) {
    if (time == 0) {
        if (self->mSnakeDistance < 1000) {
            LiquidPlayMotion(self, 11, kBlend);
        } else {
            LiquidPlayMotion(self, 41, kBlend);
        }
        LiquidSetWalls(self, 1);
    }
    LiquidTurnToSnake(self);
    BodyTurnBone(&self->mBody, &self->mTurn, kChest);
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (self->mWay >= 0) {
        self->mControl.mTurn.y = self->mWay;
    }
    if ((self->mBody.mMotion->mLayers->mFlags & kAtEnd) || self->mCommand != 13 || (s8)self->mControl.mWallCount >= 1) {
        LiquidSetWalls(self, 0);
        self->mIsDone = 1;
        LiquidSet(self, LiquidStand);
        return;
    }
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidStepsLeft(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 12, kBlend);
    }
    if (time == 28) {
        LiquidPlayMotion(self, 12, kBlend);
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
        LiquidSet(self, LiquidStand);
        return;
    }
    if (self->mBody.mMotion->mLayers->mFrame < 8) {
        self->mControl.mStep.x += AngleSin(self->mSnakeYaw) * 12 / 4096;
        self->mControl.mStep.z += AngleCos(self->mSnakeYaw) * 12 / 4096;
    }
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidStepsRight(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 13, kBlend);
    }
    if (time == 28) {
        LiquidPlayMotion(self, 13, kBlend);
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
        LiquidSet(self, LiquidStand);
        return;
    }
    if (self->mBody.mMotion->mLayers->mFrame < 8) {
        self->mControl.mStep.x += AngleSin(self->mSnakeYaw) * 12 / 4096;
        self->mControl.mStep.z += AngleCos(self->mSnakeYaw) * 12 / 4096;
    }
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidDodgeLeft(Liquid* self, s32 time) {
    s32 way;

    if (time == 0) {
        LiquidPlayMotion(self, 12, kBlend);
    }
    self->mControl.mRotation.y = self->mControl.mTurn.y = self->mSnakeYaw;
    LiquidTurnToSnake(self);
    if (LiquidFellOff(self)) {
        return;
    }
    if (self->mCommand != 10) {
        if (LiquidObey(self)) {
            LiquidEndSecond(self);
        } else {
            LiquidSet(self, LiquidStand);
        }
        return;
    }
    if (self->mBody.mMotion->mLayers->mFrame < 8) {
        self->mControl.mStep.x += AngleSin(self->mSnakeYaw) * 64 / 4096;
        self->mControl.mStep.z += AngleCos(self->mSnakeYaw) * 64 / 4096;
        way = (self->mSnakeYaw - 0x400) & 0xFFF;
        self->mControl.mStep.x += AngleSin(way) * 48 / 4096;
        self->mControl.mStep.z += AngleCos(way) * 48 / 4096;
    }
}

static void LiquidDodgeRight(Liquid* self, s32 time) {
    s32 way;

    if (time == 0) {
        LiquidPlayMotion(self, 13, kBlend);
    }
    self->mControl.mRotation.y = self->mControl.mTurn.y = self->mSnakeYaw;
    LiquidTurnToSnake(self);
    if (LiquidFellOff(self)) {
        return;
    }
    if (self->mCommand != 11) {
        if (LiquidObey(self)) {
            LiquidEndSecond(self);
        } else {
            LiquidSet(self, LiquidStand);
        }
        return;
    }
    if (self->mBody.mMotion->mLayers->mFrame < 8) {
        self->mControl.mStep.x += AngleSin(self->mSnakeYaw) * 64 / 4096;
        self->mControl.mStep.z += AngleCos(self->mSnakeYaw) * 64 / 4096;
        way = (self->mSnakeYaw + 0x400) & 0xFFF;
        self->mControl.mStep.x += AngleSin(way) * 48 / 4096;
        self->mControl.mStep.z += AngleCos(way) * 48 / 4096;
    }
}

static void LiquidPunch(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 14, kBlend);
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
    if (self->mBody.mMotion->mLayers->mFlags & kAtEnd) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidStand);
        return;
    }
    if (time < 8) {
        self->mControl.mStep.x = AngleSin(self->mSnakeYaw) * 128 / 4096;
        self->mControl.mStep.z = AngleCos(self->mSnakeYaw) * 128 / 4096;
    }
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidPunch2(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 15, kBlend);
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
    if (self->mBody.mMotion->mLayers->mFlags & kAtEnd) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidStand);
        return;
    }
    if (time < 16) {
        self->mControl.mStep.x = AngleSin(self->mSnakeYaw) * 24 / 4096;
        self->mControl.mStep.z = AngleCos(self->mSnakeYaw) * 24 / 4096;
    }
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidTwoPunches(Liquid* self, s32 time) {
    if (time == 0) {
        self->mControl.mTurn.y = self->mSnakeYaw;
        LiquidPlayMotion(self, 15, kBlend);
    }
    if (time == 12) {
        LiquidStrike(self, 1);
        SoundPlayFull(&self->mControl.mPosition, 0x38);
    }
    if (time == 60) {
        LiquidPlayMotion(self, 14, kBlend);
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
    if (self->mHasHit != 0) {
        SoundPlayFull(&self->mControl.mPosition, 0x34);
        self->mHasHit = 0;
    }
    if (self->mBody.mMotion->mLayers->mFlags & kAtEnd) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidStand);
        return;
    }
    /* the sine twice: the game's mistake */
    self->mControl.mStep.x = AngleSin(self->mSnakeYaw) * 5 / 4096;
    self->mControl.mStep.z = AngleSin(self->mSnakeYaw) * 5 / 4096;
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidKick(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 16, kBlend);
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (time == 8) {
        LiquidStrike(self, 9);
        SoundPlayFull(&self->mControl.mPosition, 0x39);
    }
    if (self->mHasHit != 0) {
        SoundPlayFull(&self->mControl.mPosition, 0x34);
        self->mHasHit = 0;
    }
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (self->mBody.mMotion->mLayers->mFlags & kAtEnd) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidStand);
    }
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidHighKick(Liquid* self, s32 time) {
    Control* control = &self->mControl;

    if (time == 0) {
        LiquidPlayMotion(self, 17, kBlend);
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
    if (self->mBody.mMotion->mLayers->mFlags & kAtEnd) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidStand);
        return;
    }
    control->mStep.z = control->mStep.x = 0.0f;
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidThrust(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 18, kBlend);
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
    if (self->mBody.mMotion->mLayers->mFlags & kAtEnd) {
        LiquidSetWalls(self, 0);
        self->mIsDone = 1;
        LiquidSet(self, LiquidStand);
        return;
    }
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidCharge(Liquid* self, s32 time) {
    if (LiquidFellOff(self)) {
        return;
    }
    if (LiquidWasHit(self)) {
        return;
    }
    if (time == 0) {
        LiquidPlayMotion(self, 29, kBlend);
        SoundPlayAt(0x809, &self->mControl.mPosition, 1);
    }
    if (time < 30) {
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (time == 30) {
        LiquidPlayMotion(self, 30, kBlend);
    }
    if (time == 34) {
        SoundPlayFull(&self->mControl.mPosition, 0x39);
    }
    if (time == 122) {
        LiquidPlayMotion(self, 0, kBlend);
    }
    if (time > 34 && time < 121) {
        LiquidStrike(self, 6);
    }
    if (self->mHasHit != 0) {
        SoundPlayFull(&self->mControl.mPosition, 0x800);
        self->mHasHit = 0;
        self->mTime = 121;
    }
    if (time > 38 && time < 121) {
        Vec4 forward = {0.0f, 800.0f, 500.0f, 0.0f};
        Vec4 goal;
        Vec4 way;
        Vec4 from;
        f32 yaw;

        yaw = PI * self->mControl.mTurn.y / 2048.0;
        way.x = self->mControl.mTurn.y > 0x800 ? -1.0f : 1.0f;
        way.y = 0.0f;
        if (cos(yaw) == 0.0) {
            way.z = 0.0f;
            way.x = sin(yaw);
        } else {
            f64 depth = cos(yaw);

            way.z = (1.0 - way.x * sin(yaw)) / depth;
        }
        VecSetLength(&way, &way, 100.0f, 100000.0f);
        VecAdd(&self->mControl.mPosition, &way, &goal);
        TransformMove(&forward);
        if (fn_7F10B744(self->mControl.mMap, &self->mControl.mPosition, &goal, 0x10F, ~0x40000, ~0x40000)) {
            fn_7F10B7C4(&goal);
        }
        from = self->mControl.mPosition;
        from.y = 0.0f;
        goal.y = 0.0f;
        VecSubtract(&goal, &from, &from);
        if (VecLength(&from) < 1300.0f) {
            self->mTime = 121;
        }
    }
    if (time >= 121) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidStand);
        return;
    }
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidSwing(Liquid* self, s32 time) {
    if (time == 0) {
        LiquidPlayMotion(self, 32, kBlend);
        LiquidStrikeWide(self, 0);
    }
    if (LiquidFellOff(self)) {
        return;
    }
    if (self->mBody.mMotion->mLayers->mFlags & kAtEnd) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidStand);
    }
}

static void LiquidCombo(Liquid* self, s32 time) {
    s32 speed = 0;
    s32 frame;

    if (time == 0) {
        LiquidPlayMotion(self, 15, kBlend);
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (time == 14) {
        LiquidStrike(self, 1);
        SoundPlayFull(&self->mControl.mPosition, 0x38);
    }
    if (time == 24) {
        LiquidPlayMotion(self, 14, kBlend);
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (time == 34) {
        LiquidStrike(self, 0);
        SoundPlayFull(&self->mControl.mPosition, 0x38);
    }
    if (time == 42) {
        LiquidPlayMotion(self, 16, kBlend);
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (time == 50) {
        LiquidStrike(self, 2);
        SoundPlayFull(&self->mControl.mPosition, 0x39);
    }
    frame = self->mBody.mMotion->mLayers->mFrame;
    switch (self->mMotion) {
    case 14:
        if (frame < 4) {
            speed = 128;
        } else {
            speed = 4;
        }
        break;
    case 15:
        if (frame < 8) {
            speed = 24;
        } else {
            speed = 4;
        }
        break;
    case 16:
        if (frame < 1) {
            speed = 128;
        } else {
            speed = 4;
        }
        break;
    case 17:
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
        LiquidSet(self, LiquidStand);
        return;
    }
    self->mControl.mStep.x = speed * AngleSin(self->mSnakeYaw) / 4096;
    self->mControl.mStep.z = speed * AngleCos(self->mSnakeYaw) / 4096;
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidSlowCombo(Liquid* self, s32 time) {
    s32 speed = 0;
    s32 frame;

    if (time == 0) {
        self->mControl.mTurn.y = self->mSnakeYaw;
        LiquidPlayMotion(self, 15, kBlend);
    }
    if (time == 12) {
        LiquidStrike(self, 1);
        SoundPlayFull(&self->mControl.mPosition, 0x38);
    }
    if (time == 60) {
        LiquidPlayMotion(self, 14, kBlend);
    }
    if (time == 68) {
        LiquidStrike(self, 0);
        SoundPlayFull(&self->mControl.mPosition, 0x38);
    }
    if (time == 96) {
        LiquidPlayMotion(self, 16, kBlend);
    }
    if (time == 104) {
        LiquidStrike(self, 2);
        SoundPlayFull(&self->mControl.mPosition, 0x39);
    }
    if (time == 176) {
        LiquidPlayMotion(self, 0, kBlend);
    }
    if (self->mHasHit != 0) {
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
    case 14:
        if (frame < 4) {
            speed = 128;
        } else {
            speed = 4;
        }
        break;
    case 15:
        if (frame < 8) {
            speed = 24;
        } else {
            speed = 4;
        }
        break;
    case 16:
        if (frame < 1) {
            speed = 128;
        } else {
            speed = 4;
        }
        break;
    case 17:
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
        LiquidSet(self, LiquidStand);
        return;
    }
    if (self->mMotion != 10 && self->mMotion != 40) {
        self->mControl.mStep.x = (speed / 2) * AngleSin(self->mControl.mRotation.y) / 4096;
        self->mControl.mStep.z = (speed / 2) * AngleCos(self->mControl.mRotation.y) / 4096;
    }
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidLeftCombo(Liquid* self, s32 time) {
    s32 speed = 0;
    s32 frame;
    s32 way;

    if (time == 0) {
        LiquidPlayMotion(self, 12, kBlend);
    }
    if (time == 28) {
        LiquidPlayMotion(self, 12, kBlend);
    }
    if (time < 56) {
        speed = 24;
        self->mControl.mRotation.y = self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (time == 56) {
        LiquidPlayMotion(self, 15, kBlend);
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (time == 92) {
        LiquidPlayMotion(self, 14, kBlend);
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (time == 114) {
        LiquidPlayMotion(self, 16, kBlend);
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    frame = self->mBody.mMotion->mLayers->mFrame;
    switch (self->mMotion) {
    case 14:
        if (frame < 4) {
            speed = 128;
        } else {
            speed = 4;
        }
        break;
    case 15:
        if (frame < 8) {
            speed = 24;
        } else {
            speed = 4;
        }
        break;
    case 16:
        if (frame < 1) {
            speed = 128;
        } else {
            speed = 4;
        }
        break;
    case 17:
        if (frame < 4) {
            speed = 48;
        } else {
            speed = 4;
        }
        break;
    }
    if (self->mHasHit != 0) {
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
        LiquidSet(self, LiquidStand);
        return;
    }
    if (time < 56) {
        self->mControl.mStep.x += speed * AngleSin(self->mSnakeYaw) / 4096;
        self->mControl.mStep.z += speed * AngleCos(self->mSnakeYaw) / 4096;
        way = (self->mSnakeYaw - 0x400) & 0xFFF;
        self->mControl.mStep.x += AngleSin(way) * 48 / 4096;
        self->mControl.mStep.z += AngleCos(way) * 48 / 4096;
    } else {
        self->mControl.mStep.x = speed * AngleSin(self->mSnakeYaw) / 4096;
        self->mControl.mStep.z = speed * AngleCos(self->mSnakeYaw) / 4096;
    }
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidRightCombo(Liquid* self, s32 time) {
    s32 speed = 0;
    s32 frame;
    s32 way;

    if (time == 0) {
        LiquidPlayMotion(self, 13, kBlend);
    }
    if (time == 28) {
        LiquidPlayMotion(self, 13, kBlend);
    }
    if (time < 56) {
        speed = 24;
        self->mControl.mRotation.y = self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (time == 56) {
        LiquidPlayMotion(self, 15, kBlend);
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (time == 92) {
        LiquidPlayMotion(self, 14, kBlend);
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    if (time == 114) {
        LiquidPlayMotion(self, 16, kBlend);
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    frame = self->mBody.mMotion->mLayers->mFrame;
    switch (self->mMotion) {
    case 14:
        if (frame < 4) {
            speed = 128;
        } else {
            speed = 4;
        }
        break;
    case 15:
        if (frame < 8) {
            speed = 24;
        } else {
            speed = 4;
        }
        break;
    case 16:
        if (frame < 1) {
            speed = 128;
        } else {
            speed = 4;
        }
        break;
    case 17:
        if (frame < 4) {
            speed = 48;
        } else {
            speed = 4;
        }
        break;
    }
    if (self->mHasHit != 0) {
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
        LiquidSet(self, LiquidStand);
        return;
    }
    if (time < 56) {
        self->mControl.mStep.x += speed * AngleSin(self->mSnakeYaw) / 4096;
        self->mControl.mStep.z += speed * AngleCos(self->mSnakeYaw) / 4096;
        way = (self->mSnakeYaw + 0x400) & 0xFFF;
        self->mControl.mStep.x += AngleSin(way) * 48 / 4096;
        self->mControl.mStep.z += AngleCos(way) * 48 / 4096;
    } else {
        self->mControl.mStep.x = speed * AngleSin(self->mSnakeYaw) / 4096;
        self->mControl.mStep.z = speed * AngleCos(self->mSnakeYaw) / 4096;
    }
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidDodge(Liquid* self, s32 time) {
    s32 side;
    s32 speed;
    s32 way;

    if (time == 0) {
        if (gFrames % 2 != 0) {
            LiquidPlayMotion(self, 12, kBlend);
        } else {
            LiquidPlayMotion(self, 13, kBlend);
        }
    }
    self->mControl.mRotation.y = self->mControl.mTurn.y = self->mSnakeYaw;
    LiquidTurnToSnake(self);
    if (LiquidFellOff(self)) {
        return;
    }
    if (time > 28) {
        LiquidSet(self, LiquidStand);
        return;
    }
    if (self->mBody.mMotion->mLayers->mFrame < 8) {
        self->mControl.mStep.x += AngleSin(self->mSnakeYaw) * 24 / 4096;
        self->mControl.mStep.z += AngleCos(self->mSnakeYaw) * 24 / 4096;
        if (self->mMotion == 12) {
            side = self->mSnakeYaw - 0x400;
        } else {
            side = self->mSnakeYaw + 0x400;
        }
        speed = 64;
        if (self->mBody.mMotion->mLayers->mFrame < 2) {
            speed = 128;
        }
        way = side & 0xFFF;
        self->mControl.mStep.x += speed * AngleSin(way) / 4096;
        self->mControl.mStep.z += speed * AngleCos(way) / 4096;
    }
    TargetTurnOn(&self->mTarget, kTouchable);
}

static void LiquidGuardHit(Liquid* self, s32 time) {
    Control* control = &self->mControl;

    if (time == 0) {
        LiquidPlayMotion(self, 31, kBlend);
        SoundPlayFull(&control->mPosition, 0x39);
    }
    self->mFall = -1000;
    if (LiquidFellOff(self)) {
        return;
    }
    if (self->mCommand != 9) {
        self->mIsDone = 1;
        if (LiquidObey(self)) {
            LiquidEndSecond(self);
        } else {
            LiquidSet(self, LiquidStand);
        }
    }
}

static void LiquidThrown(Liquid* self, s32 time) {
    if (time == 0) {
        SpeechStop(3);
        LiquidPlayMotion(self, 24, kBlend);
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
    if (self->mBody.mMotion->mLayers->mFlags & kAtEnd) {
        self->mIsDone = 1;
        LiquidSet(self, LiquidStand);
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
                at.y = self->mEdgeHeight + 500.0f;
                at.x = 1575.0f;
                break;
            case 3:
                at.y = self->mEdgeHeight + 500.0f;
                at.x = -1550.0f;
                at.z = control->mPosition.z;
                break;
            case 4:
                at.y = self->mEdgeHeight + 500.0f;
                at.x = control->mPosition.x;
                at.z = -300.0f;
                break;
            case 5:
                at.y = self->mEdgeHeight + 500.0f;
                at.x = 5375.0f;
                at.z = control->mPosition.z;
                break;
            case 6:
                at.y = self->mEdgeHeight + 500.0f;
                at.z = 2500.0f;
                at.x = control->mPosition.x;
                break;
            case 2:
                at.y = self->mEdgeHeight + 500.0f;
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
        control->mStep.z = control->mStep.x = 0.0f;
        LiquidPlayMotion(self, 26, kBlend);
        SoundPlayFull(&control->mPosition, 0x7FD);
        return;
    }
    if (time == 52) {
        self->mBody.mFlags &= ~1;
        LiquidPlayMotion(self, 27, kBlend);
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
        LiquidPlayMotion(self, 28, kBlend);
        SoundPlayFull(&control->mPosition, 0x7FE);
    }
    if (time > 120 && (self->mBody.mMotion->mLayers->mFlags & kAtEnd)) {
        self->mControl.mHeight = self->mBody.mHeight = 838.0f;
        self->mControl.mTurn.x = 0;
        LiquidPlayMotion(self, 0, kBlend);
        self->mDrop = kLiquidStands;
        self->mIsDone = 1;
        self->mSafeTime = 60;
        LiquidSet(self, LiquidStand);
    } else if (time < 155) {
        control->mStep.z = control->mStep.x = 0.0f;
    }
}

/* Pulls him to where Snake holds him. */
static void LiquidToSnake(Liquid* self) {
    Control* other = (Control*)self->mTouch.mOther->x0_;
    Vec4 way;
    Vec4 goal;
    Vec4 at;
    f32 length;

    at = other->mPosition;
    TransformMake(&at, &other->mRotation);
    TransformPoints(&sHeld, &goal, 1);
    at.y = other->x38_[1] + other->x38_[0];
    if (fn_7F10B744(self->mControl.mMap, &at, &goal, 0xF, 0x20, 0x20)) {
        fn_7F10B7A4(&way);
        length = VecLength(&way) - 8.0f;
        if (length <= 0.0f) {
            length = 0.0f;
        }
        VecSetLength(&way, &way, 1.0f, length);
        PSVEC4Add(&at, &way, &goal);
    }
    self->mControl.mTurn.y = ((Control*)self->mTouch.mOther->x0_)->mRotation.y;
    self->mControl.mStep.x += goal.x - self->mControl.mPosition.x;
    self->mControl.mStep.z += goal.z - self->mControl.mPosition.z;
    self->mControl.mPosition.y = EaseFIn(self->mControl.mPosition.y, goal.y, 0);
}

static void LiquidHeld(Liquid* self, s32 time) {
    gPads[0].mButtons |= kPadSquare;
    if (time == 0) {
        lbl_80561908 = 1;
        PadSetFlags(0, kPadMasked | kPadMaskedByScript);
        PadMaskOutMore(0, kHeldButtons);
        LiquidPlayMotion(self, 25, kBlend);
        self->mControl.mTurn = gSnakeControl->mRotation;
        LiquidToSnake(self);
        fn_7F042C94(SnakeActorPtr, 0, 366, 0, 0xFFFFFF, 4);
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
        PadMaskIn(0, kHeldButtons);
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
        fn_7F042C94(SnakeActorPtr, 0, 123, 0, 0xFFFFFF, 4);
    }
    if (self->mBody.mMotion->mLayers->mFlags & kAtEnd) {
        LiquidSetWalls(self, 0);
        PadMaskIn(0, kHeldButtons);
        PadClearFlags(0, kPadMasked | kPadMaskedByScript);
        self->mIsDone = 1;
        LiquidSet(self, LiquidStand);
    }
}

static void LiquidSafety(Liquid* self) {
    if (self->mSafeTime > 0) {
        TargetTurnOff(&self->mTarget, kTouchable);
        self->mSafeTime--;
    } else {
        self->mSafeTime = 0;
    }
}

static void LiquidNothing(Liquid* self) {
}

static void LiquidMove(Liquid* self) {
    LiquidFunc act;
    s32 time;

    TargetTurnOff(&self->mTarget, kTouchable);
    if (!(gSnakeStatus & 0x30)) {
        self->mSecondTarget.mFlags = kTargetTouches;
    }
    self->mIsDone = 0;
    self->x828_ = 0;
    self->mLeftGround = 0;
    act = self->mAct;
    time = self->mTime++;
    if (act == NULL) {
        act = self->mAct = LiquidStand;
    }
    act(self, time);
    act = self->mAct2;
    if (act != NULL) {
        time = self->mTime2++;
        act(self, time);
    }
    self->mTarget.mHit = 0;
    LiquidSafety(self);
    LiquidNothing(self);
    self->mControl.mHeight = self->mBody.mHeight;
    if (self->xa70_ & 8) {
        s32 motion = SnakeActorPtr->mMotion->mLayers->mNumber;

        if (motion == 120 || motion == 129 || motion == 130) {
            self->xa70_ &= ~8;
            LiquidButtonHeld(self, 0);
        } else {
            LiquidButtonHeld(self, 1);
            gPads[0].mButtons &= ~kPadR1;
        }
    }
    if (self->mDrop == kLiquidHangs) {
        self->mControl.mFlags |= 3;
        self->mControl.mPosition.y = self->mEdgeHeight + self->mBody.mHeight;
        if (time >= 120 && time <= 150) {
            self->mControl.mPosition.y += 125.0f;
        }
    } else if (self->mDrop == kLiquidFalls) {
        self->mControl.mFlags |= 3;
        self->mFall -= 4;
        self->mControl.mStep.y = self->mFall;
        self->mControl.mPosition.y += self->mControl.mStep.y;
    } else if (self->mDrop == kLiquidSinks) {
        self->mControl.mFlags |= 3;
        self->mFall -= 1;
        self->mControl.mStep.y = self->mFall;
        self->mControl.mPosition.y += self->mControl.mStep.y;
    } else if (self->x828_ == 0) {
        self->mControl.mFlags &= ~3;
    }
    if (self->mDrop == kLiquidStands) {
        if (self->mFall < 0 && self->mControl.mOnGround) {
            self->mFall = 0;
        }
        self->mFall -= 16;
        self->mControl.mStep.y = self->mFall;
    }
}

static void LiquidHitFunc(Target* attack, Target* target, void* data) {
    ((Liquid*)data)->mHasHit = 1;
}
