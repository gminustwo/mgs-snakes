#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/HudFlags.h"
#include "Game/LimbSnow.h"
#include "Game/Map.h"
#include "Game/MerylAlly.h"
#include "Game/SnakeClimb.h"
#include "Game/SnakeLook.h"
#include "Game/SnakeOrder.h"
#include "Game/SnakeWork.h"
#include "Game/Status.h"
#include "Game/Walls.h"

/* Snake climbs up a step that is about as high as he is, and jumps down from it. A script says where and how high the step is. */

enum {                              /* what sScript is told */
    kClimbBegins = 0,
    kClimbEnds = 1,
    kJumpBegins = 2,
    kJumpEnds = 3
};

static s32 sIsOn;                   /* 80580528 */
static f32 sHeightRange;            /* 8058052C  the step may be so much higher or lower */
static f32 sHeight;                 /* 80580530 */
static s16 sYaw;                    /* 80580534  he climbs this way or the opposite one, < 0: any */
static s32 sFlags;                  /* 80580538  1: walls and rails between him and the place stop him (a guess) */
static s32 sScript;                 /* 8058053C  0: none */
static s32 sBox;                    /* 80580540  he has to be in it, 0: anywhere */
static s32 sMotions[5];             /* 80580544  up, over the edge, in the air, he lands; up while SnakeStatus(0x40) */
static SnakeTrigger sTrigger;       /* 80580558 */

static void ClimbTell(s32 what, s32 value1, s32 value2) {
    ScriptArgs args;
    s32 values[3];

    if (sScript != 0) {
        args.mValues = values;
        args.mCount = 3;
        values[0] = what;
        values[1] = value1;
        values[2] = value2;
        GameScriptCallInPlay(sScript, &args);
    }
}

static void ClimbTurn(SnakeActor* self) {
    if (sYaw >= 0) {
        s32 there = AngleBetween(self->mControl.mRotation.y, sYaw);

        if (there < AngleBetween(self->mControl.mRotation.y, sYaw + 2048)) {
            self->mControl.mRotation.y = sYaw;
        } else {
            self->mControl.mRotation.y = sYaw + 2048;
        }
        SnakeStopTurning(self);
    }
}

static void ClimbAct(SnakeActor* self, s32 time) {
    SnakeOwnSet(0x5B00322);
    SnakeSharedSet(0x6000000);
    HudFlagsSet(3);
    fn_7F07AA5C(0, 0x8000000000000020);
    if (time == 0) {
        SnakeSetMotionFile(self, lbl_805808D8->mMotionFile);
        if (SnakeStatus(0x40, 0)) {
            self->mControl.mRotation.y = self->mControl.mTurn.y;
            SnakeSetMotion(self, sMotions[4], 0, 6);
        } else {
            SnakeStopTurning(self);
            SnakeSetMotion(self, sMotions[0], 0, 6);
        }
        ClimbTurn(self);
        fn_7F07AA5C(0, 0x8000000008000000);
        self->mControl.mFlags |= 2;
        SnakeSharedSet(0x2000);
        SnakeEyesOff(self);
        SnakeLeanReset(self);
        SnakeSetPose(self, 0);
        SnakeOwnSet(0x2000000000LL);
        if (SnakeSharedHas(0x2000000000LL)) {
            s16 story = gState->x15b0_;

            if (story == 2 || story == 10 || story == 11 || story == 19 || story == 23 || story == 24 || story == 25 || story == 26
                || story == 29 || story == 30) {
                s16 count = self->x30_ * 4;

                if (count > 0) {
                    NewLimbSnow(0, 0xF6D542, 0, 0x20, count, 0x20, 0x50505037, 0x40404030, 10.0f, 10.0f, 30, 40, 50, 2);
                    self->x30_ = 0;
                }
                self->x32_ = 0;
            }
        }
    }
    SnakeFindGround(self);
    self->mControl.mStep.y = 0.0f;
    if (self->mBody.mMotion->mLayers->mFlags & 4) {
        lbl_805808D8->mYaw = -1;
        lbl_805808D8->x14_ = 0;
        SnakeOwnSet(0x80);
        self->mControl.mFlags &= ~0x403;
        SnakeBeginAct(self, lbl_7F485D9C[0]);
        HudFlagsClear(3);
        SnakeEndUnhurt(self);
        ClimbTell(kClimbEnds, 0, 0);
    }
}

static void JumpDownAct(SnakeActor* self, s32 time) {
    SnakeOwnSet(0x5B00322);
    SnakeSharedSet(0x6000000);
    HudFlagsSet(3);
    fn_7F07AA5C(0, 0x8000000000000020);
    if (time == 0) {
        SnakeEyesOff(self);
        SnakeLeanReset(self);
        SnakeSetMotionFile(self, lbl_805808D8->mMotionFile);
        SnakeSetMotion(self, sMotions[1], 0, 6);
        SnakeSharedSet(0x2000);
        ClimbTurn(self);
        SnakeStatusClear(0, 0x8000000008000000);
    }
    switch (self->xa70_) {
    case 0:                             /* over the edge */
        SnakeFindGround(self);
        self->mControl.mStep.y = 0.0f;
        if (self->mBody.mMotion->mLayers->mFlags & 4) {
            SnakeSetMotion(self, sMotions[2], 0, 6);
            self->mControl.mFlags &= ~0x403;
            self->xa70_ = 1;
        }
        break;
    case 1:                             /* he falls */
        self->mControl.mStep.y -= 32.0f;
        if (self->mControl.mOnGround & 1) {
            Vec4 size;

            if (SnakeSharedHas(0x2000000000LL)) {
                size.x = size.y = size.z = 240.0f;
            } else {
                size.x = 320.0f;
                size.y = 500.0f;
                size.z = 320.0f;
            }
            TargetInit(&self->mBlow, 0x1000001, 0, 2, &size, &lbl_7F493220);
            TargetSetKind(&self->mBlow, 0x200000000LL);
            TargetSetMatrixPlace(&self->mBlow, SnakePartMatrix(self, 15), gCurrentMap);
            TargetAdd(&self->mBlow);
            SnakeSetMotion(self, sMotions[3], 0, 6);
            self->xa70_ = 2;
        }
        break;
    case 2:
        SnakeOwnClear(0x200000);
        if (self->mBody.mMotion->mLayers->mFlags & 4) {
            lbl_805808D8->mYaw = -1;
            lbl_805808D8->x14_ = 0;
            SnakeOwnSet(0x80);
            self->mControl.mFlags &= ~0x403;
            SnakeBeginAct(self, lbl_7F485D9C[0]);
            HudFlagsClear(3);
            SnakeEndUnhurt(self);
            ClimbTell(kJumpEnds, 0, 0);
        }
        break;
    }
}

/* Nothing may be in the way to a place in front of him and side to the right of it, and the step has to be there. */
#define CHECK_STEP(side)                                                                                    \
    PointAt(&to, &at, &way, side, sHeight, 750.0f);                                                         \
    if (stops && fn_7F10B744(self->mControl.mMap, &middle, &to, 15, 0x10, 0x10)) {                          \
        return 0;                                                                                           \
    }                                                                                                       \
    above = to;                                                                                             \
    above.y = high.y;                                                                                       \
    if (fn_7F10B744(self->mControl.mMap, &high, &above, 15, 0x10, 0x10)) {                                  \
        return 0;                                                                                           \
    }                                                                                                       \
    if (!(fn_7F106A30(gShownGrounds, &to, 1, 0x4010) & 1)) {                                                \
        return 0;                                                                                           \
    }                                                                                                       \
    fn_7F106FC0(heights);                                                                                   \
    if (heights[0] > ground + sHeight + sHeightRange || heights[0] < ground + sHeight - sHeightRange) {     \
        return 0;                                                                                           \
    }

/* 1: he can climb up here */
static s32 ClimbIsHere(SnakeActor* self) {
    Vec4 to;
    Vec4 at;
    Vec4 middle;
    Vec4 high;
    Vec4 above;
    f32 heights[2];
    Angles way;
    f32 ground;
    s32 stops;

    if (!(self->mControl.mOnGround & 1)) {
        return 0;
    }
    way = self->mControl.mRotation;
    if (SnakeStatus(0x40, 0)) {
        way.y = self->mControl.mTurn.y + 2048;
    }
    ground = self->mControl.mGround;
    stops = sFlags & 1;
    high = middle = at = self->mControl.mPosition;
    high.y = 1252.0f + ground;
    middle.y = at.y + sHeight;
    CHECK_STEP(0.0f);
    CHECK_STEP(350.0f);
    CHECK_STEP(-350.0f);
    return 1;
}

/* 1: he goes over an edge that is high enough; he has turned to it then */
static s32 JumpIsHere(SnakeActor* self) {
    Vec4 to;
    Vec4 at;
    Vec4 step;
    f32 heights[2];
    Angles way;
    f32 ground;
    s32 stops;

    if (self->mActName == 0x42D644 || self->mActName == 0xA5D059 || self->mActName == 0x8CD046) {
        return 0;
    }
    if (!(self->mControl.mOnGround & 1)) {
        return 0;
    }
    ground = self->mControl.mGround;
    stops = sFlags & 1;
    at = self->mControl.mPosition;
    at.y = 750.0f + ground;
    way.x = way.z = 0;
    way.y = self->mPad->mDirection;
    {
        Vec4 forward = {0.0f, 0.0f, 0.0f, 1.0f};
        MotionSecond* second;

        step = forward;
        second = self->mBody.mMotion->mLayers[self->mBody.mMotion->mStepLayer].mSecond;
        step.x = second->mMove.x;
        step.z = second->mMove.z;
    }
    if (AbsF(step.x) > 0.1f || AbsF(step.z) > 0.1f) {
        TransformMake(&lbl_7F493220, &self->mControl.mRotation);
        TransformDirections(&step, &step, 1);
        way.y = VecYaw(&step);
    }
    PointAt(&to, &at, &way, 0.0f, 0.0f, 250.0f);
    if (stops && fn_7F10B744(self->mControl.mMap, &at, &to, 15, 0x10, 0x10)) {
        return 0;
    }
    if (!(fn_7F106A30(gShownGrounds, &to, 1, 0x4010) & 1)) {
        return 0;
    }
    fn_7F106FC0(heights);
    if (heights[0] > ground - 750.0f) {
        return 0;
    }
    if (self->mActName == 0x697227 || self->mActName == 0x9047E1) {
        self->mControl.mTurn.y = self->mControl.mRotation.y = lbl_80580B08[0];
    } else {
        self->mControl.mTurn.y = self->mControl.mRotation.y = way.y;
    }
    return 1;
}

/* What he may be doing when he begins; the names (mActName) aren't known. */
static const s32 sActNames[10] = {0x42D644, 0x160CD7, 0xA5D059, 0x8CD046, 0x697227, 0x9047E1, 0x16B4A0, 0x6940B3, 0xE56717, 0xFE1C48};

static s32 ClimbCanFollow(s32 name) {
    s32 i;

    for (i = 0; i < 10; i++) {
        if (name == sActNames[i]) {
            return 1;
        }
    }
    return 0;
}

static s32 ClimbAsk(SnakeActor* self) {
    if (sIsOn == 0) {
        return 0;
    }
    if (SnakeSharedHas(0x4A2000001F6A3LL)) {
        return 0;
    }
    if (sBox != 0 && ControlInBoxes(&self->mControl, (u32*)&sBox, 1, 0) == 0) {
        SnakeStatusClear(0, 0x8000000008000000);
        return 0;
    }
    if (!ClimbCanFollow(self->mActName)) {
        return 0;
    }
    if ((self->mPad->mPressed & kPadTriangle) && self->mActName != 0xFE1C48 && self->mActName != 0xE56717 && self->mActName != 0x6940B3
        && ClimbIsHere(self)) {
        ClimbTell(kClimbBegins, 0, 0);
        SnakeLetGo(self);
        fn_7F29E160();
        SnakeSetUnhurt(self, 0);
        SnakeBeginAct(self, ClimbAct);
        SnakeBeginUpperAct(self, NULL);
        return 1;
    }
    if ((self->mPad->mDirection >= 0 || self->mActName == 0x6940B3 || self->mActName == 0xFE1C48 || self->mActName == 0xE56717)
        && JumpIsHere(self)) {
        ClimbTell(kJumpBegins, 0, 0);
        SnakeLetGo(self);
        SnakeEyesOff(self);
        fn_7F29E160();
        SnakeSetUnhurt(self, 0);
        SnakeBeginAct(self, JumpDownAct);
        SnakeBeginUpperAct(self, NULL);
        return 1;
    }
    return 0;
}

/* Two script commands. The first one: from now on it is watched, but nothing happens yet. */
s32 SnakeClimbCommand(void) {
    SnakeTriggerAdd(&sTrigger, ClimbAsk);
    sScript = 0;
    sBox = 0;
    sIsOn = 0;
    return 0;
}

/* m: sMotions, c: sHeight and sHeightRange, t: sBox, p: sScript, f: sFlags, d: sYaw */
s32 SnakeClimbOnCommand(void) {
    s32 i;

    ScriptFind('m');
    i = 0;
    while (ScriptMore() != NULL) {
        if (i >= 5) {
            break;
        }
        sMotions[i] = ScriptNextNumber();
        i++;
    }
    ScriptFind('c');
    sHeight = ScriptNextNumber();
    sHeightRange = ScriptNextNumber();
    sBox = ScriptNumber('t', 0);
    sScript = ScriptNumber('p', 0);
    sFlags = ScriptNumber('f', 0);
    sYaw = ScriptNumber('d', -1);
    sIsOn = 1;
    return 0;
}

s32 fn_7F283C10(void) {
    return sBox;
}
