#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/AimTarget.h"
#include "Game/CameraWork.h"
#include "Game/Ground.h"
#include "Game/SnakeActor.h"
#include "Game/Walls.h"
#include "Sdk/MTX.h"

/* Snake's actor, a part of its file: he puts C4 on somebody, on the floor or on the wall at his back, and lays claymores and books on the
 * ground. The actors of the weapons (Game/HeldMine.c) do the rest: x9e0_ tells them when, and x9f0_ on what. */

#define NOWHERE -1000000.0f             /* below everything */
#define FLOORS 0x4F                     /* kinds of ground (a guess) */

enum { kWeaponBook = 21 };              /* of gWeaponNames */
enum { kStands = 0, kSquats = 1, kLies = 2 };       /* SnakeActor.xf40_ */
enum { kPartHand = 6 };                 /* a part of him, the one that holds things */
enum { kLift = 22, kLift2 = 23 };       /* of SnakeActor.mTurns */
enum { kPutsOnFloor = 2, kPutsOnBody = 10, kPutsOnWall = 11, kLaysOut = 17 };       /* x9e0_; the last is a guess */

#define IS_DONE(self) ((self)->mBody.mMotion->mLayers->mFlags & 4)      /* his motion has come to its end */
#define LIFT(self) ((self)->mTurns[kLift].y + (self)->mTurns[kLift2].y)

/* It isn't possible here: he goes back to what he does in that pose. */
#define GIVE_UP(self, pose)                             \
    SnakeRefuseSound();                                      \
    SnakeBeginAct(self, lbl_7F485D9C[pose]);              \
    return

/* A fight against walls while he lies; otherwise it leaves his yaw alone. */
#define KEEP_OFF_WALLS(self, isLying)                   \
    if (isLying) {                                      \
        fn_7F293E9C(self);                              \
    } else {                                            \
        s32 yaw = (self)->mControl.mTurn.y;                 \
        fn_7F297DBC(self, 500.0f, 950.0f);              \
        (self)->mControl.mTurn.y = yaw;                 \
    }

/* His eyes stay near the hand and look at it. */
#define LOOK_AT_HAND(self, down)                                                \
    SnakePartPlace(self, kPartHand, &hand);                                        \
    if ((self)->mEye.y < hand.y + 500.0f) {                                     \
        (self)->mEye.y = hand.y + 500.0f;                                       \
    }                                                                           \
    PSVEC4Subtract(&hand, &(self)->mEye, &way);                                 \
    way.y = 0.0f;                                                               \
    length = VecLength(&way);                                                   \
    if (length > 320.0f) {                                                      \
        VecSetLength(&way, &step, 0.0f, length - 160.0f);                       \
        (self)->mEye.x += step.x;                                               \
        (self)->mEye.z += step.z;                                               \
    }                                                                           \
    PSVEC4Subtract(&hand, &(self)->mEye, &way);                                 \
    VecToAngles(&way, &angles);                                                 \
    (self)->mLook.x = angles.x - (down)

/* C4 on whom he has got hold of. */
void PlantC4OnHeldAct(SnakeActor* self, s32 time) {
    SnakeOwnSet(0x2300);
    SnakeSharedSet(0x6000000);
    if (time == 0) {
        SnakeSetMotion(self, 0x142, 0, 6);
    }
    if (SnakeFramePassed(self, 24)) {
        self->xa74_ = (s32)self->mHeld;
        self->mHeld = NULL;
        self->mBlow.mHit &= ~2LL;
        SnakeSetBlow(self, 0x11001000, -1, 300.0f, 650.0f, 300.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 650.0f, 0x200000000000LL,
                     fn_7F2A7E2C);
        self->xa70_ = 1;
        return;
    }
    if (self->xa70_ == 1 && (self->mBlow.mHit & 2) != 0 && self->mHeld == (TargetTouch*)self->xa74_) {
        self->mHeld->xc_ |= 0x100000;
        self->mHeld = NULL;
        self->x9e0_ = kPutsOnBody;
    }
    if (IS_DONE(self)) {
        SnakeOwnClear(0x300);
        SnakeSharedClear(0x6000000);
        SnakeBeginAct(self, lbl_7F485D9C[self->xf40_]);
    }
}

/* C4 on the floor. */
void PlantC4FloorAct(SnakeActor* self, s32 time) {
    s32 pose = self->xf40_;

    if (time == 0) {
        if (SnakeSharedHas(0x400000000000LL) != 0) {
            GIVE_UP(self, pose);
        }
        if (pose == kLies && SnakeFindWallAhead(self, 1, 0x10, 0, NULL, 12, 748.0f, 950.0f)) {
            GIVE_UP(self, pose);
        }
        if (pose == kLies && !SnakeHasRoomAbove(self, 1000.0f)) {
            GIVE_UP(self, pose);
        }
        if (pose != kLies) {
            SnakeSetMotion(self, 0x143, 0, 6);
            self->xa74_ = 28;
        } else {
            SnakeSetMotion(self, 0x144, 0, 6);
            self->xa74_ = 32;
        }
        self->xa80_ = -1;
        self->xa90_ = 0;
        self->xa92_ = 0xC0;
        self->xa94_ = 32;
        self->xa96_ = 1;
    }
    if (self->xf40_ != kLies) {
        fn_7F02407C(&self->mControl, 248.0f);
    }
    SnakeSharedSet(0x6000000);
    SnakeOwnSet(0x2320);
    if (pose == kLies && SnakeSharedHas(1) != 0) {
        SnakePartPlace(self, 12, &self->mEye);
        self->mEye.y += 250.0f;
    }
    KEEP_OFF_WALLS(self, pose == kLies);
    self->xa84_ = PlantBend(self, 18.2f);
    if (self->xa70_ == 1 || SnakeFramePassed(self, self->xa74_ - 1)) {
        ControlWall floors[2];
        Vec4 from = {47.5f, -131.5f, 7.5f, 0.0f};
        Vec4 at;
        f32 heights[2];

        if (self->xa84_ == 0) {
            self->xa70_ = 1;
            fn_7F290FB0(self, 0);
        } else {
            fn_7F290FD0(self, 0);
            self->xa70_ = 0;
            TransformSet(&self->mBody.mObject->mParts[kPartHand].mMatrix);
            TransformPoints(&from, &at, 1);
            at.y += LIFT(self);
            heights[0] = NOWHERE;
            if (fn_7F106A30(gShownGrounds, &at, FLOORS, 0) & 1) {
                fn_7F106FC0(heights);
                fn_7F106DDC(floors, NULL);
                if (!(floors[0].mFlags & 0x100) && !TargetIsAhead(&at, self->mControl.mRotation.y, 0x300, 0x10, 1000.0f) &&
                    at.y - heights[0] < 125.0f) {
                    self->x9e0_ = kPutsOnFloor;
                    self->x9f0_ = floors[0];
                    self->mHeldTarget = NULL;
                    self->mHeldTouch = NULL;
                } else {
                    SnakeRefuseSound();
                }
            } else {
                SnakeRefuseSound();
            }
        }
    }
    self->xa92_ -= 2;
    if (self->xa92_ < 0x10) {
        self->xa92_ = 0x10;
    }
    if (SnakeSharedHas(1) != 0) {
        Vec4 way;
        Vec4 step;
        Vec4 hand;
        Angles angles;
        f32 length;

        LOOK_AT_HAND(self, pose == kLies ? 0xA0 : 0x140);
    }
    if (IS_DONE(self)) {
        if (pose == kLies) {
            self->mLook.x = FirstPersonPitch[0].x = self->mSlope;
        } else {
            self->mLook.x = FirstPersonPitch[0].x = 0;
        }
        SnakeSharedClear(0x6000000);
        SnakeOwnClear(0x300);
        SnakeBeginAct(self, lbl_7F485D9C[pose]);
    }
}

/* C4 on the wall he leans on. */
void PlantC4WallAct(SnakeActor* self, s32 time) {
    s32 squats;

    SnakeOwnSet(0x1000);
    SnakeSharedSet(0x6000000);
    SnakeOwnSet(0x300);
    squats = self->xf40_ == kSquats;
    if (time == 0) {
        fn_7F294528(self);
        if (squats) {
            SnakeSetMotion(self, 0x141, 0, 6);
            SnakeSetHighMotion(self, -1, 0, 0);
            self->xa74_ = 23;
        } else {
            SnakeSetMotion(self, 0x140, 0, 6);
            SnakeSetHighMotion(self, -1, 0, 0);
            self->xa74_ = 24;
        }
    }
    if (SnakeFramePassed(self, self->xa74_ - 2)) {
        Vec4 at;
        Vec4 from = {47.5f, -131.5f, 7.5f, 0.0f};

        TransformSet(&self->mBody.mObject->mParts[kPartHand].mMatrix);
        TransformPoints(&from, &at, 1);
        if (fn_7F10B744(self->mControl.mMap, &self->mControl.mPosition, &at, 0x4C, 0, 0)) {
            SnakeRefuseSound();
        } else {
            Angles angles;

            angles.x = 0;
            angles.y = self->mControl.mTurn.y + 0x800;
            angles.z = 0;
            if (SnakeFindWall(self->mControl.mMap, &at, &lbl_7F493220, &angles, 0x4C, 0x100, 0, 250.0f)) {
                self->xa70_ = 1;
                self->x9f0_ = lbl_80580B64->mFacedWall;
            } else {
                SnakeRefuseSound();
            }
        }
    }
    if (SnakeFramePassed(self, self->xa74_) && self->xa70_ == 1) {
        self->x9e0_ = kPutsOnWall;
        self->mHeldTarget = NULL;
        self->mHeldTouch = NULL;
    }
    if (IS_DONE(self)) {
        SnakeSharedClear(0x6000000);
        SnakeOwnClear(0x300);
        if (squats) {
            SnakeBeginAct(self, SnakeLeanSquatAct);
        } else {
            SnakeBeginAct(self, SnakeLeanAct);
        }
    }
}

/* His arm as he holds the book. */
static void PlantBookArm(SnakeActor* self) {
    Angles shoulder = {700, 400, 400, 0};
    Angles head = {0, -480, 0, 0};
    Angles wrist = {0, 80, 0, 0};

    shoulder.x += self->mTurnGoals[6].x;
    fn_7F297100(self, &shoulder, 6);
    fn_7F297100(self, &shoulder, 10);
    fn_7F297100(self, &head, 5);
    fn_7F297100(self, &wrist, 9);
}

/* Bends him, a little more or less in each frame, until his hand is that high above the ground. 1: it is, or it takes too long. */
s32 PlantBend(SnakeActor* self, f32 height) {
    s32 isThere = 1;
    s32 mask = self->mWeapon == kWeaponBook ? 0x4000U : 0x10U;
    Vec4 middle;
    Vec4 hand;
    Vec4 at;
    Vec4 left;
    Vec4 leftAt;
    Angles turn;
    f32 heights[2];
    f32 leftHeights[2];

    SnakePartPlace(self, 0, &middle);
    SnakePartPlace(self, kPartHand, &hand);
    SnakePartPlace(self, 10, &left);
    middle.y += LIFT(self);
    hand.y += LIFT(self);
    left.y += LIFT(self);
    heights[0] = NOWHERE;
    leftHeights[0] = NOWHERE;
    at = hand;
    leftAt = left;
    if (self->xf40_ != kLies) {
        at.y += 500.0f - height;
        leftAt.y += 500.0f - height;
    } else {
        at.y += 350.0f - height;
        leftAt.y += 350.0f - height;
    }
    if (fn_7F106A30(gShownGrounds, &at, 15, mask)) {
        fn_7F106FC0(heights);
    }
    if (fn_7F106A30(gShownGrounds, &leftAt, 15, mask)) {
        fn_7F106FC0(leftHeights);
    }
    if (self->xa96_ == 0 && leftHeights[0] > heights[0]) {
        heights[0] = leftHeights[0];
        at = leftAt;
        hand = left;
    }
    if (AbsF(self->mControl.mGround - heights[0]) < 1.0f) {
        if (hand.y > heights[0]) {
            if (self->mWeapon == kWeaponBook) {
                PlantBookArm(self);
            }
            return 1;
        }
    } else if (AbsF(self->mControl.mGround - heights[0]) > 1000.0f) {
        if (self->mWeapon == kWeaponBook) {
            PlantBookArm(self);
        }
        return 1;
    }
    turn = self->mTurns[2];
    at.y = heights[0] + height;
    if (hand.y < at.y) {
        if (++self->xa90_ > self->xa94_) {
            isThere = 1;
        } else if (AbsF(hand.y - at.y) > 32.0f) {
            isThere = 0;
            turn.x -= self->xa92_;
        } else if (AbsF(hand.y - at.y) > 8.0f) {
            isThere = 0;
            turn.x -= 16;
        } else if (AbsF(hand.y - at.y) > 4.0f) {
            turn.x -= 4;
            if (hand.y > heights[0]) {
                isThere = 1;
            }
        } else if (AbsF(hand.y - at.y) > 2.0f) {
            turn.x -= 2;
            if (hand.y > heights[0]) {
                isThere = 1;
            }
        }
        if (turn.x < -0x300) {
            turn.x = -0x300;
            isThere = 1;
        }
    } else {
        if (++self->xa90_ > self->xa94_) {
            isThere = 1;
        } else if (AbsF(hand.y - at.y) > 32.0f) {
            isThere = 0;
            turn.x += self->xa92_;
        } else if (AbsF(hand.y - at.y) > 8.0f) {
            isThere = 0;
            turn.x += 16;
        } else if (AbsF(hand.y - at.y) > 4.0f) {
            isThere = 1;
            turn.x += 4;
        } else if (AbsF(hand.y - at.y) > 2.0f) {
            isThere = 1;
            turn.x += 2;
        }
        if (turn.x > 0x40) {
            turn.x = 0x40;
            isThere = 1;
        }
    }
    turn.z = turn.y = 0;
    fn_7F297100(self, &turn, 2);
    fn_7F297100(self, &turn, 3);
    fn_7F297100(self, &turn, 7);
    turn.x = -(turn.x * 2);
    turn.x -= self->mTurns[0].x;
    fn_7F297100(self, &turn, 6);
    fn_7F297100(self, &turn, 10);
    if (self->mWeapon == kWeaponBook) {
        PlantBookArm(self);
    }
    return isThere;
}

/* How both of the next two begin. */
#define LAY_BEGIN(self, isLying)                                                                \
    if (time == 0) {                                                                            \
        if (SnakeSharedHas(0x400000000000LL) != 0) {                                               \
            GIVE_UP(self, (self)->xf40_);                                                       \
        }                                                                                       \
        if (SnakeFindWallAhead(self, 1, 0x10, 0, NULL, 12, 248.0f, 950.0f)) {                          \
            GIVE_UP(self, (self)->xf40_);                                                       \
        }                                                                                       \
        if (SnakeFindWallAhead(self, 1, 0x10, 0, NULL, 12, 748.0f, 950.0f)) {                          \
            GIVE_UP(self, (self)->xf40_);                                                       \
        }                                                                                       \
        if (isLying && !SnakeHasRoomAbove(self, 1000.0f)) {                                           \
            GIVE_UP(self, (self)->xf40_);                                                       \
        }                                                                                       \
        if (isLying) {                                                                          \
            SnakeSetMotion(self, 0x14A, 0, 6);                                                     \
            (self)->xa80_ = -1;                                                                 \
        } else {                                                                                \
            SnakeSetMotion(self, 0x147, 0, 6);                                                     \
        }                                                                                       \
        (self)->xa84_ = (self)->mControl.mRotation.y;                                           \
        (self)->xa90_ = 0;                                                                      \
        (self)->xa92_ = 0x40;                                                                   \
        (self)->xa94_ = 32;                                                                     \
        (self)->xa96_ = 0;                                                                      \
    }                                                                                           \
    if ((self)->xf40_ != kLies) {                                                               \
        fn_7F02407C(&(self)->mControl, 248.0f);                                                 \
    }                                                                                           \
    SnakeSharedSet(0x4000000);                                                                     \
    SnakeOwnSet(0x2220);                                                                        \
    if (isLying && SnakeSharedHas(1) != 0) {                                                       \
        SnakePartPlace(self, 12, &(self)->mEye);                                                   \
        (self)->mEye.y += 250.0f;                                                               \
    }

#define LAY_NEXT_MOTION(self, isLying)                  \
    if (IS_DONE(self)) {                                \
        if (isLying) {                                  \
            SnakeSetMotion(self, 0x14B, 0, 6);             \
        } else {                                        \
            SnakeSetMotion(self, 0x148, 0, 6);             \
        }                                               \
        (self)->xa70_++;                                \
    }

/* He lays a claymore: his hands go down, the pad turns him until the button is let go, he gets up. */
void PlantClaymoreAct(SnakeActor* self, s32 time) {
    s32 isLying = self->xf40_ == kLies;
    s32 isGround, isLeftGround;

    LAY_BEGIN(self, isLying);
    if (AngleBetween(self->xa84_, self->mControl.mRotation.y) > 8) {
        self->xa90_ = 0;
    }
    self->xa84_ = self->mControl.mRotation.y;
    switch (self->xa70_) {
    case 0:
        LAY_NEXT_MOTION(self, isLying);
        KEEP_OFF_WALLS(self, isLying);
        if (isLying) {
            self->mLook.x = self->mSlope - 0x20;
            self->xa74_ = PlantBend(self, 135.0f);
        } else {
            if (SnakeMotionPart(self) > 0.2f) {
                self->xa74_ = PlantBend(self, 135.0f);
            }
            self->mLook.x = 256.0f + self->mTurnGoals[2].x;
        }
        break;
    case 1:
        self->x9e0_ = 1;
        if (!(self->mPad->mButtons & kPadSquare) && self->xa74_ == 1) {
            ControlWall floors[2];
            Vec4 hand;
            Vec4 left;
            Vec4 head;
            f32 heights[2];
            f32 leftHeights[2];
            f32 begin;

            SnakePartPlace(self, kPartHand, &hand);
            SnakePartPlace(self, 10, &left);
            SnakePartPlace(self, 11, &head);
            hand.y += LIFT(self);
            left.y += LIFT(self);
            head.y += LIFT(self);
            leftHeights[0] = heights[0] = NOWHERE;
            if ((isGround = fn_7F106A30(gShownGrounds, &hand, FLOORS, 0) & 1) != 0) {
                fn_7F106DDC(floors, NULL);
                if (!(floors[0].mFlags & 0x400)) {
                    fn_7F106FC0(heights);
                }
            }
            if ((isLeftGround = fn_7F106A30(gShownGrounds, &left, FLOORS, 0) & 1) != 0) {
                fn_7F106DDC(floors, NULL);
                if (!(floors[0].mFlags & 0x400)) {
                    fn_7F106FC0(leftHeights);
                }
            }
            if (leftHeights[0] > heights[0]) {
                heights[0] = leftHeights[0];
            }
            if (!isLying && fn_7F10B744(self->mControl.mMap, &head, &hand, 15, 0x10, 0x10)) {
                begin = 0.6f;
                SnakeRefuseSound();
            } else if (isGround || isLeftGround) {
                if (!SnakeFindWallAhead(self, 1, 0x10, 0, NULL, 12, 248.0f, 950.0f) &&
                    !TargetIsAhead(&hand, self->mControl.mRotation.y, 0x300, 0x10, 1000.0f) && hand.y - heights[0] < 200.0f) {
                    self->x9e0_ = kPutsOnFloor;
                    self->x9f0_ = floors[0];
                    begin = 0.0f;
                } else {
                    SnakeRefuseSound();
                    begin = 0.6f;
                }
            } else {
                SnakeRefuseSound();
                begin = 0.6f;
            }
            if (isLying) {
                SnakeSetMotionAt(self, 0x14C, 6, begin);
            } else {
                SnakeSetMotionAt(self, 0x149, 6, begin);
            }
            SnakeOwnSet(0x300);
            SnakeSharedSet(0x2000000);
            self->xa70_++;
        } else if (SnakeSharedHas(1) != 0) {
            fn_7F29E0C8(self);
        } else {
            fn_7F29E0C8(self);
        }
        if (isLying) {
            fn_7F293E9C(self);
        } else if (SnakeFindWallAhead(self, 1, 0x10, 0, NULL, 12, 248.0f, 950.0f)) {
            self->mControl.mRotation.y = self->mControl.mTurn.y = self->x522_;
        } else {
            s32 yaw = self->mControl.mTurn.y;

            fn_7F297DBC(self, 500.0f, 950.0f);
            self->mControl.mTurn.y = yaw;
        }
        if (isLying) {
            self->xa74_ = PlantBend(self, 135.0f);
            self->mLook.x = self->mSlope - 0x20;
        } else {
            self->xa74_ = PlantBend(self, 135.0f);
            self->mLook.x = 256.0f + self->mTurnGoals[2].x;
        }
        break;
    case 2:
        SnakeOwnSet(0x300);
        SnakeSharedSet(0x2000000);
        KEEP_OFF_WALLS(self, isLying);
        if (isLying) {
            if (SnakeMotionPart(self) < 0.9f) {
                PlantBend(self, 270.0f);
            }
            self->mLook.x = self->mSlope;
        } else {
            if (SnakeMotionPart(self) < 0.9f) {
                PlantBend(self, 270.0f);
            }
            self->mLook.x = 256.0f + self->mTurnGoals[2].x;
        }
        if (IS_DONE(self)) {
            SnakeSharedClear(0x6000000);
            SnakeOwnClear(0x300);
            SnakeBeginAct(self, lbl_7F485D9C[self->xf40_]);
        }
        break;
    }
}

/* He lays a book, between his hands. */
void PlantBookAct(SnakeActor* self, s32 time) {
    s32 isLying = self->xf40_ == kLies;

    LAY_BEGIN(self, isLying);
    switch (self->xa70_) {
    case 0:
        LAY_NEXT_MOTION(self, isLying);
        if (isLying) {
            fn_7F293E9C(self);
            fn_7F297F08(self, 500.0f, 1200.0f, 100.0f, 1300.0f);
        } else {
            s32 yaw = self->mControl.mTurn.y;

            fn_7F297F08(self, 500.0f, 850.0f, 100.0f, 950.0f);
            self->mControl.mTurn.y = yaw;
        }
        if (isLying) {
            self->xa74_ = PlantBend(self, 135.0f);
        } else if (SnakeMotionPart(self) > 0.2f) {
            self->xa74_ = PlantBend(self, 135.0f);
        }
        self->x9e0_ = kLaysOut;
        break;
    case 1:
        if (self->xa74_ == 1) {
            ControlWall floors[2];
            Vec4 middle;
            Vec4 left;
            Vec4 head;
            f32 heights[2];
            s32 isGround;
            f32 begin;

            SnakePartPlace(self, kPartHand, &middle);
            SnakePartPlace(self, 10, &left);
            SnakePartPlace(self, 11, &head);
            middle.y += LIFT(self);
            left.y += LIFT(self);
            head.y += LIFT(self);
            heights[0] = NOWHERE;
            PSVEC4Add(&middle, &left, &middle);
            PSVEC4Scale(&middle, &middle, 0.5f);
            if ((isGround = fn_7F106A30(gShownGrounds, &middle, FLOORS, 0) & 1) != 0) {
                fn_7F106DDC(floors, NULL);
                if (!(floors[0].mFlags & 0x400)) {
                    fn_7F106FC0(heights);
                }
            }
            if (!isLying && fn_7F10B744(self->mControl.mMap, &head, &middle, 15, 0x10, 0x10)) {
                begin = 0.6f;
                SnakeRefuseSound();
            } else if (isGround) {
                if (!SnakeFindWallAhead(self, 1, 0x10, 0, NULL, 12, 248.0f, 950.0f) &&
                    !TargetIsAhead(&middle, self->mControl.mRotation.y, 0x300, 0x10, 1000.0f) && middle.y - heights[0] < 600.0f) {
                    self->x9e0_ = kPutsOnFloor;
                    self->x9f0_ = floors[0];
                    begin = 0.6f;
                } else {
                    SnakeRefuseSound();
                    begin = 0.6f;
                }
            } else {
                SnakeRefuseSound();
                begin = 0.6f;
            }
            if (isLying) {
                SnakeSetMotionAt(self, 0x14C, 6, begin);
            } else {
                SnakeSetMotionAt(self, 0x149, 6, begin);
            }
            SnakeOwnSet(0x300);
            SnakeSharedSet(0x2000000);
            self->xa70_++;
        } else {
            self->x9e0_ = kLaysOut;
        }
        KEEP_OFF_WALLS(self, isLying);
        if (isLying) {
            self->xa74_ = PlantBend(self, 135.0f);
        } else {
            self->xa74_ = PlantBend(self, 135.0f);
        }
        break;
    case 2:
        SnakeOwnSet(0x300);
        SnakeSharedSet(0x2000000);
        KEEP_OFF_WALLS(self, isLying);
        if (isLying) {
            if (SnakeMotionPart(self) < 0.9f) {
                PlantBend(self, 135.0f);
            }
        } else {
            if (SnakeMotionPart(self) < 0.9f) {
                PlantBend(self, 135.0f);
            }
        }
        if (IS_DONE(self)) {
            self->mLook.x = FirstPersonPitch[0].x = self->mSlope;
            SnakeSharedClear(0x6000000);
            SnakeOwnClear(0x300);
            SnakeBeginAct(self, lbl_7F485D9C[self->xf40_]);
            return;
        }
        break;
    }
    if (SnakeSharedHas(1) != 0) {
        Vec4 way;
        Vec4 step;
        Vec4 hand;
        Angles angles;
        f32 length;

        LOOK_AT_HAND(self, isLying ? 0xA0 : 0x50);
    }
}
