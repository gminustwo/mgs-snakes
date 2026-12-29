#include "Engine/Ease.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Camera.h"
#include "Game/Effects.h"
#include "Game/HudFlags.h"
#include "Game/PadVibration.h"
#include "Game/QuickChange.h"
#include "Game/SnakeOrder.h"
#include "Game/SoundPlace.h"
#include "Sdk/MTX.h"

/* Snake on a ladder: he gets on at the start, climbs up and down, falls when he is hit, and gets off at the end. The script says where it
 * is and which motions he plays. Each step is 500 high, and two parts of him (the hands, a guess) hold the rungs in turn: his motions leave
 * his place where it is, so after each step it is moved to where the part is, and the drawn figure eases over to it. */

enum {                              /* sLadder.mFlags */
    kLadderUsed = 1,                /* he is on his way or on it */
    kLadderDown = 2,                /* his last step went down */
    kLadderSecondHand = 0x10,       /* part 6 holds the rung, not part 10 */
    kLadderGoesUp = 0x20,           /* he climbs by himself, */
    kLadderGoesDown = 0x40          /* option 'd' */
};

typedef struct Ladder {
    SnakeOrder mOrder;              /* 0x00  number 7: on or off the ladder */
    Vec4 mStart;                    /* 0x10  option 's' */
    Vec4 mEnd;                      /* 0x20  option 'e' */
    Vec4 mPlace;                    /* 0x30  where he got on */
    f32 mBottom;                    /* 0x40  option 'l' */
    f32 mTop;                       /* 0x44 */
    s16 mStartYaw;                  /* 0x48 */
    s16 mEndYaw;                    /* 0x4A */
    s32 mFlags;                     /* 0x4C */
    u8 mHold;                       /* 0x50  the numbers of his motions, option 'b': he holds on, */
    u8 mHold2;                      /* 0x51  with the other hand, */
    u8 mUp;                         /* 0x52 */
    u8 mDown;                       /* 0x53 */
    u8 mGetOn;                      /* 0x54  with 's' */
    u8 mGetOff;                     /* 0x55  with 'e' */
    u8 mHurt;                       /* 0x56  he is hit and holds on, */
    u8 mHurt2;                      /* 0x57 */
    u8 mSlip;                       /* 0x58  he is hit and lets go, */
    u8 mSlip2;                      /* 0x59 */
    u8 mFall;                       /* 0x5A  falls */
    u8 mLand;                       /* 0x5B  and hits the ground */
} Ladder;
CHECK_SIZEOF(Ladder, 0x5C);

extern SnakeAct lbl_7F485DB0;       /* he lies there: dead, */
extern SnakeAct lbl_7F485DB4;       /* or not (guesses) */

static f32 sSlide;                  /* 80580560  he slips that much further down */
static s32 sUnused;                 /* 80580564  only set */
static Vec4 sLag;                   /* 80580568  the figure still has to go that far */
static f32 sReach;                  /* 80580578  how far the hand is above his place */
static f32 sRung;                   /* 8058057C  the height of the rung he holds */
static Ladder sLadder;              /* 80580580 */

static void ItemFlagsBar(s32 flags);
static void LadderHold(SnakeActor* snake, s32 time);
static void LadderUp(SnakeActor* snake, s32 time);
static void LadderDown(SnakeActor* snake, s32 time);
static void LadderHurt(SnakeActor* snake, s32 time);
static void LadderFall(SnakeActor* snake, s32 time);
static void LadderHit(SnakeActor* snake, u64 kind, s32 isHard);

#define PART_HEIGHT(snake, part) ((snake)->mBody.mObject->mParts[part].mMatrix.mRow[3].y)

static void LadderTakeRung(SnakeActor* snake) {
    sRung = 50.0f + PART_HEIGHT(snake, 6);
    sReach = sRung - snake->mControl.mPosition.y;
}

static void LadderNextRung(SnakeActor* snake, s32 isDown, s32 flags) {
    Vec4 at;
    f32 height;

    if (flags & kLadderSecondHand) {
        height = 50.0f + PART_HEIGHT(snake, 6);
    } else {
        height = 50.0f + PART_HEIGHT(snake, 10);
    }
    sReach = height - snake->mControl.mPosition.y;
    if (isDown == 0) {
        sRung += 500.0f;
    } else {
        sRung -= 500.0f;
    }
    at = snake->mControl.mPosition;
    at.y = sRung - sReach;
    sLag.y = at.y - snake->mControl.mPosition.y;
}

static void LadderKeepHeight(SnakeActor* snake, s32 flags) {
    Vec4 at;
    f32 height;

    if (flags & kLadderSecondHand) {
        height = 50.0f + PART_HEIGHT(snake, 6);
    } else {
        height = 50.0f + PART_HEIGHT(snake, 10);
    }
    sReach = height - snake->mControl.mPosition.y;
    at = snake->mControl.mPosition;
    at.y = sRung - sReach;
    sLag.y = at.y - snake->mControl.mPosition.y;
}

static void LadderKeepPlace(SnakeActor* snake, s32 flags) {
    Ladder* ladder = &sLadder;
    Vec4 way;
    Vec4 at;
    Vec4 side = {220.0f, 0.0f, 0.0f, 0.0f};

    at = ladder->mPlace;
    if (!(ladder->mFlags & kLadderSecondHand)) {
        TransformMake(&at, &snake->mControl.mRotation);
        TransformPoints(&side, &at, 1);
    }
    PSVEC4Subtract(&at, &snake->mControl.mPosition, &way);
    sLag.x = way.x;
    sLag.z = way.z;
}

static void LadderEaseHeight(SnakeActor* snake) {
    f32 step = sLag.y;

    sLag.y = EaseFBy4(sLag.y, 0.0f);
    step -= sLag.y;
    snake->mControl.mPosition.y += step;
}

static void LadderEasePlace(SnakeActor* snake) {
    f32 step;

    step = sLag.x;
    sLag.x = EaseFBy4(sLag.x, 0.0f);
    step -= sLag.x;
    snake->mControl.mPosition.x += step;
    step = sLag.z;
    sLag.z = EaseFBy4(sLag.z, 0.0f);
    step -= sLag.z;
    snake->mControl.mPosition.z += step;
}

static void LadderToPlace(SnakeActor* snake) {
    Ladder* ladder = &sLadder;
    Vec4 way;
    Vec4 at;
    Vec4 side = {220.0f, 0.0f, 0.0f, 0.0f};

    at = ladder->mPlace;
    if (!(ladder->mFlags & kLadderSecondHand)) {
        TransformMake(&at, &snake->mControl.mRotation);
        TransformPoints(&side, &at, 1);
    }
    PSVEC4Subtract(&at, &snake->mControl.mPosition, &way);
    way.y = snake->x4e0_.y;
    PSVEC4Add(&snake->mControl.mStep, &way, &snake->mControl.mStep);
    SnakeOwnSet(0x2040000);
    sLag.x = 0.0f;
    sLag.z = 0.0f;
}

static void LadderFollow(SnakeActor* snake) {
    Vec4 at;
    Vec4 middle;
    Vec4 range = {500.0f, 150.0f, 500.0f, 0.0f};

    if (SnakeSharedHas(1) != 0) {
        SnakePartPlace(snake, 12, &snake->mEye);
    } else {
        at = gCameraFollowed[0];
        middle = snake->mControl.mPosition;
        ClampFAllAround(&at, &middle, &range, 3);
        snake->mEye = at;
    }
}

static void LadderGetOn(SnakeActor* snake, s32 time) {
    Ladder* ladder;
    s32 isDone = 0;

    SnakeOwnSet(0x200322);
    SnakeSharedSet(0x40000000);
    ladder = &sLadder;
    if (time == 0) {
        SnakeEyesOff(snake);
        SnakeSetMotionFile(snake, lbl_805808D8->mMotionFile);
        SnakeSetMotion(snake, ladder->mGetOn, 0, 0);
        SnakeOwnSet(0x40000);
        HudFlagsSet(1);
    }
    LadderFollow(snake);
    if (snake->mBody.mMotion->mLayers->mFlags & 4) {
        snake->mControl.mPosition.y -= 40.0f;
    }
    if (snake->mBody.mMotion->mLayers->mFlags & 1) {
        isDone = 1;
        SnakeSharedClear(0x2000);
        SnakeBeginAct(snake, LadderHold);
        snake->mBody.mMotion->mLayers->mFlags |= 2;
        ladder->mPlace = snake->mControl.mPosition;
        SnakeOwnSet(0x10002040000LL);
        SnakeSetMotion(snake, ladder->mUp, 0, 6);
        snake->mControl.mStep.y = 0.0f;
        ladder->mFlags &= ~kLadderDown;
        ladder->mFlags |= kLadderSecondHand;
        SnakeFindPlace(snake);
        LadderTakeRung(snake);
        sUnused = 0;
        sLag = lbl_7F493220;
        SnakeEndUnhurt(snake);
        lbl_80580AC0 = LadderHit;
        HudFlagsClear(2);
    }
    snake->mControl.mStep.y = 0.0f;
    SnakeTellScript(snake, 3, time, isDone);
}

static void LadderGetOff(SnakeActor* snake, s32 time) {
    Ladder* ladder;
    s32 isDone = 0;

    SnakeOwnSet(0x200362);
    SnakeSharedSet(0x40000000);
    ladder = &sLadder;
    if (time == 0) {
        SnakeEyesOff(snake);
        snake->mBody.mMotion->mLayers->mFlags &= ~2;
        SnakeOwnSet(0x10002040000LL);
        SnakeSetMotion(snake, ladder->mGetOff, 0, 6);
    }
    LadderFollow(snake);
    if (snake->mBody.mMotion->mLayers->mFlags & 4) {
        isDone = 1;
        SnakeOwnSet(0x80);
        SnakeEndUnhurt(snake);
        SnakeSharedClear(0x10000);
        SnakeBeginAct(snake, lbl_7F485D9C[0]);
        lbl_805808D8->mYaw = ladder->mEndYaw;
        ladder->mFlags &= ~kLadderUsed;
        SnakeFindPlace(snake);
        HudFlagsClear(3);
        lbl_80580AC0 = NULL;
    }
    SnakeTellScript(snake, 4, time, isDone);
}

static void LadderHold(SnakeActor* snake, s32 time) {
    Ladder* ladder;

    SnakeOwnSet(0x2120);
    SnakeOwnSet(0x300000);
    SnakeSharedSet(0x40000000);
    ItemFlagsBar(0x2C);
    ladder = &sLadder;
    if (time == 0) {
        SnakeOwnSet(0x10002040000LL);
        if (ladder->mFlags & kLadderSecondHand) {
            SnakeSetMotion(snake, ladder->mHold, 0, 12);
        } else {
            SnakeSetMotion(snake, ladder->mHold2, 0, 12);
        }
        LadderKeepHeight(snake, ladder->mFlags);
        LadderKeepPlace(snake, ladder->mFlags);
    }
    LadderFollow(snake);
    if (SnakeSharedHas(1) != 0) {
        SnakeOwnSet(8);
        fn_7F29E0A8(snake);
    } else {
        u32 buttons = snake->mPad->mButtons;

        if ((buttons & kPadUp || ladder->mFlags & kLadderGoesUp)
            && snake->mControl.mPosition.y < 50.0f + (ladder->mTop - 500.0f)) {
            SnakeBeginAct(snake, LadderUp);
            LadderToPlace(snake);
        } else if ((buttons & kPadDown || ladder->mFlags & kLadderGoesDown)
                   && snake->mControl.mPosition.y > 500.0f + ladder->mBottom - 50.0f) {
            SnakeBeginAct(snake, LadderDown);
            LadderToPlace(snake);
        }
    }
    snake->mControl.mStep.y = 0.0f;
    LadderEaseHeight(snake);
    LadderEasePlace(snake);
}

static void ItemFlagsBar(s32 flags) {
    gItemFlagsBarred |= flags;
}

static void LadderUp(SnakeActor* snake, s32 time) {
    Ladder* ladder;
    s32 start, frames;
    s32 isFirst, isSecond;

    SnakeOwnSet(0x200120);
    SnakeOwnSet(0x102000);
    SnakeSharedSet(0x40000000);
    ItemFlagsBar(0x2C);
    ladder = &sLadder;
    if (time == 0) {
        if (ladder->mFlags & kLadderDown) {
            ladder->mFlags &= ~kLadderDown;
        }
        if (ladder->mFlags & kLadderSecondHand) {
            start = 1;
            frames = 6;
            LadderToPlace(snake);
        } else {
            start = 35;
            frames = 6;
        }
        SnakeOwnSet(0x10002040000LL);
        SnakeSetMotion(snake, ladder->mUp, start, frames);
    }
    LadderFollow(snake);
    isFirst = SnakeFramePassed(snake, 1);
    isSecond = SnakeFramePassed(snake, 35);
    if (time != 0 && (isFirst || isSecond)) {
        if (isFirst) {
            ladder->mFlags |= kLadderSecondHand;
        } else {
            ladder->mFlags &= ~kLadderSecondHand;
        }
        LadderNextRung(snake, 0, ladder->mFlags);
        if ((!(snake->mPad->mButtons & kPadUp) && !(ladder->mFlags & kLadderGoesUp))
            || snake->mControl.mPosition.y >= 50.0f + (ladder->mTop - 500.0f) || SnakeSharedHas(1) != 0) {
            SnakeOwnSet(0x2040000);
            SnakeBeginAct(snake, LadderHold);
            return;
        }
    }
    if (snake->mBody.mMotion->mLayers->mFlags & 1) {
        LadderToPlace(snake);
        snake->mControl.mStep.y = 0.0f;
    }
    LadderEaseHeight(snake);
}

static void LadderDown(SnakeActor* snake, s32 time) {
    Ladder* ladder;
    f32 before;
    s32 start, frames;
    s32 isFirst, isSecond;

    SnakeOwnSet(0x2120);
    SnakeOwnSet(0x300000);
    SnakeSharedSet(0x40000000);
    ItemFlagsBar(0x2C);
    ladder = &sLadder;
    if (time == 0) {
        if (!(ladder->mFlags & kLadderDown)) {
            ladder->mFlags |= kLadderDown;
        }
        if (ladder->mFlags & kLadderSecondHand) {
            start = 1;
            frames = 6;
            LadderToPlace(snake);
        } else {
            start = 40;
            frames = 6;
        }
        SnakeOwnSet(0x10002040000LL);
        SnakeSetMotion(snake, ladder->mDown, start, frames);
        sSlide = 50.0f;
    }
    LadderFollow(snake);
    before = sSlide;
    sSlide = EaseFBy8(sSlide, 0.0f);
    snake->mControl.mPosition.y += before - sSlide;
    isFirst = SnakeFramePassed(snake, 1);
    isSecond = SnakeFramePassed(snake, 40);
    if (time != 0 && (isFirst || isSecond)) {
        if (isFirst) {
            ladder->mFlags |= kLadderSecondHand;
        } else {
            ladder->mFlags &= ~kLadderSecondHand;
        }
        LadderNextRung(snake, 1, ladder->mFlags);
        if ((!(snake->mPad->mButtons & kPadDown) && !(ladder->mFlags & kLadderGoesDown))
            || snake->mControl.mPosition.y <= 500.0f + ladder->mBottom - 50.0f || SnakeSharedHas(1) != 0) {
            SnakeOwnSet(0x2040000);
            SnakeBeginAct(snake, LadderHold);
            return;
        }
        sSlide = 50.0f;
    }
    if (snake->mBody.mMotion->mLayers->mFlags & 1) {
        LadderToPlace(snake);
        snake->mControl.mStep.y = 0.0f;
    }
    LadderEaseHeight(snake);
}

/* A part of him stays where it was when the motion began. */
#define KEEP_PART(snake, part)                                                  \
    SnakePartPlace(snake, part, &at);                                              \
    PSVEC4Subtract(&snake->mHoldAt, &at, &way);                                 \
    PSVEC4Add(&snake->mControl.mPosition, &way, &at);                           \
    ControlSetPosition(&snake->mControl, &at);                                  \
    SnakeOwnSet(0x2040010)

static void LadderHurt(SnakeActor* snake, s32 time) {
    Ladder* ladder;
    Vec4 at;
    Vec4 way;

    SnakeOwnSet(0x120);
    SnakeOwnSet(0x302000);
    SnakeSharedSet(0x40000000);
    ItemFlagsBar(0x2C);
    ladder = &sLadder;
    if (time == 0) {
        SnakeOwnSet(0x10002040010LL);
        if (snake->mLowMotion == ladder->mUp) {
            if (ladder->mFlags & kLadderSecondHand) {
                ladder->mFlags &= ~kLadderSecondHand;
            } else {
                ladder->mFlags |= kLadderSecondHand;
            }
            snake->xa70_ = 1;
        } else if (snake->mLowMotion == ladder->mDown) {
            snake->xa70_ = 2;
        }
        if (ladder->mFlags & kLadderSecondHand) {
            SnakeSetMotion(snake, ladder->mHurt, 0, 6);
            SnakePartPlace(snake, 10, &snake->mHoldAt);
        } else {
            SnakeSetMotion(snake, ladder->mHurt2, 0, 6);
            SnakePartPlace(snake, 6, &snake->mHoldAt);
        }
    }
    LadderFollow(snake);
    if (ladder->mFlags & kLadderSecondHand) {
        KEEP_PART(snake, 10);
    } else {
        KEEP_PART(snake, 6);
    }
    if (SnakeSharedHas(1) != 0) {
        SnakeOwnSet(8);
        fn_7F29E0A8(snake);
    }
    if (snake->mBody.mMotion->mLayers->mFlags & 4) {
        SnakeSetUnhurt(snake, 60);
        SnakeSharedClear(0x200);
        SnakeOwnSet(0x10002040000LL);
        if (snake->xa70_ == 1) {
            LadderNextRung(snake, 0, ladder->mFlags);
        }
        SnakeBeginAct(snake, LadderHold);
        LadderToPlace(snake);
    }
    snake->mControl.mStep.y = 0.0f;
}

static void LadderFall(SnakeActor* snake, s32 time) {
    Ladder* ladder;
    Vec4 at;
    Vec4 way;

    SnakeOwnSet(0x120);
    SnakeOwnSet(0x300002);
    SnakeSharedSet(0x40000000);
    ItemFlagsBar(0x2C);
    ladder = &sLadder;
    if (time == 0) {
        SnakeEyesOff(snake);
        SnakeOwnSet(0x10002040010LL);
        if (snake->mLowMotion == ladder->mUp) {
            if (ladder->mFlags & kLadderSecondHand) {
                ladder->mFlags &= ~kLadderSecondHand;
            } else {
                ladder->mFlags |= kLadderSecondHand;
            }
        }
        if (ladder->mFlags & kLadderSecondHand) {
            SnakeSetMotion(snake, ladder->mSlip, 0, 6);
            SnakePartPlace(snake, 10, &snake->mHoldAt);
        } else {
            SnakeSetMotion(snake, ladder->mSlip2, 0, 6);
            SnakePartPlace(snake, 6, &snake->mHoldAt);
        }
        snake->mFallFrom = snake->mControl.mPosition.y;
    }
    LadderFollow(snake);
    switch (snake->xa70_) {
    case 0:
        if (SnakeFrame(snake) < 16) {
            if (ladder->mFlags & kLadderSecondHand) {
                KEEP_PART(snake, 10);
            } else {
                KEEP_PART(snake, 6);
            }
        }
        if (snake->mBody.mMotion->mLayers->mFlags & 4) {
            SnakeSetMotion(snake, ladder->mFall, 0, 6);
            snake->xa70_ = 1;
            snake->mControl.mFlags &= ~2;
            snake->mControl.mOnGround = 0;
            snake->xa74_ = -96;
        }
        break;
    case 1:
        snake->mControl.mStep.y = snake->xa74_;
        snake->xa74_ -= 16;
        if (snake->mControl.mOnGround & 1) {
            SnakeSetMotion(snake, ladder->mLand, 0, 6);
            snake->xa70_ = 2;
            NewPadVibration(lbl_7F485D84, 1 | kAdds);
            NewPadVibration(lbl_7F485D90, 2 | kAdds);
            snake->mControl.mFlags &= ~1;
            if (SnakeSharedHas(0x8000) == 0) {
                if (snake->mFallFrom - snake->mControl.mPosition.y > 6400.0f) {
                    Vec4 blood;
                    Vec4 speed;

                    snake->mDamage.mLife = 0;
                    SnakeSharedSet(0x8000);
                    fn_7F290FF0(snake);
                    MatrixGetPlace(&snake->mBody.mObject->mParts[11].mMatrix, &blood);
                    speed.x = speed.z = 0.0f;
                    speed.y = -320.0f;
                    fn_7F1E50F0(&snake->mBody.mObject->mParts[11].mMatrix, &blood, &speed, 1, 0);
                    SoundPlayAt(0x1A, &snake->mControl.mPosition, 1);
                } else {
                    SoundPlayAt(0x19, &snake->mControl.mPosition, 1);
                }
            }
        }
        break;
    case 2:
        fn_7F296D54(snake, 250.0f);
        fn_7F296D74(snake, 200.0f, 0.0f);
        if (snake->mBody.mMotion->mLayers->mFlags & 4) {
            snake->mCrawls = 1;
            if (SnakeSharedHas(0x8000) != 0) {
                SnakeBeginAct(snake, lbl_7F485DB0);
            } else {
                SnakeBeginAct(snake, lbl_7F485DB4);
            }
            SnakeOwnSet(0x80);
            SnakeSharedSet(0x420);
            SnakeSetUnhurt(snake, 60);
            SnakeSharedClear(0x10200);
            lbl_805808D8->mYaw = -1;
            SnakeFindPlace(snake);
            HudFlagsClear(1);
            lbl_80580AC0 = NULL;
            ladder->mFlags &= ~kLadderUsed;
            lbl_805808D8->x14_ &= ~0x100;
            lbl_805808D8->x14_ &= ~8;
        }
        break;
    }
}

static void LadderHit(SnakeActor* snake, u64 kind, s32 isHard) {
    s32 sound;

    if (isHard || kind & 0x400023000203E0LL) {
        NewPadVibration(lbl_7F485D84, 1 | kAdds);
        NewPadVibration(lbl_7F485D90, 2 | kAdds);
        sound = isHard ? 0x1A : 0x18;
        SnakeBeginAct(snake, LadderFall);
    } else {
        NewPadVibration(lbl_7F485D74, 1 | kAdds);
        NewPadVibration(lbl_7F485D78, 2 | kAdds);
        sound = 0x19;
        SnakeBeginAct(snake, LadderHurt);
    }
    SoundPlayAt(sound, &snake->mControl.mPosition, 1);
    SnakeSetUnhurt(snake, 0);
    VibrationControlStop(&snake->mVibration);
    TargetForget(&snake->mTarget);
    HudFlagsSet(0x1000000);
}

/* The order: he gets on, or off when he is on it already. */
static s32 LadderUse(SnakeActor* snake, Message* message, s32 count) {
    Ladder* ladder = &sLadder;

    if (!(ladder->mFlags & kLadderUsed)) {
        if (SnakeSharedHas(0xF6B2) != 0 || SnakeWeaponFlags(snake) & 0x60 || SnakeItemFlags(snake) & 0x2C) {
            return -1;
        }
        if (SnakeOwnHas(0x40) != 0 && SnakeOwnHas(0x80) == 0) {
            return -1;
        }
        if (SnakeOwnHas(0x20080) != 0) {
            return -1;
        }
        ControlSetPosition(&snake->mControl, &ladder->mStart);
        snake->mControl.mTurn.y = ladder->mStartYaw;
        snake->mControl.mRotation.y = ladder->mStartYaw;
        SnakeSetUnhurt(snake, 0);
        SnakeLeanReset(snake);
        SnakeLetGo(snake);
        fn_7F29E160();
        SnakeBeginUpperAct(snake, NULL);
        snake->mWeaponState = 3;
        snake->mControl.mFlags |= 3;
        SnakeOwnSet(0x10002240312LL);
        SnakeSharedSet(0x2000);
        HudFlagsSet(3);
        SnakeBeginAct(snake, LadderGetOn);
        ladder->mFlags |= kLadderUsed;
    } else {
        if (SnakeSharedHas(0x200) != 0) {
            return -1;
        }
        if (SnakeSharedHas(0x2000) != 0 || SnakeOwnHas(0x40) != 0) {
            return -1;
        }
        SnakeSharedClear(0x200);
        ControlSetPosition(&snake->mControl, &ladder->mEnd);
        SnakeSetUnhurt(snake, 0);
        snake->mControl.mFlags |= 3;
        SnakeOwnSet(0x10002040312LL);
        SnakeSharedSet(0x2000);
        HudFlagsSet(3);
        SnakeBeginAct(snake, LadderGetOff);
        lbl_805808D8->x14_ &= ~0x100;
        lbl_805808D8->x14_ &= ~8;
    }
    SnakeSharedSet(0x10000);
    return 1;
}

/* The script's command 0xC449FC: from now on the order is known. */
s32 LadderAdd(void) {
    SnakeOrderAdd(&sLadder.mOrder, 7, LadderUse, NULL);
    sLadder.mFlags = 0;
    return 0;
}

/* The script's command 0xC71401: where the ladder is. */
s32 LadderRead(void) {
    Ladder* ladder = &sLadder;
    s32 at[3];

    if (ScriptFind('l') != NULL) {
        ladder->mBottom = ScriptNextNumber();
        ladder->mTop = ScriptNextNumber();
    }
    if (ScriptFind('b') != NULL) {
        ladder->mHold = ScriptNextNumber();
        ladder->mHold2 = ScriptNextNumber();
        ladder->mUp = ScriptNextNumber();
        ladder->mDown = ScriptNextNumber();
        if (ScriptMore() != NULL) {
            ladder->mHurt = ScriptNextNumber();
        }
        if (ScriptMore() != NULL) {
            ladder->mHurt2 = ScriptNextNumber();
        }
        if (ScriptMore() != NULL) {
            ladder->mSlip = ScriptNextNumber();
        }
        if (ScriptMore() != NULL) {
            ladder->mSlip2 = ScriptNextNumber();
        }
        if (ScriptMore() != NULL) {
            ladder->mFall = ScriptNextNumber();
        }
        if (ScriptMore() != NULL) {
            ladder->mLand = ScriptNextNumber();
        }
    }
    if (ScriptFind('s') != NULL) {
        ladder->mGetOn = ScriptNextNumber();
        ScriptNextVector(at);
        IntsToFloats(at, &ladder->mStart.x, 3);
        ladder->mStartYaw = ScriptNextNumber();
    }
    if (ScriptFind('e') != NULL) {
        ladder->mGetOff = ScriptNextNumber();
        ScriptNextVector(at);
        IntsToFloats(at, &ladder->mEnd.x, 3);
        ladder->mEndYaw = ScriptNextNumber();
    }
    ladder->mFlags &= ~(kLadderGoesUp | kLadderGoesDown);
    if (ScriptFind('d') != NULL) {
        if (ScriptNextNumber() == 1) {
            ladder->mFlags |= kLadderGoesUp;
            ladder->mFlags &= ~kLadderGoesDown;
        } else {
            ladder->mFlags |= kLadderGoesDown;
            ladder->mFlags &= ~kLadderGoesUp;
        }
    }
    return 0;
}
