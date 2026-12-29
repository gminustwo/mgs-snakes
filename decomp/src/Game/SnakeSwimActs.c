#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/NameHash.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/BubbleBurst.h"
#include "Game/DustSpurt.h"
#include "Game/FirstPersonArms.h"
#include "Game/GameTask.h"
#include "Game/HudFlags.h"
#include "Game/Map.h"
#include "Game/PadVibration.h"
#include "Game/Situation.h"
#include "Game/SnakeSwim.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Sdk/MTX.h"

/* Snake under water, second half: how he swims, how he gets in and out, is hit and drowns, and the script's order and commands for it.
 * The first half is Game/SnakeSwim.c. */

enum {                                  /* lbl_80580C2C */
    kFlag1 = 1,
    kFlag4 = 4,
    kFlag8 = 8,
    kFlag10 = 0x10,
    kTurnsPitch = 0x100,                /* to xa84_ */
    kNarrow = 0x200,                    /* between a ground and a ceiling that are near each other */
    kAtWall = 0x400,
    kFlag800 = 0x800
};

enum {                                  /* what fn_7F2BE37C returns, as far as it is used here */
    kWallFront = 1,
    kWall100 = 0x100,
    kWall1000 = 0x1000,
    kWall10000 = 0x10000
};

enum {                                  /* fn_7F2BC324 */
    kKindWalks = 2, kKindSwims = 3, kKindBegins = 4, kKindChanges = 5, kKindHits = 6, kKindHurt = 7, kKindDead = 9, kKindDead2 = 11,
    kKindDrownsWalking = 12, kKindDrownsSwimming = 13
};

enum {                                  /* names of motion files */
    kSwimMotions = 0x2F1DD5,
    kWalkMotions = 0x6891CC
};

enum {                                  /* the script's order: names of what he does (hashes; ours are guesses). Any other: he climbs out with a motion */
    kOrderFallsIn = 0x88DD18,
    kOrderJumpsIn = 0x78F4F3,
    kOrderWalksIn = 0xCD1FE,
    kOrderWalks = 0x1AF440,
    kOrderSwims = 0xBAF43D,
    kOrderSwims2 = 0x1AF44E,
    kOrderWalksOut = 0x799FE
};

#define FREE_HEIGHT -32767.0f           /* the ground doesn't hold him */
#define BUTTON_LEVEL 0x60               /* the circle button is pressed that hard: he swims faster */

#define IS_DONE(self) ((self)->mBody.mMotion->mLayers->mFlags & 4)      /* his motion has come to its end */

#define GO_ON(self, act, kind)          \
    SnakeBeginAct(self, act);             \
    fn_7F2BC324(kind)

/* He swims, or no longer: his height is his own. */
#define BEGIN_SWIM(self, motion, frames)        \
    lbl_80580C38 = kSwimSwims;                  \
    fn_7F2BF26C(self, motion, frames);          \
    fn_7F2BC4CC(self, FREE_HEIGHT);             \
    (self)->mControl.mFlags |= 2;               \
    (self)->mControl.x9c_ |= 0x400;             \
    fn_7F2BC344()

#define BEGIN_WALK(self, motion)                \
    lbl_80580C38 = kSwimWalks;                  \
    SnakeSetMotionFile(self, kSwimMotions);            \
    SnakeSetMotion(self, motion, 0, 12);           \
    fn_7F2BC4CC(self, 748.0f);                  \
    (self)->mControl.mFlags &= ~2;              \
    (self)->mControl.x9c_ &= ~0x400;            \
    (self)->mControl.mTurn.x = 0;               \
    SnakePartPlace(self, 12, &(self)->mHoldAt)

/* The button that takes him down to the ground: he is near it, there is room, and the stage lets him. */
#define CAN_GO_DOWN(self)                                                               \
    ((self)->mControl.mPosition.y - (self)->mControl.mGround < 1000.0f && !(lbl_80580B6C & 4))

#define GO_DOWN(self)                                   \
    GO_ON(self, SwimDownAct, kKindChanges);             \
    SnakeOwnSet(0x10)

#define CALL_SCRIPT(name)                       \
    if ((name) > 0) {                           \
        GameScriptCallInPlay(name, NULL);       \
    }

#define VIBRATE(first, second)          \
    NewPadVibration(first, 0x201);      \
    NewPadVibration(second, 0x202)

/* An actor with bubbles (a guess) */

static void SwimStopAct(SnakeActor* self, s32 time);
static void SwimSinkUprightAct(SnakeActor* self, s32 time);
static void SwimHitAct(SnakeActor* self, s32 time);
static void SwimDieSinkingAct(SnakeActor* self, s32 time);
static void SwimDeadAct(SnakeActor* self, s32 time);
static void SwimHitBubbles(SnakeActor* self, Target* attack, Target* target);
static void SwimHurt(SnakeActor* self, u64 kinds, s32 isDead);
static s32 SwimDrowns(SnakeActor* self);
static void SwimDrownAct(SnakeActor* self, s32 time);
static void SwimFallDeadAct(SnakeActor* self, s32 time);

/* He leaves the ground. */
void SwimLeaveGroundAct(SnakeActor* self, s32 time) {
    if (time == 0) {
        BEGIN_SWIM(self, 10, -1);
        self->xa90_ = 0;
        self->xf9c_ = 0;
    }
    fn_7F2BED80();
    lbl_80580C2C |= kFlag8;
    self->mControl.mStep.y = 0.0f;
    fn_7F2BF90C(self);
    fn_7F2BF5C0(self);
    fn_7F2BF310(self);
    fn_7F2BF8E0(self);
    fn_7F2BE37C(self);
    fn_7F2BC510(self);
    fn_7F2BEC18(self);
    if (IS_DONE(self)) {
        if (self->xa90_ >= 4) {
            self->xa90_ = 3;
        }
        GO_ON(self, lbl_7F486120[self->xa90_], kKindSwims);
        fn_7F2C1220(self);
    }
}

/* What all ways of swimming do. 1: he does something else now */
static s32 SwimCommon(SnakeActor* self) {
    s32 isNarrow;
    s32 walls;
    s32 isFront;
    s32 way;

    fn_7F2BED80();
    if (!SnakeOwnHas(0x40000)) {
        self->mControl.mStep.y = self->mBody.mMotion->mStep.y;
    }
    lbl_80580C2C &= ~(kNarrow | kAtWall);
    isNarrow = fn_7F2BC68C(self);
    if (isNarrow) {
        lbl_80580C2C |= kNarrow;
    }
    if (!isNarrow && self->x2b8_ > 0 && PlayHasStopped()) {
        self->mControl.x9c_ &= ~0x400;
    }
    SwimKeepInside(self);
    SnakeOwnSet(0x40000);
    if (SnakeSharedHas(1)) {
        fn_7F29E0A8(self);
    } else {
        fn_7F2BF310(self);
        fn_7F2BF5C0(self);
    }
    if (self->mControl.mTurn.x < 0 && self->mControl.mPosition.y > fn_7F2BC4D8() && self->mControl.mAbove > lbl_80580C40
        && !isNarrow) {
        lbl_80580C2C &= ~kTurnsPitch;
        SnakeOwnSet(0x10);
        GO_ON(self, SwimComeUpAct, kKindChanges);
        return 1;
    }
    walls = fn_7F2BE37C(self);
    if (walls) {
        lbl_80580C2C |= kAtWall;
    }
    if (lbl_80580C34 >= 3 && self->xa4c_ > 48) {
        self->mControl.mTurn.z = lbl_80580C30->mAngles.z * 9;
        if (self->mControl.mTurn.z > 0x300) {
            self->mControl.mTurn.z = 0x300;
        } else if (self->mControl.mTurn.z < -0x300) {
            self->mControl.mTurn.z = -0x300;
        }
    } else {
        self->mControl.mTurn.z = 0;
    }
    if (self->mPad->mButtons & kPadUp) {
        fn_7F2BEBA0(self);
    }
    fn_7F2BC510(self);
    isFront = walls & kWallFront;
    if (isFront && (walls & kWall1000) && !(walls & kWall100) && !(self->mPad->mButtons & kPadDirections)) {
        self->xa80_ += 3;
    } else if (self->xa80_ > 0) {
        self->xa80_--;
    }
    if (self->xa80_ > 64 && !isNarrow
        && (lbl_80580C34 != 4 || (SnakeFrame(self) >= 22 && SnakeFrame(self) < 34))) {
        SnakeOwnSet(0x10);
        lbl_80580C2C &= ~kTurnsPitch;
        GO_ON(self, SwimTurnBackAct, kKindChanges);
        return 1;
    }
    if (isFront && (walls & kWall10000) && (self->mPad->mButtons & kPadDown)) {
        self->xa84_ = lbl_80580B98;
        lbl_80580C2C |= kTurnsPitch;
    }
    if (lbl_80580C2C & kTurnsPitch) {
        self->mControl.mTurn.x = EaseAngleStep(self->mControl.mTurn.x, self->xa84_, 0x10);
        if (SnakePartHeight(self, 11) - self->mControl.mGround > 1000.0f) {
            lbl_80580C2C &= ~kTurnsPitch;
        }
    }
    if (__abs(self->mControl.mTurn.x) < 0x200) {
        way = AngleWay(self->mControl.mRotation.y, self->mControl.mTurn.y);
        if (way < -0x20 || way > 0x20) {
            lbl_7F486198.y = EaseAngleBy16(lbl_7F486198.y, -way * 2);
        } else {
            lbl_7F486198.y = EaseAngleBy16(lbl_7F486198.y, 0);
        }
    } else {
        lbl_7F486198.y = EaseAngleBy16(lbl_7F486198.y, 0);
    }
    if (lbl_7F486198.y < 0) {
        self->mTurnGoals[13].y = lbl_7F486198.y;
        self->mTurnGoals[17].y = lbl_7F486198.y;
        self->mBody.mMotion->mTurnedBones |= 1 << 13;
        self->mBody.mMotion->mTurnedBones |= 1 << 17;
    } else if (lbl_7F486198.y > 0) {
        self->mTurnGoals[13].y = lbl_7F486198.y;
        self->mTurnGoals[17].y = lbl_7F486198.y;
        self->mBody.mMotion->mTurnedBones |= 1 << 13;
        self->mBody.mMotion->mTurnedBones |= 1 << 17;
    }
    return 0;
}

void fn_7F2C1220(SnakeActor* self) {
    self->xa90_ = 0;
    self->xa92_ = 0;
    self->xa94_ = 0;
    self->xa80_ = 0;
    self->xa84_ = 0;
    self->xf9c_ = 0;
}

/* He stays where he is. */
void SwimStayAct(SnakeActor* self, s32 time) {
    if (time == 0) {
        BEGIN_SWIM(self, 28, 24);
        lbl_80580C34 = 0;
    }
    if (self->xa70_ == 0 && IS_DONE(self)) {
        self->xa70_ = 1;
        if (!fn_7F2BC68C(self)) {
            fn_7F2BF26C(self, 38, 24);
        }
    }
    SnakeOwnSet(0x2040000);
    self->mControl.mStep = lbl_7F493220;
    if (SwimCommon(self)) {
        return;
    }
    if ((self->mPad->mPressed & kPadCross) && !(lbl_80580C2C & kNarrow) && !SnakeSharedHas(1) && CAN_GO_DOWN(self)) {
        GO_DOWN(self);
    } else if (!SnakeSharedHas(1) && (self->mPad->mButtons & kPadCircle)) {
        GO_ON(self, SwimStrokeAct, kKindSwims);
    }
}

/* He swims slowly while the button is held, by how hard. */
void SwimSlowAct(SnakeActor* self, s32 time) {
    if (time == 0) {
        BEGIN_SWIM(self, 29, 24);
        lbl_80580C34 = 1;
        SnakeOwnSet(0x10000040000LL);
    }
    if (SwimCommon(self)) {
        return;
    }
    if (self->mPad->mPressures[5] > BUTTON_LEVEL) {
        fn_7F110BF4(self->mBody.mMotion, 7.5f);
    } else {
        fn_7F110BF4(self->mBody.mMotion, 5.0f);
    }
    if (SnakeSharedHas(1) || (self->mPad->mPressed & kPadCross)) {
        if (!(lbl_80580C2C & kNarrow) && !SnakeSharedHas(1) && CAN_GO_DOWN(self)) {
            GO_DOWN(self);
        } else {
            GO_ON(self, SwimStayAct, kKindSwims);
        }
    } else if (!(self->mPad->mButtons & kPadCircle)) {
        GO_ON(self, SwimStrokeAct, kKindSwims);
    }
}

/* One stroke; the button once more in time: he swims fast. */
void SwimStrokeAct(SnakeActor* self, s32 time) {
    if (time == 0) {
        BEGIN_SWIM(self, 30, -1);
        self->xf9c_ = gFrames;
        fn_7F2BEC84(self, 15);
        lbl_80580C34 = 2;
        SnakeOwnSet(0x10000040000LL);
    }
    if (SwimCommon(self)) {
        return;
    }
    if (SnakeSharedHas(1) || (self->mPad->mPressed & kPadCross)) {
        if (!(lbl_80580C2C & kNarrow) && !SnakeSharedHas(1) && CAN_GO_DOWN(self)) {
            GO_DOWN(self);
        } else {
            GO_ON(self, SwimStayAct, kKindSwims);
        }
        return;
    }
    if (self->mPad->mPressed & kPadCircle) {
        if (gFrames - self->xf9c_ < 32) {
            self->xa90_++;
        } else {
            self->xa90_ = 0;
        }
        self->xf9c_ = gFrames;
        if (self->xa90_ >= 1) {
            self->xa90_ = 0;
            self->xf9c_ = 0;
            GO_ON(self, SwimFastAct, kKindSwims);
            return;
        }
    }
    if (IS_DONE(self)) {
        if (self->mPad->mButtons & kPadCircle) {
            GO_ON(self, SwimSlowAct, kKindSwims);
        } else {
            GO_ON(self, SwimStayAct, kKindSwims);
        }
    }
}

/* Fast strokes, two motions in turn, as long as the button comes again. */
void SwimFastAct(SnakeActor* self, s32 time) {
    s32 frame;

    if (time == 0) {
        BEGIN_SWIM(self, 12, 24);
        self->xf9c_ = gFrames;
        fn_7F2BEC84(self, 6);
        fn_7F2BEC84(self, 15);
        lbl_80580C34 = 3;
        SnakeOwnSet(0x2000000);
    }
    if (SwimCommon(self)) {
        return;
    }
    frame = SnakeFrame(self);
    if (frame > 30 && (self->mPad->mPressed & kPadCircle)) {
        self->xa74_ = 1;
    }
    switch (self->xa70_) {
    case 0:
        if (frame >= 60 && self->xa74_ == 1) {
            fn_7F2BF26C(self, 13, 24);
            self->xa70_ = 1;
            self->xa74_ = 0;
            fn_7F2BEC84(self, 10);
            fn_7F2BEC84(self, 19);
        }
        break;
    case 1:
        if (frame >= 60 && self->xa74_ == 1) {
            fn_7F2BF26C(self, 12, 24);
            self->xa70_ = 0;
            self->xa74_ = 0;
            fn_7F2BEC84(self, 6);
            fn_7F2BEC84(self, 15);
        }
        break;
    }
    if (SnakeSharedHas(1) || (self->mPad->mPressed & kPadCross)) {
        if (!(lbl_80580C2C & kNarrow) && CAN_GO_DOWN(self)) {
            GO_DOWN(self);
        } else {
            GO_ON(self, SwimStopAct, kKindSwims);
        }
        return;
    }
    if (self->mPad->mPressed & kPadCircle) {
        if (gFrames - self->xf9c_ < 32) {
            self->xa90_++;
        } else {
            self->xa90_ = 0;
        }
        self->xf9c_ = gFrames;
        if (self->xa90_ >= 2 && (SnakeFrame(self) < 10 || SnakeFrame(self) > 54)) {
            self->xa90_ = 0;
            self->xf9c_ = 0;
            GO_ON(self, SwimFastestAct, kKindSwims);
            self->xa70_ = 1;
            return;
        }
    }
    if (IS_DONE(self)) {
        self->xa90_ = 0;
        self->xf9c_ = 0;
        if (self->mPad->mButtons & kPadCircle) {
            GO_ON(self, SwimSlowAct, kKindSwims);
        } else {
            GO_ON(self, SwimStrokeAct, kKindSwims);
        }
    }
}

/* The fastest, with both legs together (a guess). xa70_: 1: its first motion */
void SwimFastestAct(SnakeActor* self, s32 time) {
    s32 frame;

    if (time == 0) {
        lbl_80580C38 = kSwimSwims;
        if (self->xa70_ == 0) {
            fn_7F2BF26C(self, 20, -1);
        } else {
            fn_7F2BF26C(self, 36, -1);
        }
        fn_7F2BC4CC(self, FREE_HEIGHT);
        self->mControl.mFlags |= 2;
        self->mControl.x9c_ |= 0x400;
        fn_7F2BC344();
        self->xa90_ = 24;
        self->xf9c_ = gFrames;
        fn_7F2BEC84(self, 15);
        lbl_80580C34 = 4;
    }
    if (self->xa70_ != 0 && IS_DONE(self)) {
        fn_7F2BF26C(self, 20, -1);
        self->xa70_ = 0;
    }
    if (SwimCommon(self)) {
        return;
    }
    if (SnakeSharedHas(1) || (self->mPad->mPressed & kPadCross)) {
        if (!(lbl_80580C2C & kNarrow) && CAN_GO_DOWN(self)) {
            GO_DOWN(self);
        } else {
            GO_ON(self, SwimStopAct, kKindSwims);
        }
        return;
    }
    if (IS_DONE(self)) {
        fn_7F2BEC84(self, 15);
    }
    if (self->mPad->mPressed & kPadCircle) {
        if (gFrames - self->xf9c_ < 32) {
            self->xa90_ = 48;
        } else {
            self->xa90_--;
        }
        self->xf9c_ = gFrames;
    } else {
        self->xa90_--;
    }
    frame = SnakeFrame(self);
    if (self->xa70_ == 0 && frame >= 22 && frame < 34 && self->xa90_ <= 0) {
        self->xa90_ = 0;
        self->xf9c_ = 0;
        if (self->mPad->mButtons & kPadCircle) {
            GO_ON(self, SwimSlowAct, kKindSwims);
        } else {
            GO_ON(self, SwimFastAct, kKindSwims);
        }
    }
}

/* He goes down to the ground. */
void SwimDownAct(SnakeActor* self, s32 time) {
    if (time == 0) {
        lbl_80580C38 = kSwimWalks;
        fn_7F2BF26C(self, 32, -1);
        fn_7F2BC4CC(self, FREE_HEIGHT);
        self->mControl.mFlags |= 2;
        self->mControl.x9c_ &= ~0x400;
        fn_7F2BC344();
    }
    fn_7F2BED80();
    lbl_80580C2C |= kFlag8;
    fn_7F2BF2C4(self);
    self->mControl.mTurn.x = EaseStep(self->mControl.mTurn.x, 0, 0x10);
    self->mControl.mStep.y = 0.0f;
    fn_7F2BF90C(self);
    fn_7F2BEBA0(self);
    if (SnakeSharedHas(1)) {
        fn_7F29E0A8(self);
    } else {
        fn_7F2BF310(self);
    }
    fn_7F2BC510(self);
    if (SnakeMotionPart(self) > 0.8f && !SnakeSharedHas(1) && (self->mPad->mPressed & (kPadCross | kPadCircle))) {
        GO_ON(self, SwimLeaveGroundAct, kKindBegins);
    } else if (IS_DONE(self)) {
        GO_ON(self, SwimStandAct, kKindWalks);
    }
}

/* He stops. */
static void SwimStopAct(SnakeActor* self, s32 time) {
    if (time == 0) {
        BEGIN_SWIM(self, 31, 24);
        fn_7F2BEC84(self, 15);
        lbl_80580C34 = 0;
    }
    if (SwimCommon(self)) {
        return;
    }
    if (IS_DONE(self)) {
        GO_ON(self, SwimStayAct, kKindSwims);
    }
}

/* What the acts on the ground do: the status bit 1 goes with the button, see lbl_80580B88. */
#define FOLLOW_VIEW(self)                               \
    if ((self)->mPad->mReleased & kPadR1) {             \
        lbl_80580B88 = 0;                               \
    } else if (lbl_80580B88 == 1 && SnakeSharedHas(1)) {   \
        SnakeOwnSet(8);                                 \
    }

/* He lands on the ground. */
static void SwimLandAct(SnakeActor* self, s32 time) {
    if (time == 0) {
        BEGIN_WALK(self, 1);
    }
    fn_7F02407C(&self->mControl, 248.0f);
    fn_7F2BED80();
    SnakeOwnClear(0x20);
    lbl_80580C2C |= kFlag1 | kFlag10;
    FOLLOW_VIEW(self);
    if (SnakeSharedHas(1)) {
        fn_7F29E0A8(self);
    }
    if (IS_DONE(self)) {
        SnakeBeginAct(self, SwimStandAct);
    }
    fn_7F2BC510(self);
    self->mControl.mStep.y = -32.0f;
}

/* He comes into the water and sinks. */
static void SwimSinkAct(SnakeActor* self, s32 time) {
    if (time == 0) {
        BEGIN_WALK(self, 0);
        SnakeOwnSet(0x10000000000LL);
    }
    fn_7F02407C(&self->mControl, 248.0f);
    fn_7F2BED80();
    SnakeOwnClear(0x20);
    lbl_80580C2C |= kFlag1 | kFlag10;
    FOLLOW_VIEW(self);
    if (SnakeSharedHas(1)) {
        fn_7F29E0A8(self);
    }
    if (SnakeSharedHas(0x8000) && self->mControl.mBody->mObject->mParts[12].mMatrix.mRow[3].y < lbl_80556DEC) {
        SnakeBeginAct(self, SwimDieSinkingAct);
    } else if (self->mControl.mOnGround & 1) {
        SnakeBeginAct(self, SwimLandAct);
    }
    fn_7F2BC510(self);
    self->mControl.mStep.y = -32.0f;
}

/* The same another way. */
static void SwimSinkOtherAct(SnakeActor* self, s32 time) {
    if (time == 0) {
        BEGIN_WALK(self, 9);
        SnakeOwnSet(0x10000000000LL);
    }
    fn_7F02407C(&self->mControl, 248.0f);
    fn_7F2BED80();
    SnakeOwnClear(0x20);
    lbl_80580C2C |= kFlag1 | kFlag10;
    if (SnakeSharedHas(1)) {
        fn_7F29E0A8(self);
    }
    if (self->mControl.mOnGround & 1) {
        SnakeBeginAct(self, SwimLandAct);
    }
    fn_7F2BC510(self);
    self->mControl.mStep.y = -32.0f;
}

/* The directions that turn him away from the wall: to the right, to the left and down. */
#define PUSH_OFF(self)                                              \
    if ((self)->mPad->mButtons & kPadRight) {                       \
        GO_ON(self, fn_7F2C2C10, kKindHits);                        \
    } else if ((self)->mPad->mButtons & kPadLeft) {                 \
        GO_ON(self, fn_7F2C2CA0, kKindHits);                        \
    } else if ((self)->mPad->mButtons & kPadDown) {                 \
        GO_ON(self, fn_7F2C2D30, kKindHits);                        \
    }

/* He turns his back to the wall in front of him. */
void SwimTurnBackAct(SnakeActor* self, s32 time) {
    if (time == 0) {
        lbl_80580C38 = kSwimWalks;
        fn_7F2BF26C(self, 16, -1);
        fn_7F2BC4CC(self, FREE_HEIGHT);
        self->mControl.mFlags |= 2;
        self->mControl.x9c_ &= ~0x400;
        fn_7F2BC344();
        self->mControl.mTurn.y = lbl_80580B9C;
        self->mControl.mOnGround = 0;
    }
    fn_7F2BED80();
    lbl_80580C2C |= kFlag8;
    fn_7F2BF2C4(self);
    self->mControl.mTurn.x = EaseStep(self->mControl.mTurn.x, 0, 0x10);
    self->mControl.mStep.y = 0.0f;
    fn_7F2BF90C(self);
    fn_7F2BC510(self);
    if (SnakeSharedHas(1)) {
        SnakeOwnSet(8);
        fn_7F29E0A8(self);
    }
    if (fn_7F2BC68C(self)) {
        GO_ON(self, SwimLeaveGroundAct, kKindBegins);
        return;
    }
    if ((self->mControl.mOnGround & 1) && !(lbl_80580B6C & 4)) {
        GO_ON(self, SwimStandAct, kKindWalks);
    } else if (!SnakeSharedHas(1) && (self->mPad->mButtons & (kPadRight | kPadDown | kPadLeft))) {
        PUSH_OFF(self);
    } else if (!SnakeSharedHas(1) && SnakeMotionPart(self) > 0.8f && (self->mPad->mPressed & kPadCircle)) {
        GO_ON(self, SwimLeaveGroundAct, kKindBegins);
    }
    if (IS_DONE(self)) {
        GO_ON(self, SwimSinkUprightAct, kKindWalks);
    }
}

/* He sinks upright. */
static void SwimSinkUprightAct(SnakeActor* self, s32 time) {
    fn_7F2BED80();
    SnakeOwnClear(0x20);
    if (time != 0) {
        lbl_80580C38 = kSwimWalks;
        SnakeOwnClear(0x100000);
        if (self->xa4c_ == 1) {
            self->mBody.mMotion->x44_ = self->mControl.mHeight;
            self->mBody.mMotion->x4c_ = self->mControl.mHeight;
        }
    }
    if (time == 0) {
        fn_7F2BF26C(self, 15, -1);
        fn_7F2BC4CC(self, FREE_HEIGHT);
        self->mControl.mFlags &= ~2;
        self->mControl.x9c_ &= ~0x400;
        self->mControl.mOnGround = 0;
        self->mControl.mTurn.x = 0;
        fn_7F2BC344();
    }
    self->mControl.mStep.y = 0.0f;
    fn_7F2BF90C(self);
    fn_7F2BC510(self);
    if (fn_7F2BC68C(self)) {
        GO_ON(self, SwimLeaveGroundAct, kKindBegins);
        return;
    }
    if (SnakeSharedHas(1)) {
        SnakeOwnSet(8);
        fn_7F29E0A8(self);
    }
    if ((self->mControl.mOnGround & 1) && !(lbl_80580B6C & 4)) {
        GO_ON(self, SwimStandAct, kKindWalks);
    } else if (!SnakeSharedHas(1) && (self->mPad->mButtons & (kPadRight | kPadDown | kPadLeft))) {
        PUSH_OFF(self);
    } else if (!SnakeSharedHas(1) && (self->mPad->mPressed & kPadCircle)) {
        GO_ON(self, SwimLeaveGroundAct, kKindBegins);
    }
}

/* A turn: the motion; after that part of it the button ends it. */
static void SwimTurn(SnakeActor* self, s32 time, s32 motion, f32 part) {
    lbl_80580C2C |= kFlag8;
    if (time == 0) {
        BEGIN_SWIM(self, motion, -1);
        self->mControl.mTurn.x = 0;
        SnakeEyesOff(self);
    }
    if (time > 0) {
        lbl_80580C70 = 1;
    }
    lbl_80580BFC = 4000.0f;
    fn_7F2BED80();
    SnakeOwnSet(2);
    self->mControl.mStep.y = 0.0f;
    fn_7F2BF90C(self);
    lbl_80580C2C |= kFlag800;
    fn_7F2BE37C(self);
    fn_7F2BC510(self);
    if (IS_DONE(self) || (SnakeMotionPart(self) > part && (self->mPad->mButtons & kPadCircle))) {
        if (lbl_80580C34 >= 4) {
            lbl_80580C34 = 3;
        }
        GO_ON(self, lbl_7F486120[lbl_80580C34], kKindSwims);
        lbl_80580C70 = 1;
        fn_7F2C1220(self);
        if (motion == 19) {
            lbl_80580B80 = 32;
        }
    }
}

/* fast: the motion while he swims fast, part: from where on it may end */
#define TURN(self, time, fast, slow, part)                      \
    if (lbl_80580C38 == kSwimSwims && lbl_80580C34 >= 3) {      \
        SwimTurn(self, time, fast, 0.95f);                   \
    } else {                                                    \
        if (lbl_80580C34 >= 3) {                                \
            lbl_80580C34 = 1;                                   \
        }                                                       \
        SwimTurn(self, time, slow, part);                    \
    }                                                           \
    SwimCameraAhead(self)

void fn_7F2C2C10(SnakeActor* self, s32 time) {
    TURN(self, time, 33, 17, 0.7f);
}

void fn_7F2C2CA0(SnakeActor* self, s32 time) {
    TURN(self, time, 34, 18, 0.7f);
}

void fn_7F2C2D30(SnakeActor* self, s32 time) {
    lbl_80580C2C |= kFlag10;
    TURN(self, time, 35, 19, 0.95f);
    lbl_80580BF4 = 1.5f;
}

#define KEEP_UNDER_SURFACE(self)                                                        \
    if ((self)->mControl.mPosition.y > lbl_80580C3C) {                                  \
        SnakeOwnSet(0x40000);                                                           \
        (self)->mControl.mStep.y = lbl_80580C3C - (self)->mControl.mPosition.y;         \
    }

/* He is hit. */
static void SwimHitAct(SnakeActor* self, s32 time) {
    if (time == 0) {
        SnakeSetMotionFile(self, kSwimMotions);
        if (SnakeSharedHas(0x8000)) {
            SnakeSetMotion(self, 5, 0, 12);
        } else {
            fn_7F2BF26C(self, 4, -1);
        }
        fn_7F2BC4CC(self, FREE_HEIGHT);
        if (lbl_80580C38 == kSwimLeft) {
            self->mControl.mFlags |= 2;
        } else {
            self->mControl.mFlags &= ~2;
        }
        self->mControl.x9c_ &= ~0x400;
        self->mControl.mTurn.x = 0;
        SnakeSetUnhurt(self, 56);
    }
    fn_7F2BED80();
    SnakeOwnSet(0x300);
    self->mControl.mStep.y = -8.0f;
    fn_7F02407C(&self->mControl, 1650.0f);
    KEEP_UNDER_SURFACE(self);
    fn_7F2BC510(self);
    if (IS_DONE(self)) {
        SnakeSharedClear(0x200);
        if (SnakeSharedHas(0x8000)) {
            GO_ON(self, SwimDeadAct, kKindDead);
        } else {
            SnakeSetUnhurt(self, 60);
            SnakeBeginAct(self, SwimStandAct);
        }
    }
}

/* He dies on the way down. */
static void SwimDieSinkingAct(SnakeActor* self, s32 time) {
    if (time == 0) {
        SnakeSetMotionFile(self, kSwimMotions);
        fn_7F2BF26C(self, 6, -1);
        fn_7F2BC4CC(self, FREE_HEIGHT);
        if (lbl_80580C38 == kSwimLeft) {
            self->mControl.mFlags |= 2;
        } else {
            self->mControl.mFlags &= ~2;
        }
        self->mControl.x9c_ &= ~0x400;
        self->mControl.mTurn.x = 0;
        SnakeEyesOff(self);
        SnakeSetUnhurt(self, 0);
    }
    fn_7F2BED80();
    SnakeOwnSet(0x302);
    fn_7F02407C(&self->mControl, 1650.0f);
    self->mControl.mStep.y = -8.0f;
    KEEP_UNDER_SURFACE(self);
    fn_7F2BC510(self);
    if (IS_DONE(self)) {
        GO_ON(self, SwimDeadAct, kKindDead2);
    }
}

/* He floats, dead. */
static void SwimDeadAct(SnakeActor* self, s32 time) {
    HudFlagsSet(3);
    fn_7F290FF0(self);
    if (time == 0) {
        lbl_80580C38 = kSwimSwims;
        SnakeSetMotionFile(self, kSwimMotions);
        fn_7F2BF26C(self, 8, -1);
        SnakeSetUnhurt(self, 0);
        fn_7F2BC4CC(self, FREE_HEIGHT);
        self->mControl.mFlags |= 2;
        self->mControl.x9c_ |= 0x400;
        self->mControl.mTurn.x = 0;
    }
    fn_7F2BED80();
    SnakeOwnSet(0x302);
    SwimKeepInside(self);
    fn_7F2BE37C(self);
    SnakeOwnSet(0x40000);
    if (self->mControl.mPosition.y > lbl_80580C3C) {
        self->mControl.mStep.y = lbl_80580C3C - self->mControl.mPosition.y;
        self->xa70_ = 1;
    } else if (self->xa70_ == 1) {
        self->mControl.mStep.y = 0.0f;
    } else {
        self->mControl.mStep.y = 4.0f;
    }
    fn_7F2BC510(self);
    if (self->xa74_ == 0 && IS_DONE(self)) {
        fn_7F290FB0(self, 0);
        VibrationControlStart(&self->mVibration, -1, 0);
        PlayOverContinue(self);
        self->xa70_ = 2;
    }
}

/* What he does by himself while he is in the water: he stands on the ground. */
static void fn_7F2C3270(SnakeActor* self, s32 time) {
    SnakeOwnClear(0x80);
    SnakeSharedClear(0x2000);
    SnakeSetMotionFile(self, kSwimMotions);
    SnakeSetMotion(self, 2, 0, 12);
    GO_ON(self, SwimStandAct, kKindWalks);
    self->mControl.mStep.y = 0.0f;
    lbl_80580AB0[0] = fn_7F2C3270;
}

/* From here on he is in the water, */
#define TAKE_OVER(self)                                                 \
    lbl_80580AC0 = SwimHurt;                                         \
    (self)->mHitFunc = SwimHitBubbles;                                     \
    fn_7F28EF3C(&lbl_80580C44, SwimDrownAct, SwimDrowns);               \
    SnakeOwnSet(0x80000000000000LL)

#define KEEP_ACTS()                     \
    lbl_80580AB0[0] = fn_7F2C3270;      \
    lbl_80580AAC = lbl_80580B68

/* and no longer. */
#define GIVE_ACTS_BACK()                        \
    if (lbl_80580AB0[0] == fn_7F2C3270) {       \
        lbl_80580AB0[0] = NULL;                 \
    }                                           \
    if (lbl_80580AAC == lbl_80580B68) {         \
        lbl_80580AAC = -1;                      \
    }

#define GIVE_BACK(self)                         \
    if (lbl_80580AC0 == SwimHurt) {          \
        lbl_80580AC0 = NULL;                    \
    }                                           \
    if ((self)->mHitFunc == SwimHitBubbles) {      \
        (self)->mHitFunc = NULL;                \
    }                                           \
    fn_7F28EF58(&lbl_80580C44)

/* He is in the water now. */
static void SwimInAct(SnakeActor* self, s32 time) {
    SnakeOwnSet(0x200362);
    fn_7F29E100(self);
    HudFlagsClear(1);
    if (time == 0) {
        SnakeOwnSet(0x40000);
    }
    SnakeSharedClear(0x2000);
    self->mControl.mFlags &= ~0x13;
    SnakeSharedSet(0x1000200000000000LL);
    fn_7F2BCDFC(self);
    PSVEC4Add(&self->x4e0_, &self->mControl.mPosition, &lbl_80580BE4);
    fn_7F2BC324(kKindWalks);
    lbl_80580C2C = 0;
    lbl_80580C34 = 0;
    SnakeSetUnhurt(self, 60);
    SnakeSharedClear(0x46000000);
    HudFlagsClear(2);
    TAKE_OVER(self);
    KEEP_ACTS();
    CALL_SCRIPT(lbl_80580BB4[1]);
    self->mControl.mStep.y = 0.0f;
    fn_7F291338();
    fn_7F28EEF8();
}

/* The script moves him, and he is in the water when he has gone xa70_ far. */
static void SwimGoInAct(SnakeActor* self, s32 time) {
    Vec4 at;

    if (time == 0) {
        CALL_SCRIPT(lbl_80580BB4[0]);
        self->mControl.mFlags |= 1;
        SnakeOwnSet(0x10000040000LL);
        self->mControl.mFlags |= 0x80;
        self->mHoldAt = self->mControl.mPosition;
        self->mHoldAt.y = 0.0f;
    }
    SnakeSharedSet(0x46002000);
    SnakeOwnSet(0x342);
    at = self->mControl.mPosition;
    at.y = 0.0f;
    if (VecDistance(&at, &self->mHoldAt) > self->xa70_) {
        SnakeSharedClear(0x2000);
        SnakeSetMotionFile(self, lbl_80580B68);
        self->mControl.mFlags &= ~0x13;
        if (!SnakeSharedHas(0x200000000000LL)) {
            fn_7F28EF3C(&lbl_80580C44, SwimDrownAct, SwimDrowns);
        }
        SnakeSharedSet(0x1000200000000000LL);
        fn_7F2BCDFC(self);
        PSVEC4Add(&self->x4e0_, &self->mControl.mPosition, &lbl_80580BE4);
        GO_ON(self, SwimStandAct, kKindWalks);
        lbl_80580C2C = 0;
        lbl_80580C34 = 0;
        SnakeSetUnhurt(self, 60);
        HudFlagsClear(2);
        lbl_80580AC0 = SwimHurt;
        self->mHitFunc = SwimHitBubbles;
        SnakeOwnSet(0x80000000000000LL);
        KEEP_ACTS();
        CALL_SCRIPT(lbl_80580BB4[1]);
        fn_7F29E100(self);
        fn_7F291338();
        fn_7F28EEF8();
    }
}

/* The same, and he is out of it. */
static void SwimGoOutAct(SnakeActor* self, s32 time) {
    Vec4 at;

    if (time == 0) {
        self->mControl.mFlags |= 1;
        self->mControl.mFlags &= ~2;
        fn_7F2BC324(kKindWalks);
        HudFlagsSet(3);
        self->mControl.mTurn.x = 0;
        CALL_SCRIPT(lbl_80580BB4[2]);
        SnakeOwnSet(0x10000040000LL);
        self->mControl.mFlags |= 0x80;
        self->mHoldAt = self->mControl.mPosition;
        self->mHoldAt.y = 0.0f;
        SnakeSharedClear(0x200000000000LL);
    }
    SnakeSharedSet(0x46002000);
    SnakeOwnSet(0x342);
    at = self->mControl.mPosition;
    at.y = 0.0f;
    if (VecDistance(&at, &self->mHoldAt) > self->xa70_) {
        fn_7F290F68(self);
        lbl_805808D8->x14_ |= 0x100;
        self->mControl.mFlags &= ~0x13;
        self->mControl.x9c_ &= ~0x400;
        GIVE_ACTS_BACK();
        SnakeOwnClear(0x80000000000000LL);
        SnakeBeginAct(self, lbl_7F485D9C[0]);
        lbl_80580C2C = 0;
        SnakeSetUnhurt(self, 60);
        HudFlagsClear(3);
        fn_7F2BC4CC(self, 748.0f);
        ControlAwaitMotion(&self->mControl);
        GIVE_BACK(self);
        CALL_SCRIPT(lbl_80580BB4[3]);
        fn_7F29E100(self);
        fn_7F291320();
        fn_7F28EEE0();
    }
}

/* He climbs out, and is out of it when the motion is over. */
static void SwimClimbOutAct(SnakeActor* self, s32 time) {
    SnakeOwnSet(0x300362);
    SnakeSharedClear(0x200000000000LL);
    if (time == 0) {
        SnakeOwnSet(0x10000040000LL);
    }
    if (IS_DONE(self)) {
        fn_7F290F68(self);
        self->mControl.mFlags &= ~0x13;
        self->mControl.x9c_ &= ~0x400;
        GIVE_ACTS_BACK();
        SnakeOwnClear(0x80000000000000LL);
        SnakeBeginAct(self, lbl_7F485D9C[0]);
        lbl_80580C2C = 0;
        SnakeSetUnhurt(self, 60);
        HudFlagsClear(3);
        fn_7F2BC4CC(self, 748.0f);
        ControlAwaitMotion(&self->mControl);
        GIVE_BACK(self);
        CALL_SCRIPT(lbl_80580BB4[3]);
    }
    self->mControl.mStep.y = 0.0f;
    fn_7F291320();
    fn_7F28EEE0();
}

/* The camera that films him, still off. */
static void fn_7F2C3B54(void) {
    Camera* camera;

    lbl_80580C30 = NULL;
    camera = lbl_80580C30 = CameraNew(NameHash("\xBF\xE5\xC3\xE6\xA5\xAB\xA5\xE1\xA5\xE9"), 0, 3, 0xFE);    /* "underwater camera" */
    CameraSetKind(camera, 1, 0x202);
    CameraSetDistance(camera, 4000);
    CameraSetZoom(camera, 1.75f);
    lbl_80580BF8 = lbl_80580BF4 = 1.75f;
    CameraSetBlend(camera, 1, 1, 0, 0);
    camera->mEye = gSnakePosition;
    camera->mTarget = gSnakePosition;
    camera->mIsOn = 0;
}

/* All he did before ends. */
#define END_ACTS(self)                  \
    SnakeSetUnhurt(self, 0);               \
    SnakeLeanReset(self);                  \
    SnakeEyesOff(self);                  \
    SnakeLetGo(self)

#define PUT_ALL_AWAY(self)              \
    fn_7F29E160();                      \
    (self)->mWeaponState = 3;           \
    TargetForget(&(self)->mTarget);     \
    (self)->mTouched.mHit = 0;          \
    SnakeSharedClear(0x600);                 \
    SnakeSharedClear(0x30)

#define FACE(self, yaw)                         \
    if (yaw >= 0) {                             \
        (self)->mControl.mRotation.y = yaw;     \
        (self)->mControl.mTurn.y = yaw;         \
    }

/* He is in the water already: the camera begins where he is. */
#define CAMERA_TO(self)                                 \
    lbl_80580C30->mEye = (self)->mControl.mPosition;    \
    lbl_80580C30->mTarget = (self)->mControl.mPosition; \
    PSVEC4Add(&(self)->x4e0_, &(self)->mControl.mPosition, &lbl_80580BE4)

/* Order 11: into the water or out of it. The message's words: 11, one of kOrder.., a motion or how far he goes, the yaw he takes (-1: his own), and
 * his place. Without a message he goes in where he is. */
static s32 SwimOrder(SnakeActor* self, Message* message, s32 count) {
    s32 name;
    s32 value;
    s32 yaw;
    Vec4 at;

    if (message != NULL) {
        name = message->mWords[1];
        value = message->mWords[2];
        yaw = message->mWords[3];
        at = self->mControl.mPosition;
        if (count > 4) {
            at.x = message->mWords[4];
        }
        if (count > 5) {
            at.y = message->mWords[5];
        }
        if (count > 6) {
            at.z = message->mWords[6];
        }
        if (count > 4) {
            ControlSetPosition(&self->mControl, &at);
        }
    } else {
        name = kOrderFallsIn;
        value = 0;
        yaw = -1;
        at = self->mControl.mPosition;
        SnakeSharedClear(0x2000);
        SnakeOwnClear(0xC0);
    }
    lbl_80580C68 = NULL;
    if (name == kOrderFallsIn) {
        if (SnakeSharedHas(0x20000000A002LL)) {
            return -1;
        }
        if (SnakeSharedHas(0x1000)) {
            SnakeSharedClear(0x1000);
            SnakeOwnClear(0x40000000040LL);
        }
        if (SnakeOwnHas(0x40) && !SnakeOwnHas(0x80)) {
            return -1;
        }
        FACE(self, yaw);
        if (SnakeSharedHas(1)) {
            SnakeOwnSet(8);
            lbl_80580B88 = 1;
        }
        SnakeSetUnhurt(self, 0);
        SnakeLeanReset(self);
        SnakeLetGo(self);
        PUT_ALL_AWAY(self);
        self->mControl.mFlags |= 3;
        SnakeSharedSet(0x40002000);
        SnakeBeginUpperAct(self, NULL);
        if (message != NULL) {
            SnakeSetMotionFile(self, lbl_80580B68);
            SnakeOwnSet(0x10000040000LL);
            SwimInAct(self, 0);
            SnakeBeginAct(self, SwimSinkAct);
        } else {
            SwimInAct(self, 0);
        }
        CALL_SCRIPT(lbl_80580BB4[0]);
    } else if (name == kOrderJumpsIn) {
        if (SnakeSharedHas(0x200000008002LL)) {
            return -1;
        }
        if (SnakeSharedHas(0x1000)) {
            SnakeSharedClear(0x1000);
            SnakeOwnClear(0x40000000040LL);
        }
        if (SnakeOwnHas(0x40) && !SnakeOwnHas(0x80)) {
            return -1;
        }
        FACE(self, yaw);
        END_ACTS(self);
        PUT_ALL_AWAY(self);
        self->mControl.mFlags |= 3;
        SnakeSharedSet(0x40002000);
        SnakeBeginUpperAct(self, NULL);
        if (message != NULL) {
            SnakeSetMotionFile(self, lbl_80580B68);
            SnakeOwnSet(0x40000);
            SwimInAct(self, 0);
            SnakeBeginAct(self, SwimSinkOtherAct);
        } else {
            SwimInAct(self, 0);
        }
        CALL_SCRIPT(lbl_80580BB4[0]);
    } else if (name == kOrderWalksIn) {
        if (SnakeSharedHas(0xA002)) {
            return -1;
        }
        if (SnakeOwnHas(0x40) && !SnakeOwnHas(0x80)) {
            return -1;
        }
        END_ACTS(self);
        PUT_ALL_AWAY(self);
        SnakeBeginUpperAct(self, NULL);
        SnakeSetMotionFile(self, kWalkMotions);
        SnakeSetMotion(self, 45, 0, 0);
        SnakeSetMotionFile(self, lbl_80580B68);
        FACE(self, yaw);
        SnakeBeginAct(self, SwimGoInAct);
        self->xa70_ = value;
        SnakeOwnSet(0x342);
        SnakeSharedSet(0x6002000);
    } else if (name == kOrderWalks || name == kOrderSwims) {
        FACE(self, yaw);
        END_ACTS(self);
        SnakeSharedSet(0x40000000);
        HudFlagsSet(3);
        SnakeSharedClear(0x30);
        SnakeBeginUpperAct(self, NULL);
        SnakeSetMotionFile(self, lbl_80580B68);
        self->mControl.mFlags &= ~0x13;
        SnakeSharedSet(0x200000000000LL);
        CAMERA_TO(self);
        if (name == kOrderWalks) {
            GO_ON(self, SwimStandAct, kKindWalks);
        } else {
            GO_ON(self, SwimStayAct, kKindSwims);
        }
        lbl_80580C2C = 0;
        lbl_80580C34 = 0;
        SnakeSetUnhurt(self, 60);
        HudFlagsSet(1);
        HudFlagsClear(2);
        TAKE_OVER(self);
        KEEP_ACTS();
    } else if (name == kOrderSwims2) {
        FACE(self, yaw);
        END_ACTS(self);
        SnakeSharedSet(0x40000000);
        HudFlagsSet(3);
        SnakeBeginUpperAct(self, NULL);
        SnakeSharedClear(0x30);
        SnakeSetMotionFile(self, lbl_80580B68);
        self->mControl.mFlags &= ~0x13;
        SnakeSharedSet(0x1000200000000000LL);
        CAMERA_TO(self);
        GO_ON(self, SwimFloatAct, kKindWalks);
        lbl_80580C2C = 0;
        lbl_80580C34 = 0;
        SnakeSetUnhurt(self, 60);
        HudFlagsSet(1);
        HudFlagsClear(2);
        TAKE_OVER(self);
        KEEP_ACTS();
    } else if (name == kOrderWalksOut) {
        self->mControl.mRotation.x = 0;
        self->mControl.mTurn.x = 0;
        if (SnakeSharedHas(0x2000) || SnakeOwnHas(0x40)) {
            return -1;
        }
        SnakeSetUnhurt(self, 0);
        SnakeEyesOff(self);
        SnakeBeginUpperAct(self, NULL);
        SnakeSharedSet(0x46002000);
        SnakeOwnSet(0x342);
        fn_7F2BC438();
        SnakeSetMotionFile(self, self->xf80_);
        SnakeSetMotion(self, 44, 0, 0);
        FACE(self, yaw);
        SnakeBeginAct(self, SwimGoOutAct);
        self->xa70_ = value;
    } else {
        self->mControl.mRotation.x = 0;
        self->mControl.mTurn.x = 0;
        if (value < 0) {
            self->mControl.mFlags &= ~0x13;
            self->mControl.x9c_ &= ~0x400;
            SnakeSharedClear(0x200000000000LL);
            SnakeOwnClear(0x80000000000000LL);
            SnakeBeginUpperAct(self, NULL);
            SnakeBeginAct(self, lbl_7F485D9C[0]);
            lbl_80580C2C = 0;
            SnakeSetUnhurt(self, 60);
            HudFlagsClear(3);
            fn_7F2BC4CC(self, 748.0f);
            ControlAwaitMotion(&self->mControl);
            GIVE_BACK(self);
            if (lbl_80580AAC == lbl_80580B68) {
                lbl_80580AAC = -1;
            }
            fn_7F2BC438();
            return 1;
        }
        if (SnakeSharedHas(0x2000) || SnakeOwnHas(0x40)) {
            return -1;
        }
        SnakeSetUnhurt(self, 0);
        self->mControl.mFlags |= 3;
        SnakeEyesOff(self);
        SnakeSharedSet(0x40002000);
        HudFlagsSet(3);
        fn_7F2BC438();
        SnakeSetMotionFile(self, lbl_805808D8->mMotionFile);
        SnakeSetMotion(self, value, 0, 6);
        SnakeOwnSet(0x10000040000LL);
        FACE(self, yaw);
        self->mControl.mTurn.x = 0;
        CALL_SCRIPT(lbl_80580BB4[2]);
        SnakeBeginUpperAct(self, NULL);
        SnakeBeginAct(self, SwimClimbOutAct);
        lbl_805808D8->x14_ &= ~0x100;
        lbl_805808D8->x14_ &= ~8;
        lbl_805808D8->mYaw = -1;
    }
    return 1;
}

/* Something hit him: bubbles (a guess) from where he is hit. */
static void SwimHitBubbles(SnakeActor* self, Target* attack, Target* target) {
    Vec4 at;
    Vec4 way;

    SnakeOwnClear(0x4000000000LL);
    if (!(target->mFlags & kTargetNamed) || target->mName != 0x96EA3E) {
        SnakePartPlace(self, 11, &at);
        PSVEC4Subtract(&at, &attack->mPosition, &way);
        NewDustSpurt(&at, &way, 0, 16.0f);
        if (lbl_80580C7C) {
            lbl_80580C6C += attack->mDamage->mForce;
        }
    }
}

/* What a hit does to him. */
static void SwimHurt(SnakeActor* self, u64 kinds, s32 isDead) {
    s32 sound;
    s32 kind;
    SnakeAct act;

    if (!(kinds & ~0x20080000000000LL)) {
        TargetForget(&self->mTarget);
        return;
    }
    if (gSnakeStatus & 0x40000000000LL) {
        SnakeLeanReset(self);
    }
    if (isDead) {
        VIBRATE(lbl_7F485D84, lbl_7F485D90);
        SnakeBeginAct(self, SwimHitAct);
        fn_7F29E160();
        return;
    }
    if (gSnakeStatus & 1) {
        VIBRATE(lbl_7F485D74, lbl_7F485D78);
        SnakeSetUnhurt(self, 120);
        SnakeSharedClear(0x200);
        if (SnakeSharedHas(1)) {
            self->mControl.mTurn.y += (gFrames % 16 - 7) * 8;
        }
        NewTremble(48, 3);
        return;
    }
    if (kinds & 0x400023000203E0LL) {
        VIBRATE(lbl_7F485D84, lbl_7F485D90);
        sound = 0x312;
        act = SwimHitAct;
        kind = kKindHurt;
    } else {
        VIBRATE(lbl_7F485D74, lbl_7F485D78);
        sound = 0x312;
        act = SwimHitAct;
        kind = kKindHurt;
    }
    SnakeSetMotionFile(self, lbl_80580B68);
    self->mHitFunc = SwimHitBubbles;
    SnakeBeginAct(self, act);
    fn_7F2BC324(kind);
    if (sound != 0) {
        SoundPlayAt(sound, &self->mControl.mPosition, 1);
    }
    SnakeSetUnhurt(self, 120);
    VibrationControlStop(&self->mVibration);
    TargetForget(&self->mTarget);
    HudFlagsSet(0x1000000);
}

/* 1: he drowns: his air is gone */
static s32 SwimDrowns(SnakeActor* self) {
    return gState->mAir <= 0;
}

/* He drowns. */
static void SwimDrownAct(SnakeActor* self, s32 time) {
    if (time == 0) {
        Vec4 way;

        fn_7F28D180(self->mPartnerName, self->mControl.mName);
        SnakeSetMotionFile(self, lbl_80580B68);
        if (lbl_80580C38 == kSwimWalks) {
            fn_7F2BC324(kKindDrownsWalking);
            SnakeSetMotionFile(self, kSwimMotions);
            fn_7F2BF26C(self, 7, -1);
        } else {
            fn_7F2BC324(kKindDrownsSwimming);
            fn_7F2BF26C(self, 37, -1);
        }
        lbl_80580C38 = kSwimWalks;
        fn_7F2BC4CC(self, FREE_HEIGHT);
        self->mControl.mFlags &= ~1;
        if (lbl_80580C38 == kSwimWalks) {
            self->mControl.x9c_ &= ~0x400;
            self->mControl.mFlags &= ~2;
        } else {
            self->mControl.x9c_ |= 0x400;
            self->mControl.mFlags |= 2;
        }
        self->mControl.mTurn.x = 0;
        SnakeEyesOff(self);
        SnakeSetUnhurt(self, 0);
        PlayOver(self);
        SnakeOwnSet(0x10000040000LL);
        SnakeSharedSet(0x8000);
        fn_7F290FF0(self);
        self->mDamage.mLife = 0;
        way = (Vec4){0.0f, 0.0f, 15.0f, 0.0f};
        TransformSet(&self->mBody.mObject->mParts[12].mMatrix);
        TransformDirections(&way, &way, 1);
        NewBubbleBurst(NameHash("\xC5\xAE\xA4\xEC\xA4\xBF\xBB\xFE\xA4\xCE\xCB\xA2"), &lbl_80580BA4, &way, 10.0f, 50.0f, 120, 160,
                    0x50505530, 16, 32, 0);      /* "bubbles when he has drowned" */
    }
    fn_7F2BED80();
    SnakeOwnSet(0x302);
    self->mControl.mStep.y = 0.0f;
    KEEP_UNDER_SURFACE(self);
    if (lbl_80580C38 == kSwimWalks) {
        fn_7F02407C(&self->mControl, 1650.0f);
    }
    if (lbl_80580C38 != kSwimWalks) {
        SwimKeepInside(self);
        fn_7F2BE37C(self);
    }
    fn_7F2BC510(self);
    SnakeSharedSet(0x8000);
    fn_7F290FF0(self);
    if (IS_DONE(self)) {
        fn_7F2BC324(kKindDead2);
        SnakeBeginAct(self, SwimDeadAct);
    }
}

#define SEND_ORDER(self, order)                                         \
    words[0] = 11;                                                      \
    words[1] = order;                                                   \
    words[2] = lbl_7F486118;                                            \
    words[3] = -1;                                                      \
    SnakeSendMessage(gSnakeControl->mName, words, 4);                        \
    SnakeEndUnhurt(self);                                                  \
    self->mControl.mFlags &= ~0x413;                                    \
    NewPadVibrationTimed(0x2015E1, 0)

/* Asked every frame: does he fall into the water now? */
static s32 SwimAsk(SnakeActor* self) {
    lbl_80580C40 = lbl_80556DEC;
    lbl_80580C3C = lbl_80580C40 - 444.6377f;
    SnakeSharedClear(0x3000000000000000LL);
    if (!SnakeSharedHas(0x200000000000LL) && lbl_80580C30->mIsOn == 1) {
        fn_7F2BC438();
        self->mControl.mFlags |= 4;
        self->mControl.mTurn.x = 0;
        fn_7F110BF4(self->mBody.mMotion, 5.0f);
    }
    if (self->mActName == 0x2C765) {                    /* he falls (a guess) */
        if (self->mControl.mPosition.y < lbl_80556DEC && !SnakeSharedHas(0x200000000000LL) && !fn_7F03C214(&self->mControl, 0xD1F5E4)) {
            if (SnakeSharedHas(0x8000) && lbl_7F48611C != -1) {
                if (self->mAct != SwimFallDeadAct) {
                    NewPadVibrationTimed(0x2015E1, 0);
                    SnakeBeginAct(self, SwimFallDeadAct);
                    return 1;
                }
            } else if (SnakeSharedHas(0x8000)) {
                SnakeOwnSet(0x10000040000LL);
                SwimInAct(self, 0);
                SnakeBeginAct(self, SwimSinkAct);
            } else if (lbl_7F486118 != -1) {
                s32 words[4];

                SEND_ORDER(self, kOrderFallsIn);
                return 1;
            }
        }
    } else if (gSnakeStatus2 & 0x8000000000000020LL) {
        if (300.0f + self->mControl.mPosition.y < lbl_80556DEC && !SnakeSharedHas(0x200000000000LL)) {
            if (SnakeSharedHas(0x8000) && lbl_7F48611C != -1) {
                if (self->mAct != SwimFallDeadAct) {
                    NewPadVibrationTimed(0x2015E1, 0);
                    SnakeBeginAct(self, SwimFallDeadAct);
                    return 1;
                }
            } else if (lbl_7F486118 != -1) {
                s32 words[4];

                SEND_ORDER(self, kOrderJumpsIn);
                return 1;
            }
        }
    }
    return 0;
}

/* The script's command that makes him ready for the water. */
s32 SwimCommand(void) {
    SnakeOrderAdd(&lbl_80580C58, 11, SwimOrder, NULL);
    SnakeTriggerAdd(&lbl_80580C50, SwimAsk);
    fn_7F2C3B54();
    lbl_80580B70 = ScriptFind('z') != NULL ? MapBit(ScriptNextNumber()) : 0;
    lbl_7F486138 = ScriptNumber('h', 1000);
    lbl_80580B94 = 0;
    lbl_80580B84 = NULL;
    lbl_80580BB4[0] = 0;
    lbl_80580BB4[1] = 0;
    lbl_80580BB4[2] = 0;
    lbl_80580BB4[3] = 0;
    lbl_80580C7C = 0;
    lbl_80580BA0 = 0;
    return 0;
}

/* The command with his motions. */
s32 SwimMotionsCommand(void) {
    lbl_80580C40 = lbl_80556DEC;
    lbl_80580C3C = lbl_80580C40 - 444.6377f;
    if (ScriptFind('m') != NULL) {
        lbl_80580B68 = ScriptNumber('m', 0);
    }
    lbl_80580B6C = ScriptNumber('f', 0);
    lbl_7F486118 = ScriptNumber('e', -1);
    lbl_7F48611C = ScriptNumber('d', -1);
    return 0;
}

/* The command with the script's functions that hear of him. */
s32 SwimScriptsCommand(void) {
    if (ScriptFind('i') != NULL) {
        lbl_80580BB4[0] = ScriptNextNumber();
        lbl_80580BB4[1] = ScriptNextNumber();
    }
    if (ScriptFind('o') != NULL) {
        lbl_80580BB4[2] = ScriptNextNumber();
        lbl_80580BB4[3] = ScriptNextNumber();
    }
    return 0;
}

s32 fn_7F2C5604(Vec4* step, Vec4* at, Vec4* place, f32 reach, f32 length) {
    SwimPush* next;
    SwimPush* push;
    Vec4 way;

    *step = lbl_7F493220;
    if (lbl_80580B84 == NULL) {
        return 0;
    }
    next = lbl_80580B84->mFirst;
    while (next != NULL) {
        push = next;
        next = next->mNext;
        PSVEC4Subtract(&push->mPlace, at, &way);
        if (VecLength(&way) > reach) {
            continue;
        }
        if (push->mPlace.y - at->y > 1000.0f) {
            way.y = 0.0f;
        }
        VecSetLength(&way, step, 0.0f, length);
        if (place != NULL) {
            *place = push->mPlace;
        }
        return 1;
    }
    return 0;
}

/* He falls into the water dead. */
static void SwimFallDeadAct(SnakeActor* self, s32 time) {
    if (time == 0) {
        SnakeSetMotion(self, lbl_7F48611C, 0, 6);
        SnakeOwnSet(0x10000000000LL);
        self->mControl.mFlags |= 2;
        self->mControl.mFlags &= ~1;
        fn_7F2BC4CC(self, FREE_HEIGHT);
        PlayOver(self);
        SnakeEyesOff(self);
        SnakeOwnSet(0x10000040000LL);
        SnakeSharedSet(0x8000);
        fn_7F290FF0(self);
        self->mDamage.mLife = 0;
    }
    SnakeFindGround(self);
    SnakeOwnSet(0x200000);
    self->mControl.mStep.y = 0.0f;
    SnakeSharedSet(0x8000);
    fn_7F290FF0(self);
    if (IS_DONE(self)) {
        self->mBody.mMotion->mLayers->mFlags |= 2;
        VibrationControlStart(&self->mVibration, -1, 0);
        PlayOverContinue(self);
    }
}
