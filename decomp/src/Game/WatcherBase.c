#include "Game/Watcher.h"

#include "Game/Effects.h"
#include "Game/MotionSounds.h"

/* What all guards made of WatcherActs begin with: the parts' start values, setting what they do and beginning a motion. The same as in
 * Game/GuardActs.c. */

enum { kLastLayer = 2 };

static void fn_7F115A38(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 file);
static void fn_7F115BFC(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames);
static void fn_7F115C8C(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames);
static void fn_7F115D10(WatcherActs* acts, s32 frames);

void fn_7F115788(WatcherActs* acts) {
    s32 time;

    acts->xf4c_ = 0;
    acts->mFlagsBefore = acts->mFlags;
    acts->mFlags = 0;
    acts->mTouchFlags = 0;
    time = acts->mTime++;
    if (acts->mFunc != NULL) {
        acts->mFunc(acts, time);
    }
}

static s32 fn_7F1157E8(WatcherActs* acts) {
    return 0;
}

void fn_7F1157F0(WatcherActs* acts, Control* control, Body* body) {
    s32 i;

    acts->mControl = control;
    acts->mBody = body;
    acts->mWantedYaw = -1;
    acts->xf4a_ = 0;
    acts->mNumbers[0] = 0;
    acts->mNumbers[1] = 0;
    acts->mNumbers[2] = 0;
    acts->xf4c_ = 0;
    acts->mFlags = 0;
    acts->mTouchFlags = 0;
    acts->xf7c_ = 0;
    acts->mTime = 0;
    acts->mHeldTime = 0;
    acts->mJerk = 0;
    acts->xf4e_ = kGoesWalking;
    acts->mLies = 0;
    acts->mCheck = fn_7F1157E8;
    acts->mObey = fn_7F1157E8;
    acts->mOrders = 0;
    acts->xfe0_ = 0;
    acts->xfe4_ = 0;
    acts->mOut = 0;
    acts->x1188_ = 0;
    acts->xff8_ = NULL;
    acts->x12f4_ = 0;
    acts->x12f0_ = 0;
    acts->x12f8_ = 0;
    acts->x1300_ = 0;
    acts->mMotionList = NULL;
    acts->mFunc = NULL;
    acts->mAimTurn = gNoAngles;
    acts->mSlow = 0.0f;
    acts->mStepYaw = -1;
    for (i = 0; i < 4; i++) {
        acts->xf1c_[i] = 0;
        acts->xf1c_[i + 4] = 0;
    }
    fn_7F115D10(acts, 120);
    acts->x1334_ = 0;
}

void fn_7F115900(WatcherActs* acts, s32 flags) {
    acts->mTraits |= flags;
}

void fn_7F115910(WatcherHits* hits, s16 life, s16 faint, s16 wake) {
    hits->mLifeFull = life;
    hits->mLife = life;
    hits->mFaintFull = faint;
    hits->mFaint = faint;
    hits->xf00_ = wake;
    hits->xf08_ = wake;
    hits->mWakeFull = wake >> 1;
    hits->mWake = wake >> 1;
    hits->xf0c_ = 0;
    hits->xf0e_ = 0;
    hits->xf10_ = 0;
    hits->mSleepTime = 0;
    hits->xf14_[0] = 0;
    hits->xf14_[1] = 0;
    hits->xf14_[2] = 0;
    hits->xf14_[3] = 0;
    hits->xf14_[4] = 0;
    hits->xf14_[5] = 0;
    hits->xf14_[6] = 0;
    hits->xf14_[7] = 0;
}

void fn_7F115970(WatcherHits* hits, s8 a, s8 b, s8 c, s8 d) {
    hits->xf1c_[0] = a;
    hits->xf1c_[4] = a;
    hits->xf1c_[1] = b;
    hits->xf1c_[5] = b;
    hits->xf1c_[2] = c;
    hits->xf1c_[6] = c;
    hits->xf1c_[3] = d;
    hits->xf1c_[7] = d;
}

void fn_7F115994(WatcherActs* acts, s32 r4, s32* motions) {
    acts->mMotionList = motions;
}

void fn_7F11599C(WatcherActs* acts, WatcherFunc func) {
    acts->xfdc_ = acts->mFiles->mMotions;
    WatcherDo(acts, func);
}

void fn_7F1159D8(WatcherActs* acts, WatcherFunc func, s32 motion, s32 orders) {
    acts->mMotion = motion;
    acts->xfd8_ = orders;
    acts->xfdc_ = acts->mFiles->mMotions;
    WatcherDo(acts, func);
}

void fn_7F115A0C(WatcherActs* acts, WatcherFunc func, s32 motion, s32 orders, s32 file) {
    acts->mMotion = motion;
    acts->xfd8_ = orders;
    acts->xfdc_ = file;
    WatcherDo(acts, func);
}

/* number: a place in mMotionList; 0x40000000, 0x80000000: with motions swapped left and right (kMotionMirrorLow and High) */
static void fn_7F115A38(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 file) {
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

/* The layers above it stop. */
void fn_7F115B94(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames) {
    fn_7F115BFC(acts, layer, number, r6, bones, frames);
    for (layer++; layer <= kLastLayer; layer++) {
        acts->mNumbers[layer] = -1;
        fn_7F110AA0(acts->mBody->mMotion, layer);
    }
}

static void fn_7F115BFC(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames) {
    fn_7F115A38(acts, layer, number, r6, bones, frames, acts->mFiles->mMotions);
}

void fn_7F115C24(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames) {
    fn_7F115C8C(acts, layer, number, r6, bones, frames);
    for (layer++; layer <= kLastLayer; layer++) {
        fn_7F110AA0(acts->mBody->mMotion, layer);
        acts->mNumbers[layer] = -1;
    }
}

static void fn_7F115C8C(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames) {
    acts->mNumbers[layer] = -1;
    fn_7F115A38(acts, layer, number, r6, bones, frames, acts->mFiles->mMotions);
}

void fn_7F115CC4(WatcherActs* acts, s32 flags) {
    acts->mTarget.mFlags |= flags;
}

void fn_7F115CD4(WatcherActs* acts, s32 flags) {
    acts->mTarget.mFlags &= ~flags;
}

void fn_7F115CE4(WatcherActs* acts, u64 flags) {
    acts->mFlags |= flags;
}

void fn_7F115D00(WatcherActs* acts, s32 flags) {
    acts->mTouchFlags |= flags;
}

/* How often he makes a sound: each one a little different. */
static void fn_7F115D10(WatcherActs* acts, s32 frames) {
    acts->xefa_ = frames + fn_7F173B8C(16);
}
