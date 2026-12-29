#include "Game/Storm.h"

#include "Engine/Math.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Transform.h"
#include "Game/Cartridges.h"
#include "Game/Effects.h"
#include "Game/StormActs.h"
#include "Game/Status.h"

/* What the guards who hunt Snake as one group (Game/Storm.c) do for each of their orders: WatcherActs.mFunc, set by mObey. Each act begins
 * its motion in its first frame and lets mCheck (he was hit) and mObey (other orders) break it off. The first half is for one who stands,
 * StormObeyLow is for the kind that has motions of its own (0xEF to 0x101). What the motions show is mostly unknown, so the names of the
 * acts are guesses. */

enum {                              /* bones, for a motion */
    kAllBones = 0xFFFFFF,
    kArmBones = 0x1FFE
};

enum {                              /* WatcherActs.mTraits: kinds of guards that move in their own way */
    kTraitA = 0x8,
    kTraitB = 0x10,
    kTraitC = 0x4000,
    kTraitWaits = 0x100             /* a guess */
};

enum {                              /* WatcherActs.mOrders */
    kOrderAdvance = 13,             /* a guess, as the next */
    kOrderLowAdvance = 34
};

enum {                              /* frames in which one motion goes over into the next */
    kBlendFast = 40,
    kBlendSlow = 60
};

enum { kMotionAim = 0x3F, kMotionAimB = 0x108, kMotionLow = 0xF0 };

#define MOTION_ENDED(acts) ((acts)->mBody->mMotion->mLayers->mFlags & 5)

static void BoxStanding(WatcherActs* acts) {
    if (acts->mOrders == kOrderAdvance) {
        fn_7F12AB7C(&acts->mTarget, 1);
    } else {
        fn_7F12AB7C(&acts->mTarget, 0);
    }
}

static void BoxLow(WatcherActs* acts) {
    if (acts->mOrders == kOrderAdvance || acts->mOrders == kOrderLowAdvance) {
        fn_7F12AB7C(&acts->mTarget, 4);
    } else {
        fn_7F12AB7C(&acts->mTarget, 3);
    }
}

/* A second motion for the arms, held where it is. */
static void ArmsBegin(WatcherActs* acts) {
    fn_7F115B94(acts, 1, 0xF4, 0, kArmBones, kBlendFast);
    acts->mBody->mMotion->mLayers[1].mFlags |= 0x80000000;
}

static void ArmsRelease(WatcherActs* acts, s32 layer) {
    acts->mBody->mMotion->mLayers[layer].mFlags &= ~0x80000000;
}

static void ActAim(WatcherActs* acts, s32 time) {
    if ((fn_7F16E37C() & 1) && !(gSnakeStatus & 0x4000000000000000LL)) {
        fn_7F115CE4(acts, 0x101);
    } else {
        fn_7F115CE4(acts, 1);
    }
    if (acts->mTraits & kTraitWaits) {
        fn_7F115CE4(acts, 0x80000000000000LL);
    }
    if (acts->mCheck(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if (time == 0) {
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendSlow);
        BoxStanding(acts);
        ArmsRelease(acts, 1);
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
    }
}

static void ActAimStill(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, kBlendFast, 3);
    }
    if (acts->mCheck(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (!acts->mObey(acts)) {
            fn_7F11599C(acts, fn_7F1263C4);
        }
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* A shot in every frame; one of eight is of another kind. */
static void ActShoot(WatcherActs* acts, s32 time) {
    if ((fn_7F16E37C() & 1) && !(gSnakeStatus & 0x4000000000000000LL)) {
        fn_7F115CE4(acts, 0x8000101);
    } else {
        fn_7F115CE4(acts, 0x8000001);
    }
    if (acts->mCheck(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if ((Random() >> 8 & 7) == 0) {
        if (!(acts->mTraits & 0x80000000)) {
            fn_7F12BB10(acts, 2, NULL);
        }
    } else {
        fn_7F12BB10(acts, 0, NULL);
    }
    acts->mFace->xdc_[0]++;
    if (time == 0) {
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendFast);
        BoxStanding(acts);
        ArmsRelease(acts, 1);
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
}

static void ActLow(WatcherActs* acts, s32 time) {
    if ((fn_7F16E37C() & 1) && !(gSnakeStatus & 0x4000000000000000LL)) {
        fn_7F115CE4(acts, 0x101);
    } else {
        fn_7F115CE4(acts, 1);
    }
    if (acts->mCheck(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (time == 0) {
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendFast);
        BoxLow(acts);
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
}

static void ActLowShoot(WatcherActs* acts, s32 time) {
    if ((fn_7F16E37C() & 1) && !(gSnakeStatus & 0x4000000000000000LL)) {
        fn_7F115CE4(acts, 0x8000101);
    } else {
        fn_7F115CE4(acts, 0x8000001);
    }
    if (acts->mCheck(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if ((Random() >> 8 & 7) == 0) {
        fn_7F12BB10(acts, 2, NULL);
    } else {
        fn_7F12BB10(acts, 0, NULL);
    }
    acts->mFace->xdc_[0]++;
    if (time == 0) {
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendFast);
        BoxLow(acts);
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
}

static void ActAdvance(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x4000000100LL);
    if (acts->mCheck(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if (time == 0) {
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendSlow);
        fn_7F12AB7C(&acts->mTarget, 1);
        ArmsRelease(acts, 1);
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
    }
}

static void ActAdvanceShoot(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x4008000100LL);
    if (acts->mCheck(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if ((Random() >> 8 & 1) == 0) {
        fn_7F12BB10(acts, 2, NULL);
    } else {
        fn_7F12BB10(acts, 0, NULL);
    }
    acts->mFace->xdc_[0]++;
    if (time == 0) {
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendFast);
        fn_7F12AB7C(&acts->mTarget, 1);
        ArmsRelease(acts, 1);
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
    }
}

static void ActLowAdvance(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x4000000100LL);
    if (acts->mCheck(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if (time == 0) {
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendFast);
        BoxLow(acts);
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
    }
}

static void ActAimWait(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (acts->mTraits & kTraitWaits) {
        fn_7F115CE4(acts, 0x80000000000000LL);
    }
    if (acts->mCheck(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if (time == 0) {
        BoxStanding(acts);
        if (!(acts->mTraits & kTraitWaits)) {
            fn_7F115B94(acts, 0, 0x164, 0, kAllBones, kBlendSlow);
        } else {
            fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendSlow);
        }
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
    }
}

static void ActLowAdvanceShoot(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x4008000000LL);
    if (acts->mCheck(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    fn_7F12BB10(acts, 0, NULL);
    acts->mFace->xdc_[0]++;
    if (time == 0) {
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendFast);
        BoxLow(acts);
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
    }
}

/* A blow; its moment depends on the motion. */
static void ActBlow(WatcherActs* acts, s32 time) {
    s32 frame = 12;

    fn_7F115CE4(acts, 1);
    if (acts->mCheck(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (time == 0) {
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendFast);
        fn_7F12AB7C(&acts->mTarget, 0);
        ArmsRelease(acts, 1);
    }
    switch (acts->mMotion) {
    case 0x55:
    case 0x56:
    case 0x57:
    case 0x157:
        frame = 6;
        break;
    case 0x58:
    case 0x59:
        if (time >= 0 && time < 49) {
            fn_7F115CE4(acts, 0x80001);
        }
        frame = 6;
        break;
    }
    if (time == frame) {
        fn_7F12ABAC(acts, acts->mMotion);
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        if (acts->mTraits & kTraitB) {
            acts->mMotion = kMotionAimB;
        } else {
            acts->mMotion = kMotionAim;
        }
        fn_7F11599C(acts, ActAim);
        return;
    }
    acts->mControl->mStep = lbl_7F493220;
}

static Vec4 sPushSize = {750.0f, 750.0f, 750.0f, 0.0f};

static void ActLowPush(WatcherActs* acts, s32 time) {
    if (acts->mCheck(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if (acts->mWantedYaw < 0) {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (time == 0) {
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendFast);
        fn_7F12AB7C(&acts->mTarget, 0);
        ArmsRelease(acts, 1);
    }
    if (time == 18) {
        fn_7F132C28(acts, 0x200000000LL, 15, &sPushSize);
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        acts->mMotion = kMotionLow;
        fn_7F11599C(acts, ActLow);
        return;
    }
    acts->mControl->mStep = lbl_7F493220;
}

static void ActLowBlow(WatcherActs* acts, s32 time) {
    if (acts->mCheck(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if (acts->mWantedYaw < 0) {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (time == 0) {
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendFast);
        fn_7F12AB7C(&acts->mTarget, 0);
        ArmsRelease(acts, 1);
    }
    switch (acts->mMotion) {
    case 0xF7:
        if (time > 9 && time <= 18) {
            fn_7F12ABAC(acts, acts->mMotion);
        }
        break;
    case 0xFA:
        if (time > 7 && time <= 12) {
            fn_7F12ABAC(acts, acts->mMotion);
        }
        break;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        acts->mMotion = kMotionLow;
        fn_7F11599C(acts, ActLow);
        return;
    }
    acts->mControl->mStep = lbl_7F493220;
}

static void ActSmash(WatcherActs* acts, s32 time) {
    Vec4 size = {1000.0f, 1000.0f, 1000.0f, 0.0f};

    fn_7F115CE4(acts, 1);
    if (acts->mCheck(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if (acts->mWantedYaw < 0) {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (time == 0) {
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendFast);
        fn_7F12AB7C(&acts->mTarget, 0);
        ArmsRelease(acts, 1);
    }
    if (time == 30) {
        fn_7F132C28(acts, 0x1000000000000LL, 20, &size);
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & 1) {
        acts->mMotion = kMotionLow;
        if (acts->mTraits & kTraitA) {
            fn_7F11599C(acts, ActLow);
        } else {
            fn_7F11599C(acts, fn_7F1263C4);
        }
        return;
    }
    acts->mControl->mStep = lbl_7F493220;
}

/* Strikes the one of mBlowTarget. */
static void ActBlowOne(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (acts->mCheck(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (time == 0) {
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendFast);
        fn_7F12AB7C(&acts->mTarget, 0);
        ArmsRelease(acts, 1);
    }
    if (time == 22) {
        fn_7F12AEC8(acts, acts->mBlowTarget, 0);
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        if (acts->mTraits & kTraitB) {
            acts->mMotion = kMotionAimB;
        } else {
            acts->mMotion = kMotionAim;
        }
        fn_7F11599C(acts, ActAim);
    }
    acts->mControl->mStep = lbl_7F493220;
}

/* Shows a mark over his head. */
static void ActSign(WatcherActs* acts, s32 time) {
    if (time == 0) {
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendFast);
        fn_7F12A928(acts, 12, 0x8000);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        acts->mMotion = kMotionAim;
        fn_7F11599C(acts, fn_7F1263C4);
    }
    acts->mControl->mStep = lbl_7F493220;
}

static void ActLowSign(WatcherActs* acts, s32 time) {
    if (time == 0) {
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendFast);
        fn_7F12A928(acts, 12, 0x8000);
        ArmsBegin(acts);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        acts->mMotion = kMotionLow;
        fn_7F11599C(acts, fn_7F1263C4);
    }
    acts->mControl->mStep = lbl_7F493220;
}

static void ActSignShort(WatcherActs* acts, s32 time) {
    if (time == 0) {
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendFast);
        fn_7F12A928(acts, 12, 0x8000);
        fn_7F12AB7C(&acts->mTarget, 7);
    }
    if (acts->mCheck(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if (MOTION_ENDED(acts) || time > 15) {
        acts->xf4c_ = 1;
    }
    acts->mControl->mStep = lbl_7F493220;
}

static void ActOnce(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x101);
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (time == 0) {
        fn_7F12AB7C(&acts->mTarget, 0);
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendFast);
        ArmsRelease(acts, 1);
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        acts->mMotion = kMotionAim;
        fn_7F11599C(acts, fn_7F1263C4);
    }
}

static void ActJump(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x4000000000LL);
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (time == 0) {
        fn_7F12AB7C(&acts->mTarget, 7);
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendSlow);
        ArmsRelease(acts, 1);
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
    }
}

static void ActLowOnce(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x101);
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (time == 0) {
        fn_7F12AB7C(&acts->mTarget, 3);
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendSlow);
        ArmsBegin(acts);
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    }
}

static void ActWalk(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x40003);
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        acts->mObey(acts);
    }
    switch (acts->xf4e_) {
    case 0:
        acts->mSlow = 0.8f;
        break;
    case 1:
        break;
    case 7:
        break;
    case 9:
        acts->mSlow = 1.2f;
        break;
    }
    if (time == 0) {
        fn_7F12AB7C(&acts->mTarget, 0);
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendSlow);
    }
}

static void ActLowWalk(WatcherActs* acts, s32 time) {
    f32 speed;

    fn_7F115CE4(acts, 0x40003);
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (time == 0) {
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendSlow);
        fn_7F12AB7C(&acts->mTarget, 3);
        ArmsBegin(acts);
    }
    if (acts->mOrders != acts->xfd8_) {
        acts->mObey(acts);
    }
    switch (acts->xf4e_) {
    case 0:
        speed = -20.0f;
        break;
    case 7:
        speed = -15.0f;
        break;
    case 9:
        speed = 0.0f;
        break;
    default:
        speed = 0.0f;
        break;
    }
    acts->mControl->mStep.x = speed * fn_7F174330(acts->mWantedYaw);
    acts->mControl->mStep.z = speed * fn_7F17438C(acts->mWantedYaw);
}

static void ActLowOnceMore(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (time == 0) {
        fn_7F12AB7C(&acts->mTarget, 0);
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendSlow);
        ArmsRelease(acts, 1);
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    }
}

/* Changes the magazine: WatcherFace says where the old and the new one are. */
static void ActLoad(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x4000000100LL);
    if (acts->mCheck(acts)) {
        acts->mFace->xa8_ = 1;
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (time == 0) {
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendSlow);
        fn_7F12AB7C(&acts->mTarget, 1);
        ArmsRelease(acts, 1);
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        if (!(acts->mTraits & kTraitB)) {
            acts->mFace->xa8_ = 1;
        }
        return;
    }
    if (acts->mTraits & kTraitB) {
        if (time == 6) {
            acts->mFace->xda_ = 1;
        }
        if (time == 21) {
            Matrix* hand = &acts->mBody->mObject->mParts[6].mMatrix;
            Vec4 by;

            by.x = 0.0f;
            by.y = -5.0f;
            by.z = 0.0f;
            by.w = 1.0f;
            TransformSet(hand);
            TransformMove(&by);
            TransformGet2(hand);
            fn_7F270768(hand, acts->mBody, &acts->mControl->mPosition);
        }
        if (time == 44) {
            acts->mFace->xa8_ = 2;
        }
        if (time == 79) {
            acts->mFace->xa8_ = 1;
        }
        if (time == 101) {
            acts->mFace->xda_ = 2;
        }
        if (time == 119) {
            acts->mFace->xda_ = 0;
        }
    } else {
        if (time == 19) {
            acts->mFace->xa8_ = 4;
        }
        if (time == 66) {
            acts->mFace->xa8_ = 2;
        }
        if (time == 101) {
            acts->mFace->xa8_ = 1;
        }
    }
    if (MOTION_ENDED(acts)) {
        acts->mFace->xa8_ = 1;
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    }
}

/* Keeps close to the walls. */
static void ActKeep(WatcherActs* acts, s32 time) {
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    acts->mControl->x42_ = 100;
    acts->mControl->x40_ = 110;
    if (time == 0) {
        fn_7F12AB7C(&acts->mTarget, 0);
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendFast);
        ArmsRelease(acts, 1);
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
}

static void ActDropMagazine(WatcherActs* acts, s32 time) {
    if (acts->mCheck(acts)) {
        acts->mFace->mHasMagazine = 0;
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F12AB7C(&acts->mTarget, 0);
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, kBlendSlow);
        ArmsRelease(acts, 1);
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        acts->mFace->mHasMagazine = 0;
        return;
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        acts->mFace->mHasMagazine = 0;
        fn_7F11599C(acts, fn_7F1263C4);
    }
}

s32 StormObey(WatcherActs* acts) {
    switch (acts->mOrders) {
    case 2:
        if (acts->mTraits & kTraitB) {
            acts->mMotion = 0x3F;
        } else if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x161;
        } else {
            acts->mMotion = 0x3F;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActAim);
        return 1;
    case 73:
        if (acts->mTraits & kTraitB) {
            acts->mMotion = 0x3F;
        } else if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x161;
        } else {
            acts->mMotion = 0x3F;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActAimStill);
        return 1;
    case 74:
        acts->mMotion = 0xC1;
        acts->xfd8_ = acts->mOrders;
        fn_7F12AB7C(&acts->mTarget, 0);
        fn_7F11599C(acts, fn_7F12801C);
        return 1;
    case 72:
        if (acts->mTraits & kTraitB) {
            acts->mMotion = 0x3F;
        } else if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x161;
        } else {
            acts->mMotion = 0x3F;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActAimWait);
        return 1;
    case 3:
        if (acts->mTraits & kTraitB) {
            acts->mMotion = 0x162;
            acts->xfd8_ = acts->mOrders;
            fn_7F11599C(acts, fn_7F37C39C);
        } else {
            if (acts->mTraits & kTraitC) {
                acts->mMotion = 0x161;
            } else {
                acts->mMotion = 0x3F;
            }
            acts->xfd8_ = acts->mOrders;
            fn_7F11599C(acts, ActShoot);
        }
        return 1;
    case 55:
        acts->mMotion = 0x108;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActAim);
        return 1;
    case 56:
        acts->mMotion = 0x107;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActOnce);
        return 1;
    case 13:
        if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x158;
        } else {
            acts->mMotion = 0x46;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActAdvance);
        return 1;
    case 14:
        if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x158;
        } else {
            acts->mMotion = 0x46;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActAdvanceShoot);
        return 1;
    case 18:
        acts->mMotion = 0x47;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActAim);
        return 1;
    case 59:
        if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x16C;
        } else {
            acts->mMotion = 0x5C;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActJump);
        return 1;
    case 4:
        acts->mMotion = 0x55;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActBlow);
        return 1;
    case 43:
        acts->mMotion = 0x59;
        acts->xfd8_ = acts->mOrders;
        fn_7F12AB7C(&acts->mTarget, 0);
        fn_7F11599C(acts, fn_7F1282B8);
        return 1;
    case 45:
        acts->mMotion = 0x57;
        acts->xfd8_ = acts->mOrders;
        fn_7F12AB7C(&acts->mTarget, 0);
        fn_7F11599C(acts, fn_7F1282B8);
        return 1;
    case 44:
        acts->mMotion = 0x58;
        acts->xfd8_ = acts->mOrders;
        fn_7F12AB7C(&acts->mTarget, 0);
        fn_7F11599C(acts, fn_7F1282B8);
        return 1;
    case 46:
        if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x157;
        } else {
            acts->mMotion = 0x56;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F1282B8);
        return 1;
    case 5:
        acts->mMotion = 0x4F;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActOnce);
        return 1;
    case 6:
        if (acts->mTraits & kTraitB) {
            acts->mMotion = 0x3F;
        } else if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x159;
        } else {
            acts->mMotion = 0x40;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F37C70C);
        return 1;
    case 7:
        if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x15A;
        } else {
            acts->mMotion = 0x41;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActLoad);
        return 1;
    case 8:
        acts->mMotion = 0x44;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActOnce);
        return 1;
    case 9:
        acts->mMotion = 0x45;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActOnce);
        return 1;
    case 10:
        if (acts->mTraits & kTraitB) {
            acts->mMotion = 0x3E;
        } else if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x15F;
        } else {
            acts->mMotion = 0x3E;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F37B5FC);
        return 1;
    case 19:
        acts->mMotion = fn_7F126314(acts);
        acts->xfd8_ = acts->mOrders;
        fn_7F12AB7C(&acts->mTarget, 0);
        fn_7F11599C(acts, ActSign);
        return 1;
    case 20:
        acts->mMotion = 0x98;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActSignShort);
        return 1;
    case 21:
        acts->mMotion = 0x48;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F37C5E8);
        return 1;
    case 22:
        acts->mMotion = 0x49;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F37C5E8);
        return 1;
    case 23:
        acts->mMotion = 0x4A;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActOnce);
        return 1;
    case 24:
        acts->mMotion = 0x4B;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActOnce);
        return 1;
    case 25:
        acts->mMotion = 2;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActWalk);
        return 1;
    case 31:
        acts->mMotion = 0x4C;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActKeep);
        return 1;
    case 35:
        acts->mMotion = 0xEF;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActDropMagazine);
        return 1;
    case 39:
        acts->mMotion = 0x4E;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F1282B8);
        return 1;
    case 76:
        acts->mMotion = 0x4E;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActSmash);
        return 1;
    case 40:
        acts->mMotion = 0x5B;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActBlowOne);
        return 1;
    case 15:
        if (acts->mTraits & kTraitB) {
            acts->mMotion = 0x5C;
            acts->xfd8_ = acts->mOrders;
            fn_7F11599C(acts, ActJump);
        } else {
            acts->mMotion = 0x52;
            acts->xfd8_ = acts->mOrders;
            fn_7F11599C(acts, fn_7F37CB40);
        }
        return 1;
    case 16:
        if (acts->mTraits & kTraitB) {
            acts->mMotion = 0x3F;
            acts->xfd8_ = acts->mOrders;
            fn_7F11599C(acts, ActAim);
        } else {
            acts->mMotion = 0x50;
            acts->xfd8_ = acts->mOrders;
            fn_7F11599C(acts, fn_7F37BA74);
        }
        return 1;
    case 17:
        acts->mMotion = 0x53;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F37BED8);
        return 1;
    case 41:
        acts->mMotion = 0x15;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F127E14);
        return 1;
    case 49:
        if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x175;
        } else {
            acts->mMotion = 0x10B;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActOnce);
        return 1;
    case 50:
        if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x173;
        } else {
            acts->mMotion = 0x110;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActOnce);
        return 1;
    case 51:
        if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x174;
        } else {
            acts->mMotion = 0x10C;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActOnce);
        return 1;
    case 52:
        if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x172;
        } else {
            acts->mMotion = 0x113;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActOnce);
        return 1;
    case 53:
        if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x170;
        } else {
            acts->mMotion = 0x115;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActOnce);
        return 1;
    case 54:
        if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x171;
        } else {
            acts->mMotion = 0x114;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActOnce);
        return 1;
    case 57:
        acts->mMotion = 0x6C;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActOnce);
        return 1;
    case 58:
        acts->mMotion = 0x6D;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F127434);
        return 1;
    case 32:
        if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x15B;
        } else {
            acts->mMotion = 0x4D;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActOnce);
        return 1;
    case 69:
        acts->mMotion = 0x162;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F37C1BC);
        return 1;
    case 70:
        if (acts->mTraits & kTraitB) {
            acts->mMotion = 0x3F;
        } else if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x161;
        } else {
            acts->mMotion = 0x3F;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F127290);
        return 1;
    case 75:
        acts->mMotion = fn_7F126314(acts);
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F37C9FC);
        return 1;
    }
    return 0;
}

s32 StormObeyLow(WatcherActs* acts) {
    switch (acts->mOrders) {
    case 33:
        acts->mMotion = 0xF5;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActLow);
        return 1;
    case 72:
        acts->mMotion = 0xF5;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActLow);
        return 1;
    case 2:
        acts->mMotion = 0xF0;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActLow);
        return 1;
    case 37:
        acts->mMotion = 0xF8;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActLow);
        return 1;
    case 73:
        acts->mMotion = 0xF0;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActAimStill);
        return 1;
    case 74:
        acts->mMotion = 0xC1;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F12801C);
        return 1;
    case 3:
        acts->mMotion = 0xF0;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActLowShoot);
        return 1;
    case 38:
        acts->mMotion = 0xF8;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActLowShoot);
        return 1;
    case 34:
        acts->mMotion = 0xF6;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActLowAdvance);
        return 1;
    case 13:
        acts->mMotion = 0xF1;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActLowAdvance);
        return 1;
    case 14:
        acts->mMotion = 0xF1;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActLowAdvanceShoot);
        return 1;
    case 18:
        acts->mMotion = 0xF1;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActLow);
        return 1;
    case 59:
        acts->mMotion = 0x163;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActJump);
        return 1;
    case 4:
        acts->mMotion = 0xF7;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActLowBlow);
        return 1;
    case 36:
        acts->mMotion = 0xFA;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActLowBlow);
        return 1;
    case 42:
        acts->mMotion = 0xF7;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActLowPush);
        return 1;
    case 5:
        acts->mMotion = 0xF9;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActOnce);
        return 1;
    case 6:
        acts->mMotion = 0xFC;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActLowOnceMore);
        return 1;
    case 7:
        acts->mMotion = 0xFC;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActLowOnceMore);
        return 1;
    case 8:
        acts->mMotion = 0x44;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActLowOnce);
        return 1;
    case 9:
        acts->mMotion = 0x45;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActLowOnce);
        return 1;
    case 10:
        acts->mMotion = 0xF3;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F37B5FC);
        return 1;
    case 32:
        acts->mMotion = 0x101;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActOnce);
        return 1;
    case 19:
        acts->mMotion = fn_7F126314(acts);
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActLowSign);
        return 1;
    case 20:
        acts->mMotion = 0x98;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActSignShort);
        return 1;
    case 23:
        acts->mMotion = 0x4A;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActLowOnce);
        return 1;
    case 24:
        acts->mMotion = 0x4B;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActLowOnce);
        return 1;
    case 25:
        acts->mMotion = 2;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActLowWalk);
        return 1;
    case 35:
        acts->mMotion = 0xEF;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActDropMagazine);
        return 1;
    case 39:
        acts->mMotion = 0xFB;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F1282B8);
        return 1;
    case 76:
        acts->mMotion = 0xFB;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActSmash);
        return 1;
    case 40:
        acts->mMotion = 0xFB;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActBlowOne);
        return 1;
    case 16:
        acts->mMotion = 0x156;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F37BA74);
        return 1;
    case 15:
        acts->mMotion = 0x51;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F37CB40);
        return 1;
    case 41:
        acts->mMotion = 0x15;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F127E14);
        return 1;
    case 70:
        acts->mMotion = 0xF0;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F127290);
        return 1;
    case 75:
        acts->mMotion = fn_7F126314(acts);
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F37C9FC);
        return 1;
    }
    return 0;
}
