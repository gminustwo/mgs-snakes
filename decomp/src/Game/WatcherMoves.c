#include "Engine/NameHash.h"
#include "Game/GuardTools.h"
#include "Game/HungModel.h"
#include "Game/SoundPlace.h"
#include "Game/SquadRadio.h"
#include "Game/Watcher.h"
#include "Sound/Playing.h"
#include "Sound/Voice.h"

/* More of what the guard does (WatcherActs.mFunc). Each begins its motion in its first frame, then lets mCheck and mObey break it off;
 * at the motion's end he goes back to standing. The first ones stand in the file before this one. What they show is a guess. */

enum {
    kMotionEnds = 4                 /* MotionLayer.mFlags */
};

#define ALL_BONES 0xFFFFFFLL

extern s32 gFrames;                 /* 805A9FB0  since the start */
static s32 sHushTime;               /* 80570AA8  gFrames at the last WatcherHush */
static u32 sVoice;                  /* 80570AAC  0: none */


/* A hand goes to the arm that was hurt (a guess), */
void fn_7F127940(WatcherActs* acts, s32 time) {
    s32 off;

    fn_7F115CE4(acts, 1);
    if (time == 0) {
        switch (acts->xf0e_ & 3) {
        case 1:
            acts->mMotion = 10;
            break;
        case 2:
            acts->mMotion = 48;
            break;
        default:
            acts->mMotion = 10;
            break;
        }
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
    }
    off = 4;
    if (acts->mNumbers[0] == 10) {
        off = 2;
    }
    if (acts->mNumbers[0] != 10) {
        fn_7F115CE4(acts, 0x80000);
    }
    if (acts->mCheck(acts)) {
        acts->mFace->xac_ &= ~off;
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        acts->mFace->xac_ &= ~off;
        return;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 2;
        fn_7F11599C(acts, fn_7F127AC4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* and comes back. */
void fn_7F127AC4(WatcherActs* acts, s32 time) {
    s32 off;

    fn_7F115CE4(acts, 1);
    if (time == 0) {
        switch (acts->xf0e_ & 3) {
        case 1:
            acts->mMotion = 28;
            break;
        case 2:
            acts->mMotion = 51;
            break;
        default:
            acts->mMotion = 28;
            break;
        }
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
    }
    off = 4;
    if (acts->mNumbers[0] == 28) {
        off = 2;
    }
    if (acts->mNumbers[0] != 28 && time < 90) {
        fn_7F115CE4(acts, 0x80000);
    }
    if (acts->mCheck(acts)) {
        acts->mFace->xac_ &= ~off;
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        acts->mFace->xac_ &= ~off;
        return;
    }
    if (time == 62) {
        acts->mFace->xac_ &= ~off;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

void fn_7F127C68(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
        fn_7F115B94(acts, 0, acts->mMotion, 0, ALL_BONES, 40);
    }
    if (acts->mCheck(acts)) {
        acts->mFace->xac_ &= ~2;
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        acts->mFace->xac_ &= ~2;
        return;
    }
    if (acts->xfd8_ == 95) {
        if (time == 40) {
            acts->mFace->xac_ |= 2;
        }
        if (time == 262) {
            acts->mFace->xac_ &= ~2;
        }
    } else {
        if (time == 47) {
            acts->mFace->xac_ |= 2;
        }
        if (time == 168) {
            acts->mFace->xac_ &= ~2;
        }
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* His goggles go down */
void fn_7F127E14(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (time == 15) {
        acts->mFace->mGoggles = 2;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* and up. */
void fn_7F127F18(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (time == 33) {
        acts->mFace->mGoggles = 1;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* He sees to his wounds: after 160 frames they are forgotten. */
void fn_7F12801C(WatcherActs* acts, s32 time) {
    s32 arm;

    fn_7F115CE4(acts, 0x400000000000001LL);
    if (time == 0) {
        arm = acts->xf0e_ & 3;
        if (arm != 0) {
            switch (arm) {
            case 1:
                acts->mMotion = 193;
                break;
            case 2:
                acts->mMotion = 192;
                break;
            default:
                acts->mMotion = 193;
                break;
            }
        }
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
    }
    switch (acts->mMotion) {
    case 193:
        if (time < 312) {
            fn_7F115CE4(acts, 0x80000);
        }
        if (time == 160) {
            fn_7F12C0EC(acts);
        }
        /* and goes on: the game has no break here */
    case 192:
        if (time < 376) {
            fn_7F115CE4(acts, 0x80000);
        }
        if (time == 160) {
            fn_7F12C0EC(acts);
        }
        break;
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* He stands still in a motion until he is ordered something else. */
void fn_7F1281BC(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x101);
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (!acts->mObey(acts)) {
            fn_7F11599C(acts, fn_7F1263C4);
        }
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static Vec4 sBlowSize = {500.0f, 500.0f, 500.0f, 0.0f};

/* Blows and kicks */
void fn_7F1282B8(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
        SoundPlayAt(acts->mFiles->x18_[3] % 4 + 0x110, &acts->mControl->mPosition, 1);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    switch (acts->mMotion) {
    case 85:
        if (time > 1 && time < 4) {
            fn_7F12ABAC(acts, 87);
        }
        break;
    case 86:
    case 87:
        if (time > 1 && time < 6) {
            fn_7F12ABAC(acts, acts->mMotion);
        }
        break;
    case 88:
    case 89:
        if (time > 1 && time < 6) {
            fn_7F12ABAC(acts, acts->mMotion);
        }
        if (time > 1 && time < 49) {
            fn_7F115CE4(acts, 0x80000);
        }
        break;
    case 78:
    case 251:
        if (time == 22) {
            fn_7F132C28(acts, 0x100000000LL, 20, &sBlowSize);
        }
        break;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

void fn_7F1284D8(WatcherActs* acts, s32 time) {
    s32 motion = 86;

    if (acts->mTraits & 0x4000) {
        motion = 343;
    }
    acts->mMotion = motion;
    fn_7F1282B8(acts, time);
}

/* He shoots once. */
void fn_7F128510(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x101);
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        if (acts->mTraits & 0x10) {
            fn_7F125F38(acts, 0, acts->mMotion, 185, ALL_BONES, 40, 3);
            fn_7F12BB10(acts, 1, NULL);
        } else {
            fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
            fn_7F12BB10(acts, 0, &acts->mAimAt);
        }
        fn_7F115CE4(acts, 0x8000000);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (time > 4) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

void fn_7F128684(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x101);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
    }
    if (acts->mCheck(acts)) {
        acts->mFace->xa8_ = 1;
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        acts->mFace->xa8_ = 1;
        return;
    }
    if (time == 19) {
        acts->mFace->xa8_ = 4;
    }
    if (time == 66) {
        acts->mFace->xa8_ = 2;
    }
    if (time == 112) {
        acts->mFace->xa8_ = 1;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->mFace->xa8_ = 1;
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static Angles sGlassTurn = {0, 0, 0, 0};
static Vec4 sGlassPlace = {0.0f, 0.0f, 0.0f, 0.0f};

/* He takes out his binoculars ("sougan"), */
void fn_7F1287D8(WatcherActs* acts, s32 time) {
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
        acts->x1190_ = NULL;
    }
    if (time == 18) {
        ActorLink(acts->mActor, acts->x1190_ = NewHungModel(acts->mBody, 10, &sGlassPlace, &sGlassTurn, NameHash("sougan")));
    }
    if (acts->mCheck(acts)) {
        if (acts->x1190_ != NULL) {
            fn_7F173AF0(&acts->x1190_);
        }
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        if (acts->x1190_ != NULL) {
            fn_7F173AF0(&acts->x1190_);
        }
        return;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F128930);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* and looks through them. */
void fn_7F128930(WatcherActs* acts, s32 time) {
    acts->mBody->mFlags |= 1;
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
        if (acts->x1190_ == NULL) {
            ActorLink(acts->mActor, acts->x1190_ = NewHungModel(acts->mBody, 10, &sGlassPlace, &sGlassTurn, NameHash("sougan")));
        }
    }
    if (acts->mCheck(acts)) {
        if (acts->x1190_ != NULL) {
            fn_7F173AF0(&acts->x1190_);
        }
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (!acts->mObey(acts)) {
            fn_7F11599C(acts, fn_7F1263C4);
        }
        if (acts->x1190_ != NULL) {
            fn_7F173AF0(&acts->x1190_);
        }
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

void fn_7F128A98(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
    }
    switch (acts->mMotion) {
    case 97:
    case 358:
        if (time == 5) {
            acts->mFace->xb8_ = 4;
        }
        if (time == 35) {
            acts->mFace->xb8_ = 0;
        }
        break;
    case 106:
        if (time == 5) {
            acts->mFace->xb8_ = 2;
        }
        if (time == 37) {
            acts->mFace->xb8_ = 16;
        }
        if (time == 80) {
            acts->mFace->xb8_ = 0;
        }
        break;
    case 107:
        if (time == 20) {
            acts->mFace->xb8_ = 8;
        }
        if (time == 74) {
            acts->mFace->xb8_ = 0;
        }
        break;
    case 108:
        if (time == 18) {
            acts->mFace->xb8_ = 2;
        }
        if (time == 86) {
            acts->mFace->xb8_ = 0;
        }
        break;
    }
    if (acts->mCheck(acts)) {
        acts->mFace->xb8_ = 0;
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        acts->mFace->xb8_ = 0;
        return;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
        acts->mFace->xb8_ = 0;
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* One motion, nothing else. */
void fn_7F128CB4(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* The guards' snores and moans: one voice at a time, and none for two seconds after WatcherHush. */
void WatcherSay(u16 sound, u8 volume, const Vec4* at) {
    s32 priority;
    u16 line;
    u32 voice;

    if (sHushTime + 120 < gFrames) {
        line = fn_7F3981E8(sound, &priority);
        if (line) {
            voice = fn_7F16E180(line, SoundVolumePercent(volume, 100), at, sound, priority);
            if (voice) {
                sVoice = voice;
            }
        }
    }
}

void WatcherHush(u8 frames) {
    if (sVoice && fn_80051BB0(sVoice, 0, 0)) {
        fn_80050B54(sVoice, frames);
        sVoice = 0;
    }
    sHushTime = gFrames;
}

/* A motion that doesn't move him from his place. */
void fn_7F128EBC(WatcherActs* acts, s32 time) {
    acts->mBody->mFlags |= 1;
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        fn_7F115B94(acts, 0, acts->mMotion, 0, ALL_BONES, 40);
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
    fn_7F115CE4(acts, 0x100000000000LL);
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* He nods off standing (a guess): his eyes close, and one can hear it three times. */
void fn_7F128FBC(WatcherActs* acts, s32 time) {
    s32 frame;
    u8 volume;
    u16 sound;

    acts->mBody->mFlags |= 1;
    acts->mControl->mStep = lbl_7F493220;
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125EA8(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3, acts->xfdc_);
        fn_7F12A928(acts, 0, 0);
    }
    frame = acts->mBody->mMotion->mLayers->mFrame;
    if (frame == 30) {
        acts->mFace->mStars = 5;
    }
    if (frame == 34) {
        acts->mFace->mStars = 0;
    }
    if (frame == 38) {
        acts->mFace->mStars = 5;
    }
    if (frame == 42) {
        acts->mFace->mStars = 0;
    }
    if (frame == 60) {
        acts->mFace->mStars = 5;
    }
    if (frame > 60 && frame < 487) {
        fn_7F115CE4(acts, 0x200000000001000LL);
    }
    if (frame == 70 || frame == 226 || frame == 393) {
        sound = acts->mFiles->x18_[2] % 4 + 0x11C;
        if (*acts->mWorkFlags1 & 0x80000) {
            if (SnakeStance() != 12) {
                volume = SoundVolumeAt(&acts->mControl->mPosition, 0);
                WatcherSay(0x36E, volume, &acts->mControl->mPosition);
            } else {
                WatcherSay(0x36E, 63, &acts->mControl->mPosition);
            }
        } else {
            volume = SoundVolumeAt(&acts->mControl->mPosition, 0);
            WatcherSay(sound, volume, &acts->mControl->mPosition);
        }
    }
    if (frame == 487) {
        acts->mFace->mStars = 1;
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 1;
        fn_7F12A928(acts, 0, 0x40000000);
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (!acts->mObey(acts)) {
            fn_7F11599C(acts, fn_7F1263C4);
        }
        fn_7F12A928(acts, 0, 0x40000000);
        acts->mFace->mStars = 1;
        return;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}
