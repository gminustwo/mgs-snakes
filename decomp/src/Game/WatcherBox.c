#include "Game/Watcher.h"

#include "Engine/GameState.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Items.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/WornBox.h"
#include "Runtime/String.h"

/* What a guard does (WatcherWork.x308_ 8) when he sees the cardboard box that Snake is in (a guess): he goes to it (WatcherWork.x38_), looks
 * at it, kicks it or takes it away, shoots at Snake, or goes on. That it is the box is read from the motions and from gItemFlags. */

enum {                              /* WatcherActs.mOrders here */
    kOrderStand = 1,
    kOrderGoggles = 2,              /* he puts them down */
    kOrderTurn = 3,
    kOrder4 = 4,                    /* a sign: he calls or waves (a guess) */
    kOrderLook = 5,                 /* bends down to the box */
    kOrderKick = 6,
    kOrderLift = 7,
    kOrderAim = 8,
    kOrderShoot = 9,
    kOrderReload = 10,
    kOrderShootFast = 13
};

enum {                              /* WatcherWork.x30c_ here, the step */
    kStepNotice = 0,
    kStepGoggles = 1,               /* puts his goggles down */
    kStepGo = 2,
    kStepLifted = 3,
    kStepDone = 4,
    kStepStand = 5,
    kStepSign = 6,
    kStepGoNear = 7,
    kStepWatch = 8,                 /* stands before it */
    kStepLook = 9,                  /* bends down to it */
    kStepKick = 10,
    kStepLift = 11,
    kStepAim = 12,                  /* he can't get to it: shoots at it */
    kStepShoot = 13,
    kStepReload = 14,
    kStepNoticeSign = 15,
    kStepShot = 16,
    kStepWatchQuietly = 17,
    kStepLeave = 18,                /* to the guard who is at it already */
    kStepLost = 19,                 /* it isn't there any more, or no box */
    kStepArrive = 20
};

enum {                              /* motions; what they show is a guess */
    kMotionBend = 40,
    kMotionBent = 41,
    kMotionKick = 42,
    kMotionRise = 43,
    kMotionLift = 44,
    kMotionThrow = 45,
    kMotionThrown = 46,
    kMotionReload1 = 252,
    kMotionReload2 = 265,
    kMotionReload3 = 322,
    kMotionReload4 = 345
};

enum {
    kMotionPlayed = 1,              /* MotionLayer.mFlags */
    kMotionEnds = 4
};

#define ALL_BONES 0xFFFFFFLL
#define STEP(work, step) ((work)->x30c_ = (step), (work)->x314_ = 0)
#define MOTION(acts, motion) ((acts)->mMotion = (motion), (acts)->mTime = 0)

/* The magazine is in the gun again. */
#define MAGAZINE_BACK(acts)                                                                                                   \
    if ((acts)->mMotion == kMotionReload3) {                                                                                  \
        (acts)->mFace->xa8_ = 0;                                                                                              \
    } else if ((acts)->mMotion != kMotionReload1) {                                                                           \
        (acts)->mFace->xa8_ = 1;                                                                                              \
    }

/* He looks round while he stands there. */
#define LOOK_ROUND(work)                                                                                                      \
    if (gState->x13e_ == 2) {                                                                                                 \
        (work)->x334_ |= 0x400;                                                                                               \
    } else {                                                                                                                  \
        (work)->x334_ |= 0x10200;                                                                                             \
    }

#define STAND_ALERT(work)                                                                                                     \
    if (gState->x13e_ == 2) {                                                                                                 \
        (work)->mActs->mOrders = kOrderStand;                                                                                 \
    }


/* He takes the box, holds it, and throws it away. */
static void ActLift(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
        if (acts->mMotion == kMotionLift) {
            acts->x1190_ = NULL;
        }
    }
    if (acts->mCheck(acts)) {
        if (acts->x1190_ != NULL) {
            acts->x1194_ = 1;
            acts->x1190_ = NULL;
        }
        return;
    }
    if (acts->mObey(acts)) {
        if (acts->x1190_ != NULL) {
            acts->x1194_ = 1;
            acts->x1190_ = NULL;
        }
        return;
    }
    if (acts->mMotion == kMotionLift) {
        if (time > 150) {
            fn_7F115CE4(acts, 0x1000);
        }
        if (time > 30) {
            fn_7F115CE4(acts, 0x80000);
        }
        if (time == 150) {
            SoundPlayAt(0x872, &gSnakePosition, 0);
            if ((gItemFlags[SnakeItemInUse()] & 8) && !(gSnakeStatus & 0x8000000000000LL)) {
                Vec at;

                acts->x1194_ = 0;
                at.x = 391.179f;
                at.y = -485.508f;
                at.z = 735.238f;
                acts->x1190_ = fn_7F275108(acts->mControl, acts->mBody, 6, (Vec4*)&at, &acts->x1194_);
            } else {
                acts->xf4c_ = 1;
                fn_7F11599C(acts, fn_7F1263C4);
                return;
            }
        }
        if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
            MOTION(acts, kMotionThrow);
        }
    } else if (acts->mMotion == kMotionThrow) {
        fn_7F115CE4(acts, 0x81000);
        if (time == 30) {
            MOTION(acts, kMotionThrown);
        }
    } else if (acts->mMotion == kMotionThrown) {
        if (time < 40) {
            fn_7F115CE4(acts, 0x1000);
        }
        if (time < 54) {
            fn_7F115CE4(acts, 0x80000);
        }
        if (time == 30) {
            acts->x1194_ = 1;
            acts->x1190_ = NULL;
        }
        if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
            acts->xf4c_ = 1;
            fn_7F11599C(acts, fn_7F1263C4);
            return;
        }
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static void ActKick(WatcherActs* acts, s32 time) {
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 1;
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (acts->mObey(acts)) {
            acts->mFace->mStars = 1;
            return;
        }
        acts->mFace->mStars = 1;
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (time == 48) {
        Vec4 size = {1000.0f, 1000.0f, 1000.0f, 0.0f};

        fn_7F132C28(acts, 0x20000000000000LL, 0, &size);
        SoundStartWith(0x898, 63, NULL, 0, 0);
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
        acts->mFace->mStars = 1;
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* He bends down, stays so for two seconds, and rises. */
static void ActLook(WatcherActs* acts, s32 time) {
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 1;
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        acts->mFace->mStars = 1;
        return;
    }
    if (acts->mMotion == kMotionBend && (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds)) {
        MOTION(acts, kMotionBent);
    }
    if (acts->mMotion == kMotionBent && time == 120) {
        MOTION(acts, kMotionRise);
    }
    if (acts->mMotion == kMotionRise && (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds)) {
        acts->xf4c_ = 1;
        acts->mFace->mStars = 1;
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* One shot at mAimAt. */
static void ActShoot(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x101);
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
        fn_7F12BB10(acts, 2, &acts->mAimAt);
        fn_7F115CE4(acts, 0x8000000);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionPlayed) {
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* Another magazine; mFace->xa8_ says where the old and the new one are. */
static void ActReload(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x101);
    if (acts->mCheck(acts)) {
        MAGAZINE_BACK(acts);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        MAGAZINE_BACK(acts);
        return;
    }
    if (time == 0) {
        fn_7F12AB7C(&acts->mTarget, 0);
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        MAGAZINE_BACK(acts);
        return;
    }
    switch (acts->mMotion) {
    case kMotionReload2:
        if (time == 40) {
            acts->mFace->xa8_ = 2;
        }
        if (time == 69) {
            acts->mFace->xa8_ = 1;
        }
        break;
    case kMotionReload3:
        if (time == 19) {
            acts->mFace->xa8_ = 2;
        }
        if (time == 75) {
            acts->mFace->xa8_ = 1;
        }
        break;
    case kMotionReload4:
        if (time == 24) {
            acts->mFace->xa8_ = 4;
        }
        if (time == 130) {
            acts->mFace->xa8_ = 2;
        }
        if (time == 181) {
            acts->mFace->xa8_ = 1;
        }
        break;
    default:
        if (time == 19) {
            acts->mFace->xa8_ = 4;
        }
        if (time == 66) {
            acts->mFace->xa8_ = 2;
        }
        if (time == 112) {
            acts->mFace->xa8_ = 1;
        }
        break;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & (kMotionPlayed | kMotionEnds)) {
        MAGAZINE_BACK(acts);
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    }
}

static void ActShootFast(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x101);
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
    if (time == 0) {
        fn_7F12BB10(acts, 0x20, NULL);
        (*acts->mFace->xdc_)++;
        fn_7F12AB7C(&acts->mTarget, 0);
        fn_7F115B94(acts, 0, acts->mMotion, 0, ALL_BONES, 60);
    }
    if (time == 4) {
        acts->mFace->mGunAction.mFlags = 1;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    }
}

/* WatcherActs.mObey for all this. */
static s32 Obey(WatcherActs* acts) {
    s32 orders = acts->mOrders;
    s32 motion;

    if (orders == 0) {
        return 0;
    }
    switch (orders) {
    case kOrderStand:
        fn_7F1159D8(acts, fn_7F127290, fn_7F1261DC(acts), orders);
        break;
    case kOrderGoggles:
        fn_7F1159D8(acts, fn_7F127E14, 21, orders);
        break;
    case kOrderTurn:
        acts->xfd8_ = orders;
        fn_7F11599C(acts, fn_7F127094);
        break;
    case kOrder4:
        fn_7F1159D8(acts, fn_7F128A98, 108, orders);
        break;
    case kOrderLook:
        fn_7F1159D8(acts, ActLook, kMotionBend, orders);
        break;
    case kOrderKick:
        fn_7F1159D8(acts, ActKick, kMotionKick, orders);
        break;
    case kOrderLift:
        fn_7F1159D8(acts, ActLift, kMotionLift, orders);
        break;
    case kOrderAim:
        motion = fn_7F126274(acts);
        fn_7F1159D8(acts, fn_7F1281BC, motion, acts->mOrders);
        break;
    case kOrderShoot:
        motion = fn_7F126274(acts);
        fn_7F1159D8(acts, ActShoot, motion, acts->mOrders);
        break;
    case kOrderReload:
        motion = fn_7F1262AC(acts);
        fn_7F1159D8(acts, ActReload, motion, acts->mOrders);
        break;
    case 11:
    case 12:
        break;
    case kOrderShootFast:
        fn_7F1159D8(acts, ActShootFast, 263, orders);
        break;
    }
    return 1;
}

/* Snake stands higher or lower, in another zone. */
static s32 SnakeIsAbove(WatcherWork* work) {
    f32 height;

    if (fn_7F12D06C(&gSnakePosition, lbl_80580B20)) {
        return 0;
    }
    height = work->mControl->mGround - gSnakeControl->mGround;
    height = height >= 0.0f ? height : -height;
    if (height < 900.0f) {
        return 0;
    }
    return 1;
}

/* fn_7F129460 */
static s32 CanLift(WatcherActs* acts) {
    if ((acts->mTraits & 2) && !(acts->mTraits & 0x20000) && !(acts->mTraits & 0x20)) {
        return 1;
    }
    return 0;
}

/* Another guard is about it already. */
static s32 OtherIsThere(WatcherWork* work) {
    s32 distance;

    return fn_7F16F65C(work, 0x100, &distance) != NULL;
}

static void Notice(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8004);
        if (work->x330_ & 0x400) {
            fn_7F16D090((rand() & 1) + 0x74F, work);
        } else {
            fn_7F16D01C(0x140, work);
        }
    }
    if (work->mActs->xf4c_ != 0) {
        if ((work->x32c_ & 0x20) && work->mActs->mFace->mGoggles == 1) {
            work->x30c_ = kStepGoggles;
        } else {
            work->x30c_ = kStepStand;
        }
        work->x314_ = 0;
        return;
    }
    work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->x38_.mAt);
    work->mActs->mOrders = kOrderTurn;
    work->x314_++;
}

static void Stand(WatcherWork* work) {
    if (work->x314_ > 60) {
        if (CanLift(work->mActs)) {
            work->x30c_ = kStepAim;
            work->x28c_ = 0;
        } else {
            fn_7F12D9E0(&work->x38_, &work->mSquad->mAt, work->mSquad->mMap);
            work->mActs->mAimAt = lbl_80580A90;
            work->x30c_ = kStepGo;
        }
        work->x314_ = 0;
        return;
    }
    STAND_ALERT(work);
    work->x314_++;
}

static void Sign(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrder4;
    }
    if (work->x314_ == 20) {
        fn_7F16D01C(0x160, work);
    }
    if (work->mActs->xf4c_ != 0) {
        if ((work->x32c_ & 0x20) && work->mActs->mFace->mGoggles == 1) {
            work->x30c_ = kStepGoggles;
        } else {
            work->x30c_ = kStepStand;
        }
        work->x314_ = 0;
        return;
    }
    work->x314_++;
}

static void PutGoggles(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderGoggles;
    }
    if (work->mActs->xf4c_ != 0) {
        STEP(work, kStepGo);
        return;
    }
    work->x314_++;
}

/* To the box, */
static void Go(WatcherWork* work) {
    s32 way;

    if (gState->x13e_ == 2) {
        work->x334_ |= 0x400;
    }
    if (fn_7F12D3A0(&work->mControl->mPosition, &work->x38_.mAt, 1755)) {
        STEP(work, kStepArrive);
        return;
    }
    way = fn_7F12D240(work->mState, &work->x38_, work->mControl, work->x314_);
    if (way < -1) {
        STEP(work, kStepArrive);
        return;
    }
    if (way < 0) {
        STEP(work, kStepGoNear);
        return;
    }
    work->mActs->mWantedYaw = work->x38_.x10_;
    work->x314_++;
}

/* and straight, in its zone. */
static void GoNear(WatcherWork* work) {
    if (gState->x13e_ == 2) {
        work->x334_ |= 0x400;
    }
    if (fn_7F12D2EC(&work->x38_, &work->mControl->mPosition, 1755) < 0) {
        STEP(work, kStepArrive);
        return;
    }
    work->mActs->mWantedYaw = work->x38_.x10_;
    work->x314_++;
}

/* What he does with it. */
static void Arrive(WatcherWork* work) {
    LOOK_ROUND(work);
    if (work->x314_ == 0) {
        work->mActs->mWantedYaw = work->x184_;
    }
    if (work->x314_ > 30) {
        if (fn_7F12D0BC(lbl_80580B20) && work->x18a_ == 3) {
            work->x30c_ = kStepAim;
            work->x28c_ = 0;
        } else if (SnakeIsAbove(work)) {
            work->x30c_ = kStepAim;
            work->x28c_ = 0;
        } else if (work->mNoticed & 0x20000) {
            work->mActs->mWantedYaw = work->x184_;
            work->x30c_ = kStepWatch;
        } else if (work->mSnakeDistance > 2455 || work->x18a_ != 3) {
            work->x30c_ = kStepLost;
        } else {
            work->mActs->mWantedYaw = work->x184_;
            work->x30c_ = kStepWatch;
        }
        work->x314_ = 0;
        return;
    }
    STAND_ALERT(work);
    work->x314_++;
}

static void Watch(WatcherWork* work) {
    LOOK_ROUND(work);
    if (work->x314_ == 120) {
        fn_7F12A928(work->mActs, 12, 0x8005);
    }
    if (work->x314_ > 150) {
        if (OtherIsThere(work)) {
            work->x30c_ = kStepLeave;
        } else {
            work->x30c_ = kStepKick;
        }
        work->x314_ = 0;
        return;
    }
    STAND_ALERT(work);
    work->x314_++;
}

static void Kick(WatcherWork* work) {
    work->x320_ |= 0x100;
    work->mActs->mOrders = kOrderKick;
    if (work->x314_ > 0 && work->mActs->xf4c_ != 0) {
        if (CanLift(work->mActs)) {
            work->x30c_ = kStepLift;
        } else {
            work->x30c_ = kStepLook;
        }
        work->x314_ = 0;
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void Look(WatcherWork* work) {
    work->x320_ |= 0x100;
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderLook;
    }
    if (work->mActs->xf4c_ != 0) {
        STEP(work, kStepLift);
        return;
    }
    work->x314_++;
}

static void Lift(WatcherWork* work) {
    work->x320_ |= 0x100;
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderLift;
    }
    if (work->mActs->xf4c_ != 0) {
        STEP(work, kStepLifted);
        return;
    }
    work->x314_++;
}

static void Lifted(WatcherWork* work) {
    if (work->x314_ == 30) {
        work->x254_ &= ~0x10;
        STEP(work, kStepDone);
        return;
    }
    STAND_ALERT(work);
    work->x314_++;
}

static void Lost(WatcherWork* work) {
    work->mActs->mOrders = kOrderStand;
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8005);
    }
    if (work->x314_ == 150) {
        work->x254_ &= ~0x10;
        STEP(work, kStepDone);
        return;
    }
    work->x314_++;
}

/* Every fourth frame a shot, until the magazine is empty. */
static void Shoot(WatcherWork* work) {
    if (work->mActs->mTraits & 0x10) {
        if (work->x28c_ >= 1) {
            STEP(work, kStepReload);
            return;
        }
    } else if (work->x28c_ >= work->mShots) {
        STEP(work, kStepReload);
        return;
    }
    if (work->x314_ % 4 == 0 && !(work->x330_ & 0x400)) {
        work->mActs->mOrders = work->mActs->mTraits & 0x10 ? kOrderShootFast : kOrderShoot;
        work->x28c_++;
    } else {
        work->mActs->mOrders = kOrderAim;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void Reload(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->x28c_ = 0;
        work->mActs->mOrders = kOrderReload;
    }
    if (work->mActs->xf4c_ != 0) {
        STEP(work, kStepShot);
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void Aim(WatcherWork* work) {
    work->mActs->mOrders = kOrderAim;
    if (work->x314_ > 6) {
        work->x30c_ = kStepShoot;
        work->x28c_ = 0;
        work->x314_ = 0;
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void Shot(WatcherWork* work) {
    LOOK_ROUND(work);
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8005);
    }
    if (work->x314_ > 180) {
        work->x254_ &= ~0x10;
        STEP(work, kStepDone);
        return;
    }
    STAND_ALERT(work);
    work->x314_++;
}

static void NoticeSign(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8004);
    }
    if (work->mActs->xf4c_ != 0) {
        STEP(work, kStepSign);
        return;
    }
    work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->x38_.mAt);
    work->mActs->mOrders = kOrderTurn;
    work->x314_++;
}

static void WatchQuietly(WatcherWork* work) {
    LOOK_ROUND(work);
    if (work->x314_ > 150) {
        if (OtherIsThere(work)) {
            work->x30c_ = kStepLeave;
        } else {
            work->x30c_ = kStepKick;
        }
        work->x314_ = 0;
        return;
    }
    STAND_ALERT(work);
    work->x314_++;
}

static void Leave(WatcherWork* work) {
    if (work->x314_ > 300) {
        work->x254_ &= ~0x10;
        STEP(work, kStepDone);
        return;
    }
    work->x314_++;
}

/* What ends a step early: another guard is at it, */
static void LookForOther(WatcherWork* work) {
    if (OtherIsThere(work)) {
        STEP(work, kStepLeave);
    }
}

/* Snake is away or has come out (0x4000: he is in the box, a guess). */
static void LookForBox(WatcherWork* work) {
    if (work->mSnakeDistance > 2455 || !(gSnakeStatus & 0x4000)) {
        STEP(work, kStepLost);
        return;
    }
    if (gSnakeStatus & 0x4000000000000000LL) {
        STEP(work, kStepLost);
    }
}

/* The same until he has it. */
static void LookForBoxFirst(WatcherWork* work) {
    if (work->x314_ > 130) {
        return;
    }
    if (work->mSnakeDistance > 2455 || !(gSnakeStatus & 0x4000)) {
        STEP(work, kStepLost);
        return;
    }
    if (gSnakeStatus & 0x4000000000000000LL) {
        STEP(work, kStepLost);
    }
}

void fn_7F138248(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepNotice:
        Notice(work);
        break;
    case kStepStand:
        Stand(work);
        break;
    case kStepSign:
        Sign(work);
        break;
    case kStepGoggles:
        PutGoggles(work);
        break;
    case kStepGo:
        Go(work);
        LookForOther(work);
        break;
    case kStepGoNear:
        GoNear(work);
        LookForOther(work);
        break;
    case kStepArrive:
        Arrive(work);
        LookForOther(work);
        break;
    case kStepWatch:
        Watch(work);
        LookForBox(work);
        break;
    case kStepKick:
        Kick(work);
        LookForBox(work);
        break;
    case kStepLook:
        Look(work);
        LookForBox(work);
        break;
    case kStepLift:
        Lift(work);
        LookForBoxFirst(work);
        break;
    case kStepLifted:
        Lifted(work);
        break;
    case kStepLost:
        Lost(work);
        break;
    case kStepAim:
        Aim(work);
        break;
    case kStepShoot:
        Shoot(work);
        break;
    case kStepReload:
        Reload(work);
        break;
    case kStepShot:
        Shot(work);
        break;
    case kStepNoticeSign:
        NoticeSign(work);
        break;
    case kStepWatchQuietly:
        WatchQuietly(work);
        break;
    case kStepLeave:
        Leave(work);
        break;
    case kStepDone:
        WatcherStepDone(work);
        break;
    }
    if (work->x30c_ != kStepNotice && (work->mNoticed & 0x20010) && (gSnakeStatus & 0x80000000000LL)) {
        work->mAlarm = 2;
    }
}

void fn_7F1383C8(WatcherWork* work) {
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    fn_7F1292D0(work);
    work->x254_ |= 0x10;
    fn_7F12D9E0(&work->x38_, &work->mSquad->mAt, work->mSquad->mMap);
    work->x30c_ = kStepNotice;
    work->x318_ = 0;
    work->x314_ = 0;
    work->mActs->mAimAt = lbl_80580A90;
    work->mActs->xf4e_ = gState->x13e_ == 2 ? kGoesAiming : kGoesWalking;
    work->mLookColor = 3;
    fn_7F16E450(&gSnakePosition);
    fn_7F16DD8C(work);
}

/* The same, but he calls the others first (a guess). */
void fn_7F1384C0(WatcherWork* work) {
    fn_7F1383C8(work);
    work->x30c_ = kStepNoticeSign;
}

/* The same when he stands at it already. */
void fn_7F1384F4(WatcherWork* work) {
    fn_7F1383C8(work);
    if (OtherIsThere(work)) {
        work->x30c_ = kStepLeave;
    } else {
        work->x30c_ = kStepKick;
    }
}
