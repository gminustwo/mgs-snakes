#include "Game/Watcher.h"

#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/MotionSounds.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Sdk/MTX.h"

/* How a guard moves when nobody hurts him: which motion he has for what he does, by his traits and his wounds, and the acts for standing,
 * walking and turning. The same as in Game/GuardActs.c and Game/GuardHurt.c. What the motions show is mostly unknown: they are numbers
 * here. */

/* Motions for hurt arms and legs; the names are guesses. */
enum {
    kMotionArm2 = 0xB3,
    kMotionArm2Runs = 0xB4,
    kMotionArm2Walks = 0xB5,
    kMotionArms = 0xB6,
    kMotionArmsRuns = 0xB7,
    kMotionArmsWalks = 0xB8,
    kMotionLeg2 = 0xB9,
    kMotionLeg2Runs = 0xBA,
    kMotionLeg2Walks = 0xBB,
    kMotionLegs = 0xBC,
    kMotionArm1 = 0xC6,
    kMotionArm1Runs = 0xC7,
    kMotionArm1Walks = 0xC8,
    kMotionLeg1 = 0xC9,
    kMotionLeg1Runs = 0xCA,
    kMotionLeg1Walks = 0xCB,
    kMotionArm2Aims = 0xCC,
    kMotionArm1Aims = 0xCD,
    kMotionArmsAims = 0xCE
};

enum {                              /* bones, for a motion's layer */
    kAllBones = 0xFFFFFF,
    kUpperBones = 0x1FFE,
    kArm1Bones = 0x78,
    kArm2Bones = 0x780,
    kArmsBones = 0x7F8,
    kLeg1Bones = 0x1E000,
    kLeg2Bones = 0x1E0000
};

enum {                              /* WatcherActs.xf0e_ */
    kHurtArm1 = 1,
    kHurtArm2 = 2,
    kHurtArms = 3,
    kHurtLeg1 = 4,
    kHurtLeg2 = 8,
    kHurtLegs = 12
};

enum {                              /* WatcherActs.mTraits: kinds of guards that move in their own way */
    kTraitA = 0x8,
    kTraitB = 0x10,
    kTraitC = 0x4000,
    kTraitD = 0x40000000
};

enum { kLastLayer = 2 };

#define MOTION_ENDED(acts) ((acts)->mBody->mMotion->mLayers->mFlags & 4)


static void fn_7F1267C4(WatcherActs* acts, s32 time);
static void fn_7F12775C(WatcherActs* acts, s32 time);
static void fn_7F1255C8(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 file);
static void fn_7F1258B4(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 file);

/* 4: like 1, for somebody who aims (a guess), */
static void fn_7F125460(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 file) {
    s32 motion, next, mask, hurt;

    next = 0;
    motion = 0;
    mask = kAllBones;
    hurt = acts->xf0e_ & kHurtLegs;
    if (hurt) {
        switch (hurt) {
        case kHurtLeg1:
            motion = kMotionLeg1;
            break;
        case kHurtLeg2:
            motion = kMotionLeg2;
            break;
        case kHurtLegs:
            motion = kMotionLegs;
            break;
        }
        fn_7F1255C8(acts, 0, motion, 0, kAllBones, frames, file);
        mask = kUpperBones;
        next = 1;
    }
    hurt = acts->xf0e_ & kHurtArms;
    if (hurt) {
        switch (hurt) {
        case kHurtArm1:
            motion = kMotionArm1Aims;
            break;
        case kHurtArm2:
            motion = kMotionArm2Aims;
            break;
        case kHurtArms:
            motion = kMotionArmsAims;
            break;
        }
        fn_7F1255C8(acts, next, motion, 0, mask, frames, file);
        next++;
    } else {
        fn_7F1255C8(acts, next, number, 0, mask, frames, file);
        next++;
    }
    for (; next <= kLastLayer; next++) {
        fn_7F110AA0(acts->mBody->mMotion, next);
    }
}

/* number: a place in mMotionList; 0x40000000, 0x80000000: with motions swapped left and right (kMotionMirrorLow and High) */
static void fn_7F1255C8(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 file) {
    s32 index;

    if (acts->mMotionFiles[layer] != file) {
        acts->mMotionFiles[layer] = file;
        acts->mBody->mMotion->mFile = MotionFileGet(file);
        fn_7F10E25C(acts->mBody->mMotion->mSounds);
        acts->mBody->mMotion->mSounds = fn_7F10E19C(acts->mBody->mMotion->mLayerCount, file, 0);
        acts->mNumbers[layer] = -1;
    }
    index = number & 0x3FFFFFFF;
    if (acts->mNumbers[layer] != index) {
        acts->mNumbers[layer] = number;
        fn_7F042C94(acts->mBody, layer, acts->mMotionList[index], r6, bones, frames);
        if (layer == 0) {
            acts->mBody->mMotion->mFlags &= ~(kMotionMirrorLow | kMotionMirrorHigh);
        }
        if (number & 0x40000000) {
            acts->mBody->mMotion->mFlags |= kMotionMirrorLow;
        }
        if (number & 0x80000000) {
            acts->mBody->mMotion->mFlags |= kMotionMirrorHigh;
        }
        fn_7F110BF4(acts->mBody->mMotion, 5.0f);
    }
}

/* 5: like 3, for the same, */
static void fn_7F125724(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 file) {
    s32 mask;
    s32 motion;
    s32 next;
    s32 hurt;

    motion = 0;
    fn_7F1258B4(acts, 0, number, r6, bones, frames, file);
    mask = kAllBones;
    next = 1;
    hurt = acts->xf0e_ & kHurtLegs;
    if (hurt) {
        switch (hurt) {
        case kHurtLeg1:
            motion = kMotionLeg1;
            mask = kLeg1Bones;
            break;
        case kHurtLeg2:
            motion = kMotionLeg2;
            mask = kLeg2Bones;
            break;
        case kHurtLegs:
            motion = number;
            mask = kUpperBones;
            fn_7F1258B4(acts, 0, kMotionLegs, r6, bones, frames, file);
            break;
        }
        fn_7F1258B4(acts, 1, motion, r6, mask, frames, file);
        next = 2;
    }
    hurt = acts->xf0e_ & kHurtArms;
    if (hurt) {
        switch (hurt) {
        case kHurtArm1:
            motion = kMotionArm1Aims;
            mask = kArm1Bones;
            break;
        case kHurtArm2:
            motion = kMotionArm2Aims;
            mask = kArm2Bones;
            break;
        case kHurtArms:
            motion = kMotionArmsAims;
            mask = kArmsBones;
            break;
        }
        fn_7F1258B4(acts, next, motion, r6, mask, frames, file);
        next++;
    }
    for (; next <= kLastLayer; next++) {
        fn_7F110AA0(acts->mBody->mMotion, next);
    }
}

static void fn_7F1258B4(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 file) {
    acts->mNumbers[layer] = -1;
    fn_7F1255C8(acts, layer, number, r6, bones, frames, file);
}

/* Six ways to begin a motion for somebody with hurt limbs. 1: he stands, */
static void fn_7F1258E4(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 file) {
    s32 motion, next, mask, hurt;

    next = 0;
    motion = 0;
    mask = kAllBones;
    hurt = acts->xf0e_ & kHurtLegs;
    if (hurt) {
        switch (hurt) {
        case kHurtLeg1:
            motion = kMotionLeg1;
            break;
        case kHurtLeg2:
            motion = kMotionLeg2;
            break;
        case kHurtLegs:
            motion = kMotionLegs;
            break;
        }
        fn_7F1255C8(acts, 0, motion, 0, kAllBones, frames, file);
        mask = kUpperBones;
        next = 1;
    }
    hurt = acts->xf0e_ & kHurtArms;
    if (hurt) {
        switch (hurt) {
        case kHurtArm1:
            motion = kMotionArm1;
            break;
        case kHurtArm2:
            motion = kMotionArm2;
            break;
        case kHurtArms:
            motion = kMotionArms;
            break;
        }
        fn_7F1255C8(acts, next, motion, 0, mask, frames, file);
        next++;
    }
    if (next == 0) {
        fn_7F1255C8(acts, 0, number, 0, bones, frames, file);
        next++;
    }
    for (; next <= kLastLayer; next++) {
        fn_7F110AA0(acts->mBody->mMotion, next);
    }
}

/* 2: walks or runs, */
static void fn_7F125A5C(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 file) {
    s32 mask, hurt, motion, next;

    next = 0;
    motion = 0;
    mask = kAllBones;
    hurt = acts->xf0e_ & kHurtLegs;
    if (hurt) {
        switch (hurt) {
        case kHurtLeg1:
            if (acts->xf4e_ < 7) {
                motion = kMotionLeg1Walks;
            } else {
                motion = kMotionLeg1Runs;
            }
            break;
        case kHurtLeg2:
            motion = acts->xf4e_ < 7 ? kMotionLeg2Walks : kMotionLeg2Runs;
            break;
        case kHurtLegs:
            motion = kMotionLegs;
            break;
        }
        fn_7F1255C8(acts, 0, motion, 0, kAllBones, frames, file);
        mask = kUpperBones;
        next = 1;
    }
    hurt = acts->xf0e_ & kHurtArms;
    if (hurt) {
        switch (hurt) {
        case kHurtArm1:
            motion = acts->xf4e_ < 7 ? kMotionArm1Walks : kMotionArm1Runs;
            break;
        case kHurtArm2:
            motion = acts->xf4e_ < 7 ? kMotionArm2Walks : kMotionArm2Runs;
            break;
        case kHurtArms:
            motion = acts->xf4e_ < 7 ? kMotionArmsWalks : kMotionArmsRuns;
            break;
        }
        fn_7F1255C8(acts, next, motion, 0, mask, frames, file);
        next++;
    }
    if (next == 0) {
        fn_7F1255C8(acts, 0, number, 0, bones, frames, file);
        next++;
    }
    for (; next <= kLastLayer; next++) {
        fn_7F110AA0(acts->mBody->mMotion, next);
    }
}

/* 3: the motion itself, and only the hurt limbs have another, */
static void fn_7F125C38(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 file) {
    s32 mask;
    s32 motion;
    s32 next;
    s32 hurt;

    motion = 0;
    fn_7F1258B4(acts, 0, number, r6, bones, frames, file);
    mask = kAllBones;
    next = 1;
    hurt = acts->xf0e_ & kHurtLegs;
    if (hurt) {
        switch (hurt) {
        case kHurtLeg1:
            motion = kMotionLeg1;
            mask = kLeg1Bones;
            break;
        case kHurtLeg2:
            motion = kMotionLeg2;
            mask = kLeg2Bones;
            break;
        case kHurtLegs:
            motion = number;
            mask = kUpperBones;
            fn_7F1258B4(acts, 0, kMotionLegs, r6, bones, frames, file);
            break;
        }
        fn_7F1258B4(acts, 1, motion, r6, mask, frames, file);
        next = 2;
    }
    hurt = acts->xf0e_ & kHurtArms;
    if (hurt) {
        switch (hurt) {
        case kHurtArm1:
            motion = kMotionArm1;
            mask = kArm1Bones;
            break;
        case kHurtArm2:
            motion = kMotionArm2;
            mask = kArm2Bones;
            break;
        case kHurtArms:
            motion = kMotionArms;
            mask = kArmsBones;
            break;
        }
        fn_7F1258B4(acts, next, motion, r6, mask, frames, file);
        next++;
    }
    for (; next <= kLastLayer; next++) {
        fn_7F110AA0(acts->mBody->mMotion, next);
    }
}

/* 6: like 3 with the arms only. */
static void fn_7F125DC8(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 file) {
    s32 motion = 0;
    s32 next;
    s32 mask;
    s32 hurt;

    fn_7F1258B4(acts, 0, number, r6, bones, frames, file);
    mask = kAllBones;
    next = 1;
    hurt = acts->xf0e_ & kHurtArms;
    if (hurt) {
        switch (hurt) {
        case kHurtArm1:
            motion = kMotionArm1;
            mask = kArm1Bones;
            break;
        case kHurtArm2:
            motion = kMotionArm2;
            mask = kArm2Bones;
            break;
        case kHurtArms:
            motion = kMotionArms;
            mask = kArmsBones;
            break;
        }
        fn_7F1258B4(acts, 1, motion, r6, mask, frames, file);
        next = 2;
    }
    for (; next <= kLastLayer; next++) {
        fn_7F110AA0(acts->mBody->mMotion, next);
    }
}

void fn_7F125EA8(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 hurt, s32 file) {
    switch (hurt) {
    case 0:
        fn_7F1255C8(acts, layer, number, r6, bones, frames, file);
        break;
    case 1:
        fn_7F1258E4(acts, layer, number, r6, bones, frames, file);
        break;
    case 2:
        fn_7F125A5C(acts, layer, number, r6, bones, frames, file);
        break;
    case 3:
        fn_7F125C38(acts, layer, number, r6, bones, frames, file);
        break;
    case 4:
        fn_7F125460(acts, layer, number, r6, bones, frames, file);
        break;
    case 5:
        fn_7F125724(acts, layer, number, r6, bones, frames, file);
        break;
    case 6:
        fn_7F125DC8(acts, layer, number, r6, bones, frames, file);
        break;
    }
}

void fn_7F125F38(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 hurt) {
    fn_7F125EA8(acts, layer, number, r6, bones, frames, hurt, acts->mFiles->mMotions);
}

/* He begins to go, xf4e_ says how. */
static void fn_7F125F64(WatcherActs* acts, s32 time) {
    if (acts->xf4e_ == kGoesWalking || acts->xf4e_ == kGoesSlowly) {
        acts->mControl->x30_ = 30;
        acts->mControl->mTurn.y = acts->mWantedYaw;
        WatcherDo(acts, fn_7F1265AC);
    } else if (acts->xf4e_ == kGoesSneaking || acts->xf4e_ == kGoesAiming || acts->xf4e_ == 6 || acts->xf4e_ == kGoesCarefully || acts->xf4e_ == kGoesLeft || acts->xf4e_ == 3
               || acts->xf4e_ == kGoesBack) {
        acts->mControl->x30_ = 15;
        acts->mControl->mTurn.y = acts->mWantedYaw;
        WatcherDo(acts, fn_7F1267C4);
    } else {
        acts->mControl->mTurn.y = acts->mWantedYaw;
        WatcherDo(acts, fn_7F1267C4);
    }
}

/* 1: he has turned, by where his body looks */
static s32 fn_7F126044(WatcherActs* acts) {
    if (AngleBetween(fn_7F173D6C(&acts->mBody->mObject->mParts[0].mMatrix), acts->xf52_) < 0xC0) {
        return 1;
    }
    return 0;
}

/* The same by his Control. */
static s32 fn_7F12609C(WatcherActs* acts) {
    return AngleBetween(acts->mControl->mRotation.y, acts->mControl->mTurn.y) < 0xC0;
}

/* His steps. */
static void fn_7F1260E0(WatcherActs* acts) {
    MotionLayer* layer = acts->mBody->mMotion->mLayers;
    s32 second = layer->mData->mSteps / 2 + 9;
    s32 frame = layer->mFrame;

    if (frame == 7 || frame == 11) {
        SoundPlayAt(fn_7F173B30(4) + 0x6B, &acts->mControl->mPosition, 2);
    }
    if (frame == second) {
        SoundPlayAt(fn_7F173B30(4) + 0x6B, &acts->mControl->mPosition, 2);
    }
}

s32 fn_7F126174(WatcherActs* acts) {
    if (acts->mTraits & kTraitA) {
        return 0xF0;
    }
    if (acts->xf0e_ & kHurtArm1) {
        return 0x94;
    }
    if (acts->mTraits & kTraitC) {
        return 0x160;
    }
    return fn_7F129460(acts) ? 0x5E : 0;
}

s32 fn_7F1261DC(WatcherActs* acts) {
    if (acts->mTraits & kTraitA) {
        return 0xF0;
    }
    return acts->mTraits & kTraitC ? 0x169 : 0x5E;
}

s32 fn_7F126204(WatcherActs* acts) {
    if (acts->mTraits & kTraitA) {
        return 0xF2;
    }
    if (acts->mTraits & kTraitC) {
        return 0x16A;
    }
    return acts->mTraits & kTraitD ? 0x187 : 1;
}

static s32 fn_7F12623C(WatcherActs* acts) {
    if (acts->mTraits & kTraitA) {
        return 0xF3;
    }
    if (acts->mTraits & kTraitC) {
        return 0x16B;
    }
    return acts->mTraits & kTraitD ? 0x186 : 2;
}

s32 fn_7F126274(WatcherActs* acts) {
    if (acts->mTraits & kTraitA) {
        return 0xF0;
    }
    if (acts->mTraits & kTraitB) {
        return 0x162;
    }
    return acts->mTraits & kTraitC ? 0x161 : 0x3F;
}

s32 fn_7F1262AC(WatcherActs* acts) {
    if (acts->mTraits & kTraitA) {
        return 0xFC;
    }
    if (acts->mTraits & kTraitB) {
        return 0x109;
    }
    return acts->mTraits & kTraitC ? 0x159 : 0x40;
}

s32 fn_7F1262E4(WatcherActs* acts) {
    return acts->mTraits & kTraitA ? 0xEF : 0x88;
}

s32 fn_7F1262FC(WatcherActs* acts) {
    return acts->mTraits & kTraitA ? 0xAF : 0x6F;
}

s32 fn_7F126314(WatcherActs* acts) {
    return acts->mTraits & kTraitA ? 0x17A : 3;
}

s32 fn_7F12632C(WatcherActs* acts) {
    if (acts->xf0e_ & kHurtArm1) {
        return 0x94;
    }
    if (acts->mTraits & kTraitA) {
        return 0xF0;
    }
    if (acts->mTraits & kTraitC) {
        return 0x160;
    }
    return fn_7F129460(acts) ? 0 : 0;
}

s32 fn_7F126394(WatcherActs* acts) {
    return acts->mTraits & kTraitA ? 0x100 : 0x68;
}

s32 fn_7F1263AC(WatcherActs* acts) {
    return acts->mTraits & kTraitA ? 0xFF : 0x67;
}

/* Stands. */
void fn_7F1263C4(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    fn_7F115CE4(acts, 0x1000000000000000LL);
    if ((acts->xf0e_ & kHurtLegs) == kHurtLegs) {
        fn_7F115CE4(acts, 0x80000);
    }
    if (time == 0) {
        s32 motion = fn_7F126174(acts);

        fn_7F125F38(acts, 0, motion, 0, kAllBones, 40, 1);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mObey(acts)) {
        return;
    }
    if (acts->mWantedYaw >= 0) {
        fn_7F125F64(acts, time);
    }
}

/* Stands until he has other orders. */
void fn_7F1264AC(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if ((acts->xf0e_ & kHurtLegs) == kHurtLegs) {
        fn_7F115CE4(acts, 0x80000);
    }
    if (time == 0) {
        s32 motion = fn_7F126174(acts);

        fn_7F125F38(acts, 0, motion, 0, kAllBones, 40, 1);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (!acts->mObey(acts)) {
            fn_7F11599C(acts, fn_7F1263C4);
            acts->xf4c_ = 1;
        }
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* Which motion one of the traits has instead. */
#define BY_TRAIT(a, c, other)           \
    if (acts->mTraits & kTraitA) {      \
        motion = a;                     \
    } else if (acts->mTraits & kTraitC) {       \
        motion = c;                     \
    } else {                            \
        motion = other;                 \
    }

/* Sets off, slowly at first. */
void fn_7F1265AC(WatcherActs* acts, s32 time) {
    s32 motion;
    f32 speed;

    fn_7F115CE4(acts, 0x100000003LL);
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mObey(acts)) {
        return;
    }
    if (acts->mWantedYaw < 0) {
        WatcherDo(acts, fn_7F1263C4);
        acts->mControl->mTurn.z = 0;
        return;
    }
    if (time == 0) {
        if (acts->xf4e_ == kGoesSlowly) {
            if (acts->mTraits & kTraitA) {
                motion = 0xF2;
            } else if (acts->mTraits & kTraitC) {
                motion = 0x16E;
            } else if (acts->mTraits & kTraitD) {
                motion = 0x187;
            } else {
                motion = 0x12;
            }
        } else {
            motion = fn_7F126204(acts);
        }
        fn_7F125F38(acts, 0, motion, 0, kAllBones, 60, 2);
    }
    speed = 2.0f * time;
    if (speed > 50.0f) {
        speed = 50.0f;
    }
    if (acts->mControl->x30_ == 90) {
        speed /= 3.0f;
    }
    acts->mControl->mTurn.y = acts->mWantedYaw;
    acts->mBody->mFlags |= 1;
    acts->mControl->mStep.x = speed * fn_7F174330(acts->mControl->mTurn.y);
    acts->mControl->mStep.z = speed * fn_7F17438C(acts->mControl->mTurn.y);
    if (fn_7F12609C(acts)) {
        WatcherDo(acts, fn_7F1267C4);
        acts->mControl->mTurn.z = 0;
    } else {
        fn_7F12A96C(acts->mControl);
        acts->mControl->mTurn.z /= 2;
    }
}

/* Goes where he wants to. */
static void fn_7F1267C4(WatcherActs* acts, s32 time) {
    Control* control = acts->mControl;
    s32 motion, yaw;
    f32 speed;

    fn_7F115CE4(acts, 3);
    fn_7F126204(acts);
    speed = 0.0f;
    fn_7F12A96C(acts->mControl);
    switch (acts->xf4e_) {
    case kGoesWalking:
        motion = fn_7F126204(acts);
        speed = (s32)fn_7F1738A4(acts->mBody->mMotion);
        if (acts->xf0e_ & kHurtLeg1) {
            speed -= 12.5f;
        }
        if (acts->xf0e_ & kHurtLeg2) {
            speed -= 12.5f;
        }
        if (speed < 10.0f) {
            speed = 10.0f;
        }
        yaw = acts->mWantedYaw;
        acts->mControl->mTurn.z /= 2;
        break;
    case kGoesRunning:
        motion = fn_7F12623C(acts);
        if (acts->mTraits & kTraitD) {
            speed = (s32)fn_7F1738A4(acts->mBody->mMotion);
        } else {
            speed = 50.0f;
        }
        if (acts->xf0e_ & kHurtLeg1) {
            speed -= 25.0f;
        }
        if (acts->xf0e_ & kHurtLeg2) {
            speed -= 25.0f;
        }
        yaw = acts->mWantedYaw;
        break;
    case kGoesSlowly:
        BY_TRAIT(0xF2, 0x16E, 0x12)
        yaw = acts->mWantedYaw;
        acts->mControl->mTurn.z /= 2;
        break;
    case kGoesAiming:
        BY_TRAIT(0xFD, 0x15C, 0x65)
        yaw = acts->mWantedYaw;
        acts->mControl->mTurn.z /= 2;
        break;
    case 6:
        motion = acts->mTraits & kTraitA ? 0xFD : 0x66;
        yaw = acts->mWantedYaw;
        acts->mControl->mTurn.z = 0;
        break;
    case kGoesCarefully:
        motion = acts->mTraits & kTraitA ? 0xFE : 0x69;
        yaw = acts->mWantedYaw;
        break;
    case kGoesLeft:
        motion = acts->mTraits & kTraitA ? 0xFF : 0x67;
        yaw = (acts->mWantedYaw - 0x400) & 0xFFF;
        acts->mControl->mTurn.z = 0;
        break;
    case kGoesRight:
        motion = acts->mTraits & kTraitA ? 0x100 : 0x68;
        yaw = (acts->mWantedYaw + 0x400) & 0xFFF;
        acts->mControl->mTurn.z = 0;
        break;
    case kGoesBack:
        BY_TRAIT(0x101, 0x15B, 0x4D)
        yaw = (acts->mWantedYaw + 0x800) & 0xFFF;
        acts->mControl->mTurn.z = 0;
        break;
    case 11:
        BY_TRAIT(0x106, 0x179, 0x34)
        yaw = acts->mWantedYaw;
        break;
    case 12:
        motion = 0x36;
        yaw = acts->mWantedYaw;
        break;
    case 13:
        motion = 0x35;
        yaw = acts->mWantedYaw;
        break;
    case 14:
        motion = 0x37;
        yaw = acts->mWantedYaw;
        break;
    case kGoesFast:
        BY_TRAIT(0xF3, 0x15F, 0x3E)
        yaw = acts->mWantedYaw;
        speed = 60.0f;
        break;
    case kGoesSneaking:
        motion = 0xEE;
        yaw = acts->mWantedYaw;
        acts->mControl->mTurn.z /= 2;
        break;
    default:
        motion = fn_7F126204(acts);
        speed = 50.0f;
        yaw = acts->mWantedYaw;
        acts->mControl->mTurn.z /= 2;
        break;
    }
    if (acts->xf4e_ == kGoesLeft || acts->xf4e_ == kGoesRight || acts->xf4e_ == kGoesBack) {
        fn_7F125F38(acts, 0, motion, 0, kAllBones, 60, 2);
    } else {
        fn_7F125F38(acts, 0, motion, 0, kAllBones, 60, 2);
    }
    fn_7F1260E0(acts);
    if (acts->mCheck(acts)) {
        acts->mControl->mTurn.z = 0;
        return;
    }
    if (acts->mObey(acts)) {
        acts->mControl->mTurn.z = 0;
        return;
    }
    if (acts->mWantedYaw < 0) {
        WatcherDo(acts, fn_7F1263C4);
        acts->mControl->mTurn.z = 0;
        return;
    }
    control->mTurn.y = yaw;
    if (speed != 0.0f) {
        acts->mBody->mFlags |= 1;
        control->mStep.x = speed * fn_7F174330(acts->mWantedYaw);
        control->mStep.z = speed * fn_7F17438C(acts->mWantedYaw);
    }
}

/* Goes to the point in mGoTo, however he looks. */
void fn_7F126D0C(WatcherActs* acts, s32 time) {
    Vec4 way;
    Control* control;
    s32 motion, yaw, step, length;

    fn_7F115CE4(acts, 3);
    control = acts->mControl;
    step = fn_7F1738A4(acts->mBody->mMotion);
    switch (acts->xf4e_) {
    case kGoesWalking:
        motion = fn_7F126204(acts);
        if (acts->xf0e_ & kHurtLeg1) {
            step /= 2;
        }
        if (acts->xf0e_ & kHurtLeg2) {
            step /= 2;
        }
        control->mTurn.z /= 2;
        break;
    case kGoesRunning:
        motion = fn_7F12623C(acts);
        if (acts->xf0e_ & kHurtLeg1) {
            step /= 2;
        }
        if (acts->xf0e_ & kHurtLeg2) {
            step /= 2;
        }
        break;
    case kGoesSlowly:
        BY_TRAIT(0xF2, 0x16E, 0x12)
        break;
    case kGoesAiming:
        BY_TRAIT(0xFD, 0x15C, 0x65)
        break;
    case 6:
        motion = 0x66;
        break;
    case kGoesCarefully:
        motion = 0x69;
        break;
    case kGoesLeft:
        motion = 0x67;
        break;
    case kGoesRight:
        motion = 0x68;
        break;
    case kGoesBack:
        BY_TRAIT(0x101, 0x15B, 0x4D)
        break;
    case 11:
        BY_TRAIT(0x106, 0x179, 0x34)
        break;
    case 12:
        motion = 0x36;
        break;
    case 13:
        motion = 0x35;
        break;
    case 14:
        motion = 0x37;
        break;
    case kGoesFast:
        BY_TRAIT(0xF3, 0x15F, 0x3E)
        break;
    case kGoesSneaking:
        motion = 0xEE;
        break;
    default:
        motion = fn_7F126204(acts);
        break;
    }
    fn_7F125F38(acts, 0, motion, 0, kAllBones, 40, 2);
    if (acts->mCheck(acts)) {
        acts->mControl->mTurn.z = 0;
        acts->xf4c_ = 1;
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (!acts->mObey(acts)) {
            fn_7F11599C(acts, fn_7F1263C4);
            acts->xf4c_ = 1;
        }
        return;
    }
    PSVEC4Subtract(&acts->mGoTo, &control->mPosition, &way);
    yaw = fn_7F174188(&way);
    length = fn_7F174108(&way);
    if (length < step) {
        step = length;
        fn_7F11599C(acts, fn_7F1263C4);
        acts->xf4c_ = 1;
    }
    acts->mBody->mFlags |= 1;
    control->mStep.x = step * fn_7F174330(yaw);
    control->mStep.z = step * fn_7F17438C(yaw);
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* Turns where he stands. */
void fn_7F127094(WatcherActs* acts, s32 time) {
    s32 turn;

    fn_7F115CE4(acts, 0x100000003LL);
    if (time == 0) {
        acts->xf52_ = acts->mWantedYaw;
        turn = (s16)AngleWay(acts->mControl->mRotation.y, acts->mWantedYaw);
        if (turn > 0) {
            if (turn < 0x440) {
                acts->mMotion = 0xD;
            } else {
                acts->mControl->mTurn.y = acts->mControl->mRotation.y + (s16)(turn - 0x440);
                acts->mMotion = 0xD;
            }
        } else {
            if (turn > -0x440) {
                acts->mMotion = 0xE;
            } else {
                acts->mControl->mTurn.y = acts->mControl->mRotation.y + (s16)(turn + 0x440);
                acts->mMotion = 0xE;
            }
        }
        if (acts->mTraits & kTraitA) {
            acts->mMotion = 0xFD;
        }
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, 40, 3);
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
    if (acts->mWantedYaw < 0) {
        WatcherDo(acts, fn_7F1263C4);
        acts->mControl->mTurn.z = 0;
        return;
    }
    if (fn_7F126044(acts)) {
        acts->xf4c_ = 1;
        acts->mControl->mTurn.y = acts->xf52_;
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (MOTION_ENDED(acts)) {
        acts->mControl->mTurn.y = acts->xf52_;
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    }
}

/* Has the motion mMotion and doesn't leave his place. */
void fn_7F127290(WatcherActs* acts, s32 time) {
    acts->mBody->mFlags |= 1;
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        if (acts->mMotion == 0x5E) {
            if (acts->mTraits & kTraitA) {
                fn_7F125EA8(acts, 0, 0xF0, 0, kAllBones, 40, 3, acts->xfdc_);
            } else if (acts->mTraits & kTraitC) {
                fn_7F125EA8(acts, 0, 0x169, 0, kAllBones, 40, 3, acts->xfdc_);
            } else {
                fn_7F125EA8(acts, 0, acts->mMotion, 0, kAllBones, 40, 3, acts->xfdc_);
            }
        } else {
            fn_7F125EA8(acts, 0, acts->mMotion, 0, kAllBones, 40, 3, acts->xfdc_);
        }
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
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* Has that motion once. */
void fn_7F127434(WatcherActs* acts, s32 time) {
    if (time == 0) {
        fn_7F125EA8(acts, 0, acts->mMotion, 0, kAllBones, 40, 3, acts->xfdc_);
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

/* Takes something in his hand (a guess: WatcherFace.xac_ says which hand it is in), */
void fn_7F127518(WatcherActs* acts, s32 time) {
    s32 hand;

    fn_7F115CE4(acts, 1);
    if (time == 0) {
        switch (acts->xf0e_ & kHurtArms) {
        case kHurtArm1:
            acts->mMotion = 0x23;
            break;
        case kHurtArm2:
            acts->mMotion = 0x31;
            break;
        default:
            if (acts->mTraits & kTraitB) {
                acts->mMotion = 0;
            } else {
                acts->mMotion = 0x23;
            }
            break;
        }
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, 40, 3);
        if (gGameStatus & 1) {
            fn_7F110BF4(acts->mBody->mMotion, 10.0f);
        }
    }
    hand = acts->mNumbers[0] == 0x23 || acts->mNumbers[0] == 0 ? 2 : 4;
    if (acts->mNumbers[0] != 0x23 && acts->mNumbers[0] != 0 && time > 8) {
        fn_7F115CE4(acts, 0x80000);
    }
    if (acts->mCheck(acts)) {
        acts->mFace->xac_ &= ~hand;
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        if (acts->mFunc != fn_7F127940) {
            acts->mFace->xac_ &= ~hand;
        }
        return;
    }
    if (gGameStatus & 1) {
        if (time == 7) {
            acts->mFace->xac_ |= hand;
        }
    } else {
        if (time == 28) {
            acts->mFace->xac_ |= hand;
        }
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 3;
        fn_7F11599C(acts, fn_7F12775C);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* and holds it for ten seconds. */
static void fn_7F12775C(WatcherActs* acts, s32 time) {
    s32 hand;

    fn_7F115CE4(acts, 1);
    if (time == 0) {
        switch (acts->xf0e_ & kHurtArms) {
        case kHurtArm1:
            acts->mMotion = 0x1B;
            break;
        case kHurtArm2:
            acts->mMotion = 0x32;
            break;
        default:
            if (acts->mTraits & kTraitB) {
                acts->mMotion = 0;
            } else {
                acts->mMotion = 0x1B;
            }
            break;
        }
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, 40, 3);
    }
    hand = acts->mNumbers[0] == 0x1B || acts->mNumbers[0] == 0 ? 2 : 4;
    if (acts->mNumbers[0] != 0x1B && acts->mNumbers[0] != 0) {
        fn_7F115CE4(acts, 0x80000);
    }
    if (acts->mCheck(acts)) {
        acts->mFace->xac_ &= ~hand;
        acts->mFace->xbc_ = 0;
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        if (acts->mFunc != fn_7F127940) {
            acts->mFace->xac_ &= ~hand;
            acts->mFace->xbc_ = 0;
        }
        return;
    }
    if (time > 600) {
        acts->xf4c_ = 2;
        fn_7F11599C(acts, fn_7F127AC4);
        acts->mFace->xbc_ = 0;
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}
