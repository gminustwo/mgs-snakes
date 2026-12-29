#include "Game/WatcherRaid.h"

#include "Engine/Math.h"
#include "Game/Effects.h"

/* What a guard does in a raid (Game/WatcherRaid.c): WatcherActs.mFunc for each order. Each begins its motion in its first frame, then lets
 * mCheck and mObey break it off; at the motion's end he goes back to standing. What the motions show is mostly unknown. */

enum {                              /* bones, for a motion */
    kAllBones = 0xFFFFFF,
    kUpperBones = 0x7FC
};

enum {                              /* WatcherActs.mTraits: kinds of guards that move in their own way */
    kTraitA = 0x8,
    kTraitC = 0x4000
};

enum {
    kBlendFrames = 40,              /* frames in which one motion goes over into the next */
    kThrows1 = 208,                 /* frames of ActThrow */
    kThrows2 = 216
};

#define MOTION_ENDED(acts) ((acts)->mBody->mMotion->mLayers->mFlags & 4)
#define MOTION_TURNS(acts) ((acts)->mBody->mMotion->mLayers->mFlags & 1)

/* These three show something while he stands (a guess): the last two with the motion of his kind of guard. */
static void ActCall(WatcherActs* acts, s32 time) {
    if (time == 0) {
        fn_7F115B94(acts, 0, 0x73, 0, kAllBones, kBlendFrames);
        fn_7F12A928(acts, 12, 0x8000);
    }
    if (acts->mOrders != acts->xfd8_) {
        if (acts->mObey(acts)) {
            return;
        }
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
    }
    if (MOTION_TURNS(acts)) {
        fn_7F11599C(acts, fn_7F1263C4);
    }
}

static void ActSign(WatcherActs* acts, s32 time) {
    if (time == 0) {
        fn_7F115B94(acts, 0, fn_7F126314(acts), 0, kAllBones, kBlendFrames);
        fn_7F12A928(acts, 12, 0x8000);
    }
    if (acts->mOrders != acts->xfd8_) {
        if (acts->mObey(acts)) {
            return;
        }
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
    }
    if (MOTION_TURNS(acts)) {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
    acts->mControl->mStep = lbl_7F493220;
}

static void ActLook(WatcherActs* acts, s32 time) {
    if (time == 0) {
        s32 motion = fn_7F126274(acts);

        fn_7F115B94(acts, 0, motion, 0, kAllBones, kBlendFrames);
    }
    if (acts->mOrders != acts->xfd8_) {
        if (acts->mObey(acts)) {
            return;
        }
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
    }
    if (MOTION_TURNS(acts)) {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
    acts->mControl->mStep = lbl_7F493220;
}

/* These have the motion mMotion. */
static void Act10(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, kBlendFrames, 3);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (acts->mObey(acts)) {
            return;
        }
    }
    fn_7F115CE4(acts, 0x10000000000LL);
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static void Act23(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, kBlendFrames, 3);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (acts->mObey(acts)) {
            return;
        }
    }
    fn_7F115CE4(acts, 0x10000000000LL);
    if (time > 90) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static void Act24(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (time > 40) {
        fn_7F115CE4(acts, 0x800000000000000LL);
    }
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, kBlendFrames, 3);
    }
    if (acts->mMotion == 0xE6) {
        if (time > 74 && time < 350) {
            fn_7F115CE4(acts, 0x80000);
        }
        if (time > 150 && time < 250) {
            fn_7F115D00(acts, 0x200);
        }
    } else if (time > 118 && time < 195) {
        fn_7F115D00(acts, 0x200);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (acts->mObey(acts)) {
            return;
        }
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static void Act26(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, kBlendFrames, 3);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (acts->mObey(acts)) {
            return;
        }
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static void Act11(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, kBlendFrames, 3);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (!acts->mObey(acts)) {
            fn_7F11599C(acts, fn_7F1263C4);
        }
        return;
    }
    if (time > 270) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* Stays in his place with a motion of the upper body, until he has other orders. */
static void ActStay(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x40000);
    acts->mBody->mFlags |= 1;
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        fn_7F115B94(acts, 0, 4, 0, kUpperBones, kBlendFrames);
    }
    if (acts->mCheck(acts)) {
        fn_7F110AA0(acts->mBody->mMotion, 1);
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (!acts->mObey(acts)) {
            fn_7F11599C(acts, fn_7F1263C4);
        }
        fn_7F110AA0(acts->mBody->mMotion, 1);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static void Act16(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, kBlendFrames, 3);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (acts->mObey(acts)) {
            return;
        }
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static void Act8(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, kBlendFrames, 3);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (acts->mObey(acts)) {
            return;
        }
    }
    if (time > 30) {
        fn_7F115CE4(acts, 0x10000000000000LL);
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* Throws two things to where he aims, the second one a bit to the side. */
static void ActThrow(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, kBlendFrames, 3);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (acts->mObey(acts)) {
            return;
        }
    }
    if (time == kThrows1) {
        Vec4 from;

        MatrixReadPlace(&acts->mBody->mObject->mParts[10].mMatrix, &from);
        fn_7F384AF4(&from, &acts->mAimAt, 1000.0f, 1, 120, 2);
    }
    if (time == kThrows2) {
        Vec4 from;
        Vec4 to;

        to.x = acts->mAimAt.x + 256.0f;
        to.y = acts->mAimAt.y;
        to.z = acts->mAimAt.z + 256.0f;
        MatrixReadPlace(&acts->mBody->mObject->mParts[10].mMatrix, &from);
        fn_7F384AF4(&from, &to, 1000.0f, 1, 120, 2);
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

s32 fn_7F14CF0C(WatcherActs* acts) {
    s32 orders = acts->mOrders;
    s32 motion;

    if (orders == 0) {
        return 0;
    }
    switch (orders) {
    case 1:
        fn_7F1159D8(acts, ActCall, 0x73, orders);
        break;
    case 2:
        fn_7F1159D8(acts, ActSign, fn_7F126314(acts), orders);
        break;
    case 3:
        motion = fn_7F126274(acts);
        fn_7F1159D8(acts, fn_7F127290, motion, acts->mOrders);
        break;
    case 4:
        fn_7F1159D8(acts, fn_7F127290, fn_7F1261DC(acts), orders);
        break;
    case 5:
        motion = fn_7F126274(acts);
        fn_7F1159D8(acts, ActLook, motion, acts->mOrders);
        break;
    case 6:
        fn_7F1159D8(acts, fn_7F127434, acts->mTraits & kTraitC ? 0x159 : 0x40, orders);
        break;
    case 7:
        motion = acts->mTraits & kTraitC ? 0x166 : 0x61;
        fn_7F1159D8(acts, fn_7F128A98, acts->mTraits & kTraitA ? 0xF0 : motion, orders);
        break;
    case 12:
        fn_7F1159D8(acts, fn_7F128A98, acts->mTraits & kTraitA ? 0xF0 : 0x6A, orders);
        break;
    case 13:
        fn_7F1159D8(acts, fn_7F128A98, acts->mTraits & kTraitA ? 0xF0 : 0x6B, orders);
        break;
    case 14:
        fn_7F1159D8(acts, fn_7F128A98, acts->mTraits & kTraitA ? 0xF0 : 0x6C, orders);
        break;
    case 8:
        if (acts->mTraits & kTraitA) {
            fn_7F1159D8(acts, Act8, 0x102, orders);
        } else if (acts->mTraits & kTraitC) {
            fn_7F1159D8(acts, Act8, 0x167, orders);
        } else {
            fn_7F1159D8(acts, Act8, 0x62, orders);
        }
        break;
    case 9:
        if (acts->mTraits & kTraitA) {
            fn_7F1159D8(acts, Act8, 0x103, orders);
        } else if (acts->mTraits & kTraitC) {
            fn_7F1159D8(acts, Act8, 0x168, orders);
        } else {
            fn_7F1159D8(acts, Act8, 0x63, orders);
        }
        break;
    case 10:
        if (acts->mTraits & kTraitA) {
            fn_7F1159D8(acts, Act10, 0x105, orders);
        } else if (acts->mTraits & kTraitC) {
            fn_7F1159D8(acts, Act10, 0x178, orders);
        } else {
            fn_7F1159D8(acts, Act10, 0x64, orders);
        }
        break;
    case 23:
        fn_7F1159D8(acts, Act23, 0x5C, orders);
        break;
    case 24:
        fn_7F1159D8(acts, Act24, 0xE6, orders);
        break;
    case 25:
        fn_7F1159D8(acts, Act24, 0xE7, orders);
        break;
    case 26:
        fn_7F1159D8(acts, Act26, 0xE5, orders);
        break;
    case 11:
        fn_7F1159D8(acts, Act11, fn_7F1261DC(acts), orders);
        break;
    case 15:
        fn_7F1159D8(acts, ActStay, fn_7F1261DC(acts), orders);
        break;
    case 16:
        fn_7F1159D8(acts, Act16, 0x6D, orders);
        break;
    case 17:
        fn_7F1159D8(acts, fn_7F126D0C, fn_7F126204(acts), orders);
        break;
    case 19:
        fn_7F1159D8(acts, fn_7F127518, 0x5F, orders);
        break;
    case 21:
        fn_7F1159D8(acts, fn_7F127290, 0x5D, orders);
        break;
    case 20:
        acts->mMotion = 25;
        acts->xfd8_ = acts->mOrders;
        acts->mTime = 600;
        return 0;
    case 22:
        fn_7F1159D8(acts, ActThrow, 0x53, orders);
        break;
    case 27:
        fn_7F1159D8(acts, fn_7F127290, fn_7F1261DC(acts), orders);
        break;
    case 28:
        fn_7F1159D8(acts, fn_7F127290, 0, orders);
        break;
    }
    return 1;
}
