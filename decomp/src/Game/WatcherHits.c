#include "Game/WatcherHurt.h"
#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/System.h"
#include "Engine/Vector.h"
#include "Game/BoxWatch.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/GuardTools.h"
#include "Game/Items.h"
#include "Game/MapBoxes.h"
#include "Game/PadVibration.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/SquadMembers.h"
#include "Game/Status.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The second half of the file that Game/WatcherHurt.h describes: a guard lies there, sleeps, dies, gets up or staggers; what hit him; and
 * what he thinks meanwhile. What the motions show is mostly unknown: they are numbers here. */

enum {                              /* some of mMotion */
    kMotionLies = 0x74,
    kMotionLiesOnSomething = 0x82,
    kMotionLiesOnBack = 0xD4,
    kMotionThrown = 0x90,
    kMotionThrownBack = 0x8F,       /* he is turned round for it */
    kMotionPushedBack = 0xA4,
    kMotionPushed
};

enum {                              /* WatcherWork.x308_ here: what happens to him; x30c_ is the step, x314_ counts its frames */
    kStateDies = 4,
    kStateIsGone = 5
};

#define ALL_BONES 0xFFFFFF
#define MOTION_ENDED(acts) ((acts)->mBody->mMotion->mLayers->mFlags & 4)

/* One of four voices says something. */
#define VOICE(acts) ((acts)->mFiles->x18_[3] % 4)

/* His body stays there after he is gone. */
#define LEAVE_BODY(acts)                                                                                                    \
    if (HeapLargest(2) > 0x100000) {                                                                                        \
        fn_7F133180((acts)->mFiles->mModel, (acts)->mControl, (acts)->mBody, (acts)->mLighting, (acts)->mFiles->mGun);      \
    }

/* The motions 0xC5 and 0xB0 are for one hurt leg: a bit for it that is there already goes, and comes back below if it is hit again. */
#define HEAL(acts)                                                                          \
    if ((acts)->mMotion == 0xC5 && !((acts)->xf0e_ & kHurtLeg2)) {                          \
        (acts)->xf0e_ &= ~kHurtLeg1;                                                        \
    } else if ((acts)->mMotion == 0xB0 && !((acts)->xf0e_ & kHurtLeg1)) {                   \
        (acts)->xf0e_ &= ~kHurtLeg2;                                                        \
    }

/* He lies there until it is clear what becomes of him. */
void fn_7F15E3E8(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x81C04);
    fn_7F115D00(acts, 0x1000);
    if (acts->mWake < 0 || acts->mFaint <= 0) {
        fn_7F115CE4(acts, 0x4000);
    }
    if (acts->mLies != 2) {
        fn_7F115CE4(acts, 0x8000);
    }
    if (time == 0) {
        fn_7F15A298(acts);
        if (acts->mLies == 1) {
            fn_7F115B94(acts, 0, kMotionLiesOnBack, 0, ALL_BONES, 300);
        } else if (acts->mLies == 2) {
            fn_7F115B94(acts, 0, kMotionLiesOnSomething, 0, ALL_BONES, 300);
        } else if ((acts->xf0e_ & kHurtLegs) == kHurtLegs) {
            fn_7F115B94(acts, 0, 0xBC, 0, ALL_BONES, 300);
        } else if (acts->mMotion == 0x80) {
            fn_7F115B94(acts, 0, kMotionLies, 0, ALL_BONES, 1);
        } else {
            fn_7F115B94(acts, 0, kMotionLies, 0, ALL_BONES, 300);
        }
        acts->mFace->mStars = 5;
    }
    fn_7F1590E8(acts);
    if (fn_7F158D8C(acts)) {
        acts->mLife = 0;
        fn_7F11599C(acts, fn_7F15E1C4);
        return;
    }
    if (time <= 30) {
        return;
    }
    if (acts->mLife <= 0) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F15EF6C);
    } else if (acts->xf08_ < 0) {
        acts->mLife = 0;
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F15EF6C);
    } else if (acts->mWake < 0 || acts->xf14_[4] || acts->xf14_[5] || acts->xf14_[6] || acts->xf14_[7]) {
        acts->mWake = -1;
        acts->mFace->mStars = 5;
        acts->mSleepTime = acts->mTraits & 0x40000000 ? 300 : lbl_80571110;
        fn_7F12ED30(acts, 2, 2);
        acts->mFaint = acts->mFaintFull;
        if (fn_7F12928C(acts)) {
            fn_7F11599C(acts, fn_7F1600D0);
        } else {
            fn_7F11599C(acts, fn_7F15EA74);
        }
        lbl_80556CAC |= 0x10;
    } else if (acts->mFaint <= 0) {
        acts->mSleepTime = acts->mTraits & 0x40000000 ? 300 : lbl_8057110C + fn_7F173B30(64);
        fn_7F12ED30(acts, 1, 1);
        acts->mFaint = acts->mFaintFull;
        if (fn_7F12928C(acts)) {
            fn_7F11599C(acts, fn_7F1600D0);
        } else {
            fn_7F11599C(acts, fn_7F15EA74);
        }
        lbl_80556CAC |= 8;
    } else if ((acts->xf0e_ & kHurtLegs) == kHurtLegs) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F15ECE4);
        acts->mFace->mStars = 1;
    } else {
        fn_7F11599C(acts, fn_7F15F3E8);
    }
}

/* Is hit where he lies: the wound is noted, and he wakes up sooner. */
void fn_7F15E7CC(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x85C04);
    fn_7F115D00(acts, 0x20);
    if (acts->mLies != 2) {
        fn_7F115CE4(acts, 0x8000);
    }
    fn_7F1590E8(acts);
    if (time == 0) {
        HEAL(acts);
        switch (acts->mMotion) {
        case 0xC4:
            acts->xf0e_ |= kHurtArm1;
            break;
        case 0xAF:
            acts->xf0e_ |= kHurtArm2;
            break;
        case 0xC5:
            acts->xf0e_ |= kHurtLeg1;
            break;
        case 0xB0:
            acts->xf0e_ |= kHurtLeg2;
            break;
        }
        if (acts->mLife > 0 && acts->xf08_ >= 0) {
            if (!(*acts->mWorkFlags1 & 0x100)) {
                acts->mSleepTime -= 1800;
            }
        } else {
            fn_7F12A928(acts, 0, 0x40000000);
        }
    }
    if (acts->mLife <= 0) {
        if (time < 32 && time % 8 == 0) {
            fn_7F115CE4(acts, 0x4000000);
        }
    } else {
        if (time == 0) {
            fn_7F115CE4(acts, 0x4000000);
        }
        if (fn_7F15A4F8(acts)) {
            return;
        }
    }
    if (fn_7F158D8C(acts)) {
        acts->mLife = 0;
        fn_7F11599C(acts, fn_7F15E1C4);
    } else if (acts->mLife > 0) {
        if (acts->xf08_ < 0) {
            acts->mLife = 0;
            acts->xf4c_ = 1;
            fn_7F11599C(acts, fn_7F15EF6C);
        } else if (time > 30) {
            if (acts->mTraits & 8) {
                fn_7F12C108(acts, kHurtLegs);
            }
            if (acts->mTraits & 0x40000) {
                fn_7F12C0EC(acts);
            }
            fn_7F11599C(acts, fn_7F15EA74);
        }
    } else if (time > 120) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F15EF6C);
    }
}

/* Sleeps or is stunned, for mSleepTime. */
void fn_7F15EA74(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x85404);
    if (acts->mLies != 2) {
        fn_7F115CE4(acts, 0x8000);
    }
    if (fn_7F15A4F8(acts)) {
        return;
    }
    if (time == 0) {
        if (acts->mLies == 1) {
            fn_7F115B94(acts, 0, kMotionLiesOnBack, 0, ALL_BONES, 40);
            acts->mTouch.xc_ = 4;
            fn_7F12AB7C(&acts->mTarget, 2);
        } else if (acts->mLies == 2) {
            fn_7F115B94(acts, 0, kMotionLiesOnSomething, 0, ALL_BONES, 40);
            acts->mTouch.xc_ = 4;
            fn_7F12AB7C(&acts->mTarget, 8);
        } else {
            fn_7F115B94(acts, 0, kMotionLies, 0, ALL_BONES, 40);
            acts->mTouch.xc_ = 2;
            fn_7F12AB7C(&acts->mTarget, 2);
        }
        acts->mFace->mStars = 5;
    }
    if (acts->xf08_ < 0) {
        fn_7F115CE4(acts, 0x800);
        acts->mLife = 0;
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F15EF6C);
    } else if (fn_7F158D8C(acts)) {
        acts->mLife = 0;
        fn_7F11599C(acts, fn_7F15E1C4);
    } else if (acts->mSleepTime < 30) {
        if (acts->mOut == 1 && acts->mWake < 0) {
            acts->mSleepTime = acts->mTraits & 0x40000000 ? 300 : lbl_80571110;
            fn_7F12ED30(acts, 2, 2);
            acts->mFace->mStars = 5;
        } else if ((acts->xf0e_ & kHurtLegs) == kHurtLegs) {
            acts->mLife = 0;
            acts->xf4c_ = 1;
            fn_7F11599C(acts, fn_7F15EF6C);
        } else {
            fn_7F115CE4(acts, 0x800);
            acts->mSleepTime = 30;
            fn_7F11599C(acts, fn_7F15F3E8);
        }
    }
}

/* With both legs hurt he dies after a while. */
void fn_7F15ECE4(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x80404);
    fn_7F115CE4(acts, 0x800);
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        fn_7F115B94(acts, 0, 0xBC, 0, ALL_BONES, 300);
        acts->mFace->mStars = 1;
    }
    if (time < 120) {
        return;
    }
    if (time == 120) {
        fn_7F115B94(acts, 0, 0xBE, 0, ALL_BONES, 300);
        acts->mLies = 1;
    }
    if (time > 200) {
        fn_7F115CE4(acts, 0x8000);
    }
    if (MOTION_ENDED(acts)) {
        acts->mLife = 0;
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F15EF6C);
    }
}

/* Dies with the motion mMotion. */
void fn_7F15EE20(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x81C0C);
    if (acts->mControl->mPosition.y - acts->mControl->mGround < 500.0f) {
        fn_7F1590E8(acts);
    }
    if (time > 60) {
        fn_7F115CE4(acts, 0x8000);
    }
    if (time == 0) {
        if (acts->mMotion == 0x8E) {
            fn_7F115B94(acts, 0, acts->mMotion, 0, ALL_BONES, 40);
        } else {
            fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
        }
        acts->mFace->mStars = 3;
    }
    switch (acts->mMotion) {
    case 0x8E:
        if (time > 100) {
            s32 yaw = fn_7F173BCC(acts->mControl, acts->mControl->mTurn.y);

            if (yaw > 0) {
                acts->mControl->mTurn.y = yaw;
            }
        }
        break;
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F15EF6C);
    }
}

/* He is dead: he vanishes, or another actor lies there in his place. */
void fn_7F15EF6C(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x80081C00ULL);
    if (acts->mLies != 2) {
        fn_7F115CE4(acts, 0x8000);
    }
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        if (acts->x1334_ != NULL && *acts->x1334_ != 0) {
            Message message;
            s32 words[1];

            message.mTo = *acts->x1334_;
            message.mWords = words;
            message.mWordCount = 1;
            words[0] = 0;
            MessageSend(&message);
        }
        fn_7F15A298(acts);
        if (acts->mLies == 1) {
            fn_7F115B94(acts, 0, kMotionLiesOnBack, 0, ALL_BONES, 40);
        } else if (acts->mLies == 2) {
            fn_7F115B94(acts, 0, kMotionLiesOnSomething, 0, ALL_BONES, 40);
        } else {
            fn_7F115B94(acts, 0, kMotionLies, 0, ALL_BONES, 40);
        }
        acts->mFace->mStars = 4;
        fn_7F12A928(acts, 0, 0x40000000);
        fn_7F12C090(acts);
    }
    if (time > 15) {
        acts->xf4c_ = 1;
        if (fn_7F12928C(acts)) {
            LEAVE_BODY(acts);
            fn_7F115D00(acts, 0x80);
            if (acts->mTraits & 0x800000) {
                fn_7F022060();
            }
        } else if (!(acts->mTraits & 0x200000) && acts->mControl->mPosition.x < 1000000.0f) {
            void* down = NULL;

            if (HeapLargest(2) > 0x100000) {
                s32 options = 0;
                s32 lies = acts->mLies;

                if (acts->xff8_ != NULL) {
                    options |= 1;
                }
                down = NewWatcherDown(acts->mFiles, &acts->mControl->mPosition, &acts->mControl->mRotation, acts->mBody, kMotionLies,
                                      lies, acts->mScars, *acts->mWorkFlags1, acts, options);
            }
            if (down != NULL) {
                acts->mScars = fn_7F2D8CF0(acts->mBody->mObject, acts->mFiles->mModel);
            } else if (acts->mScars != NULL) {
                fn_7F2D8754(acts->mScars, 0.0f);
            }
        }
        if (!(acts->mHitKind & 0x0400000800000000LL)) {
            fn_7F1591C8(acts);
        }
        fn_7F115D00(acts, 0x80);
        fn_7F11599C(acts, fn_7F15F298);
        if (!(acts->mHitKind & 0x1000000000000000LL)) {
            fn_7F173570();
        }
    }
}

static Vec4 sFarAway = {1000000.0f, 1000000.0f, 1000000.0f, 0.0f};

/* He is out of the world until his squad wants him again: mObey says when. */
void fn_7F15F298(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x80081C00ULL);
    acts->mTarget.mFlags &= ~0x200;
    if (!(acts->mTraits & 0x200000)) {
        fn_7F115CE4(acts, 0x40000000);
    }
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        fn_7F15A314(acts);
        if (!(acts->mTraits & 0x200000)) {
            ControlSetPosition(acts->mControl, &sFarAway);
            fn_7F159128(acts);
            fn_7F12AB7C(&acts->mTarget, 0);
            if ((acts->mTraits & 0x4000) && acts->xff8_ != NULL) {
                ActorEnd(acts->xff8_);
                acts->xff8_ = NULL;
            }
        }
    }
    if (acts->mObey(acts) < 0) {
        fn_7F115CD4(acts, kTargetOff);
        acts->mBody->mObject->mFlags &= ~0x3000;
        fn_7F115CE4(acts, 0x20000000);
        fn_7F159128(acts);
        acts->mFace->mStars = 1;
    }
}

/* Wakes up and gets on his feet. */
void fn_7F15F3E8(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x1C00);
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        if (acts->mLies == 1) {
            if (acts->mSleepTime > 0) {
                acts->mMotion = acts->mTraits & 0x4000 ? 0x177 : 0x85;
            } else {
                acts->mMotion = 0x84;
            }
        } else {
            if (acts->mSleepTime > 0) {
                acts->mMotion = 0x87;
            } else {
                acts->mMotion = 0x86;
            }
        }
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 60, 6);
        fn_7F12AB7C(&acts->mTarget, 0);
        acts->mFace->mStars = 3;
        fn_7F159128(acts);
        fn_7F12A928(acts, 0, 0x40000000);
    }
    switch (acts->mMotion) {
    case 0x85:
    case 0x177:
        if (time < 224) {
            fn_7F115CE4(acts, 0x80000);
        }
        break;
    case 0x84:
        if (time < 98) {
            fn_7F115CE4(acts, 0x80000);
        }
        break;
    case 0x87:
        if (time < 127) {
            fn_7F115CE4(acts, 0x80000);
        }
        break;
    case 0x86:
        if (time < 80) {
            fn_7F115CE4(acts, 0x80000);
        }
        break;
    }
    if (fn_7F158D8C(acts)) {
        acts->mLife = 0;
        fn_7F11599C(acts, fn_7F15E1C4);
    } else if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        if (acts->mWake <= 0) {
            acts->xf4c_ = 2;
        }
        fn_7F12C090(acts);
        fn_7F11599C(acts, fn_7F1263C4);
        acts->mFace->mStars = 1;
    } else {
        fn_7F115CE4(acts, 0x100000);
    }
}

/* Is blinded (a guess) until mCheck finds something else, or for ten seconds. */
void fn_7F15F644(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x1001);
    if (time == 0) {
        fn_7F125F38(acts, 0, 0x94, 0, ALL_BONES, 40, 3);
        acts->mFace->mStars = 6;
        fn_7F12A928(acts, 0, 0x800D);
    }
    if (time == 12) {
        fn_7F12ED30(acts, 3, 3);
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 1;
        fn_7F12A928(acts, 0, 0x40000000);
        return;
    }
    if (fn_7F158D8C(acts)) {
        acts->mLife = 0;
        fn_7F11599C(acts, fn_7F15E1C4);
        return;
    }
    if (time > 600) {
        acts->xf4c_ = 1;
        acts->mFace->mStars = 1;
        fn_7F11599C(acts, fn_7F1263C4);
        fn_7F12A928(acts, 0, 0x40000000);
    }
}

/* Suffers from gas (a guess). */
void fn_7F15F780(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x1009);
    if (time < 30) {
        fn_7F115D00(acts, 0x800);
    }
    if (time == 0) {
        if (acts->mNumbers[0] != acts->mMotion || fn_7F1738C8(acts->mBody->mMotion->mLayers) > 60) {
            fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
        }
        acts->mFace->mStars = 3;
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 1;
        return;
    }
    if (time > 90 && MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        acts->mFace->mStars = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    }
}

void fn_7F15F898(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x1009);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
        acts->mFace->mStars = 3;
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 1;
        return;
    }
    if (time > 180) {
        acts->xf4c_ = 1;
        acts->mFace->mStars = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    }
}

/* Is hit in an arm or leg: blood, and the wound is noted. */
#define WOUND(acts, wound)                                                                  \
    (acts)->xf0e_ |= (wound);                                                               \
    fn_7F15A1CC(acts);                                                                      \
    fn_7F15932C(acts, 0, 2);                                                                \
    fn_7F2D8350((acts)->mScars, (acts)->mHitPart, &(acts)->mHitTarget->x80_, 90.0f)

/* Staggers from a hit. */
void fn_7F15F95C(WatcherActs* acts, s32 time) {
    Vec4 at;
    s32 sound, yaw;

    fn_7F115CE4(acts, 0x1009);
    fn_7F115D00(acts, 0x800);
    if (acts->mFlagsBefore & 0x80000) {
        fn_7F115CE4(acts, 0x80000);
    }
    if (acts->mTraits & 0x800) {
        fn_7F115CE4(acts, 0x800);
    }
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        HEAL(acts);
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
        switch (acts->mMotion) {
        case 0xC4:
            WOUND(acts, kHurtArm1);
            break;
        case 0xAF:
            WOUND(acts, kHurtArm2);
            break;
        case 0xC5:
            WOUND(acts, kHurtLeg1);
            break;
        case 0xB0:
            WOUND(acts, kHurtLeg2);
            break;
        case 0x88:
        case 0x89:
        case 0xEF:
            MatrixReadPlace(&acts->mBody->mObject->mParts[12].mMatrix, &at);        /* nobody uses it */
            break;
        }
        acts->mFace->mStars = 3;
        sound = VOICE(acts) + 0x100;
        if (acts->xf0c_ != 15 && acts->mMotion != 0x89) {
            sound = fn_7F173B30(4) + 0x100;
        }
        if (acts->mTraits & 0x40000000) {
            sound = 0x752;
        }
        SoundPlayAt(sound, &acts->mControl->mPosition, 1);
        NoiseMake(8, &acts->mControl->mPosition, acts->mControl->mMapBit);
    }
    switch (acts->mMotion) {
    case 0x88:
    case 0x89:
    case 0xEF:
        if (time < 14) {
            fn_7F115CE4(acts, 0x1000000000LL);
        }
        if (time < 4) {
            yaw = VecYaw(&acts->mHitTarget->mDamage->x00_) + 0x800;
            acts->mBody->mFlags |= 1;
            acts->mControl->mStep.x = 64.0f * fn_7F174330(yaw);
            acts->mControl->mStep.z = 64.0f * fn_7F17438C(yaw);
        }
        break;
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 1;
        return;
    }
    if (MOTION_ENDED(acts)) {
        if (acts->mTraits & 8) {
            fn_7F12C108(acts, kHurtLegs);
        }
        if (acts->mTraits & 0x40000) {
            fn_7F12C0EC(acts);
        }
        if (acts->mFaint < 0) {
            acts->mMotion = 0x99;
            acts->mLies = 1;
            fn_7F11599C(acts, fn_7F15D05C);
        } else {
            acts->xf4c_ = 1;
            acts->mFace->mStars = 1;
            acts->mMotion = 0;
            fn_7F11599C(acts, fn_7F1263C4);
        }
    }
}

/* Is pushed aside. */
void fn_7F15FDFC(WatcherActs* acts, s32 time) {
    s32 yaw;

    fn_7F115CE4(acts, 0x1009);
    if (time < 12) {
        fn_7F115CE4(acts, 0x200000000000LL);
    }
    fn_7F115D00(acts, 0x800);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
        acts->mFace->mStars = 3;
        SoundPlayAt(acts->mTraits & 0x40000000 ? 0x74C : VOICE(acts) + 0x100, &acts->mControl->mPosition, 1);
        NoiseMake(8, &acts->mControl->mPosition, acts->mControl->mMapBit);
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 1;
        return;
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        acts->mFace->mStars = 1;
        acts->mMotion = 0;
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (time < 4) {
        yaw = fn_7F17427C(&acts->mControl->mPosition, &acts->mHitTarget->x80_) + 0x100;
        acts->mBody->mFlags |= 1;
        acts->mControl->mStep.x = 64.0f * fn_7F174330(yaw);
        acts->mControl->mStep.z = 64.0f * fn_7F17438C(yaw);
    }
}

/* Is gone at once, his body stays for a moment. */
void fn_7F15FFB8(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x80C00);
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        fn_7F15A298(acts);
        fn_7F125F38(acts, 0, 8, 0, ALL_BONES, 40, 4);
        fn_7F12A928(acts, 0, 0x40000000);
        fn_7F12C090(acts);
    }
    if (time > 15) {
        acts->xf4c_ = 1;
        LEAVE_BODY(acts);
        fn_7F115D00(acts, 0x80);
        fn_7F022060();
        fn_7F11599C(acts, fn_7F15F298);
    }
}

/* One who sleeps or is stunned and isn't needed (fn_7F12928C): he is gone after half a second, or three. */
void fn_7F1600D0(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x80081C00ULL);
    if (acts->mLies != 2) {
        fn_7F115CE4(acts, 0x8000);
    }
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        fn_7F15A298(acts);
        if (acts->mLies == 1) {
            fn_7F115B94(acts, 0, kMotionLiesOnBack, 0, ALL_BONES, 40);
        } else if (acts->mLies == 2) {
            fn_7F115B94(acts, 0, kMotionLiesOnSomething, 0, ALL_BONES, 40);
        } else {
            fn_7F115B94(acts, 0, kMotionLies, 0, ALL_BONES, 40);
        }
        acts->mFace->mStars = 4;
        fn_7F12C090(acts);
    }
    if ((fn_7F170398() & 0x40000 && time > 180) || (!(fn_7F170398() & 0x40000) && time > 30)) {
        acts->mLife = 0;
        acts->xf4c_ = 1;
        fn_7F12A928(acts, 0, 0x40000000);
        LEAVE_BODY(acts);
        fn_7F115D00(acts, 0x80);
        if (acts->mTraits & 0x800000) {
            fn_7F022060();
        }
        if (*acts->mWorkFlags2 & 0x2000) {
            fn_7F14B18C(&acts->mPocket, &acts->mControl->mPosition, *acts->mWorkFlags1, 1.0f);
            acts->mPocket.x20_ = 1;
        }
        fn_7F11599C(acts, fn_7F15F298);
    }
}

/* What fn_7F163C2C orders. 1: he does it, -1: he is back in the world. */
s32 fn_7F1602E0(WatcherActs* acts) {
    switch (acts->mOrders) {
    case 1:
        fn_7F11599C(acts, fn_7F15ECE4);
        return 1;
    case 4:
        acts->mFaint = 0;
        fn_7F11599C(acts, fn_7F15C8D4);
        return 1;
    case 3:
        fn_7F12C090(acts);
        fn_7F12A928(acts, 0, 0x40000000);
        fn_7F10574C(acts->mControl->mMap, (BoxWatch*)(acts->mControl + 1));     /* it lies behind the control */
        fn_7F115D00(acts, 0x80);
        if (acts->mTraits & 0x800000) {
            fn_7F022060();
        }
        fn_7F11599C(acts, fn_7F15F298);
        fn_7F115B94(acts, 0, kMotionLiesOnBack, 0, ALL_BONES, 40);
        return 1;
    case 2:
        fn_7F11599C(acts, fn_7F1263C4);
        return -1;
    }
    return 0;
}

static s32 fn_7F1603F8(WatcherActs* acts) {
    return 0;
}

/* What a hit in one of his parts does: head, chest and hips, then arms and legs, then the box around the middle (guesses).
 * 1: he does something else now. */
static s32 fn_7F160400(WatcherActs* acts) {
    s32 n;
    Target* target;
    HitPlace* place;
    u64 kind;

    target = acts->mTargets2;
    place = lbl_7F47C448.mLists[1];
    n = fn_7F15A3CC(target, 3);
    if (n >= 0) {
        target += n;
        place += n;
        kind = target->mKind;
        acts->mHitKind = kind;
        acts->mHitPart = place->mPart;
        target->mKind = 0;
        acts->mHitTarget = target;
        target->mHit = 0;
        if (kind & 2) {
            acts->mWake -= 3000;
            acts->xf14_[5]++;
            fn_7F12BFFC(acts->mBody, acts->mHitPart, &acts->mHitTarget->x80_);
            acts->mJerk = 6;
            acts->mFlags |= 0x800000800LL;
            SoundPlayAt(0x86, &acts->mControl->mPosition, 1);
            return 0;
        } else if (kind & 0x2002000) {
            fn_7F1603F8(acts);
            acts->mLife -= 1500;
            if (kind & 0x2000) {
                SoundPlayAt(0xE2, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_katana_01"), 0);
            } else {
                SoundPlayAt(0xE2, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_katana_02"), 0);
            }
            if (acts->mLife <= 0) {
                fn_7F159390(acts);
                acts->mMotion = 0xAC;
                acts->mLies = 0;
                fn_7F11599C(acts, fn_7F15D05C);
            } else {
                acts->mMotion = fn_7F1262FC(acts);
                fn_7F11599C(acts, fn_7F15F95C);
            }
            return 1;
        } else if (kind & 0x1000000) {
            acts->mFaint -= 6;
            SoundPlayAt(0xE4, &acts->mControl->mPosition, 1);
            NewPadVibrationTimed(NameHash("rai_katana_03"), 0);
            if (acts->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                fn_7F11599C(acts, fn_7F15D05C);
            } else {
                acts->mMotion = fn_7F1262E4(acts);
                fn_7F11599C(acts, fn_7F15F95C);
            }
            return 1;
        } else if (kind & 0x80000000000LL) {
            acts->mFlags |= 0x8000000800LL;
            acts->mJerk = 6;
            return 0;
        } else if (kind & 0x10000000000000LL) {
            fn_7F11599C(acts, fn_7F15F644);
        } else if (kind & 0x10000000000LL) {
            if (n == 2) {
                acts->mFaint -= 100;
                acts->mLies = 0;
                acts->mMotion = 0xAE;
                fn_7F11599C(acts, fn_7F15D05C);
                if (gWeaponFlags[SnakeStance()] & 0x30000) {
                    SoundPlayAt(0x88, &acts->mControl->mPosition, 1);
                    NewPadVibrationTimed(NameHash("rai_punch_02"), 0);
                } else {
                    SoundPlayAt(0x34, &acts->mControl->mPosition, 1);
                    NewPadVibrationTimed(NameHash("rai_punch_01"), 0);
                }
            } else {
                if (gWeaponFlags[SnakeStance()] & 0x30000) {
                    SoundPlayAt(0x88, &acts->mControl->mPosition, 1);
                    NewPadVibrationTimed(NameHash("rai_punch_01"), 0);
                    acts->mFaint -= 100;
                } else if (gWeaponFlags[SnakeStance()] & 0x40000) {
                    SoundPlayAt(0x88, &acts->mControl->mPosition, 1);
                    NewPadVibrationTimed(NameHash("rai_punch_02"), 0);
                    acts->mFaint -= 100;
                } else {
                    SoundPlayAt(0x34, &acts->mControl->mPosition, 1);
                    NewPadVibrationTimed(NameHash("rai_punch_01"), 0);
                    acts->mFaint -= 1;
                }
                if (acts->mFaint < 0) {
                    acts->mMotion = 0x99;
                    acts->mLies = 1;
                    acts->mFlags |= 0x800;
                    fn_7F11599C(acts, fn_7F15D05C);
                } else {
                    acts->mMotion = 0x89;
                    fn_7F11599C(acts, fn_7F15F95C);
                }
            }
            return 1;
        } else if (kind & 0x20000000000LL) {
            if (gWeaponFlags[SnakeStance()] & 0x40000) {
                acts->mFaint -= 100;
                SoundPlayAt(0x88, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_punch_02"), 0);
            } else {
                acts->mFaint -= 1;
                SoundPlayAt(0x34, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_punch_01"), 0);
            }
            if (n == 2) {
                acts->mFaint -= 100;
                acts->mLies = 0;
                acts->mMotion = 0xAE;
                fn_7F11599C(acts, fn_7F15D05C);
            } else if (acts->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                fn_7F11599C(acts, fn_7F15D05C);
            } else {
                acts->mMotion = fn_7F1262E4(acts);
                fn_7F11599C(acts, fn_7F15F95C);
            }
            return 1;
        } else if (kind & 0x10000000) {
            if (n == 2) {
                acts->mFaint -= 100;
            } else {
                acts->mFaint -= 1;
            }
            SoundPlayAt(0x35, &acts->mControl->mPosition, 1);
            NewPadVibrationTimed(NameHash("rai_kick_02"), 0);
            if (acts->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                fn_7F11599C(acts, fn_7F15D05C);
            } else {
                acts->mMotion = 0x89;
                fn_7F11599C(acts, fn_7F15F95C);
            }
        } else if (kind & 0x200000000LL) {
            if ((gWeaponFlags[SnakeStance()] & 0x80000) && !(gSnakeStatus & 0x10000000000000LL)) {
                acts->mFaint -= 10;
                SoundPlayAt(0x35, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_punch_03"), 0);
            } else {
                if (n == 2) {
                    acts->mFaint -= 100;
                } else {
                    acts->mFaint -= 3;
                }
                SoundPlayAt(0x35, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_kick_02"), 0);
            }
            PSVEC4Subtract(&acts->mControl->mPosition, &acts->mHitFrom, acts->mHitTarget->mDamage);
            acts->mMotion = 0x80;
            acts->mLies = 0;
            fn_7F11599C(acts, fn_7F15D470);
            return 1;
        } else {
            if (n == 0) {
                if (acts->xf1c_[0] > 0) {
                    acts->xf1c_[0]--;
                    fn_7F159138(acts);
                    acts->mFlags |= 0x8000000800LL;
                    acts->mJerk = 6;
                    return 0;
                }
            } else if (acts->xf1c_[1] > 0) {
                acts->xf1c_[1]--;
                fn_7F159138(acts);
                acts->mFlags |= 0x8000000800LL;
                acts->mJerk = 6;
                return 0;
            }
            acts->mLife = 0;
            acts->xf14_[1]++;
            acts->mMotion = place->mMotion;
            acts->mLies = place->mLies;
            if (n == 0) {
                fn_7F159298(acts, 12, &acts->mHitTarget->x80_);
            }
            if (n == 1 && (kind & BULLET_KINDS)) {
                fn_7F115D00(acts, 0x1000);
            }
            if (kind & BULLET_KINDS) {
                fn_7F2D8350(acts->mScars, acts->mHitPart, &acts->mHitTarget->x80_, 90.0f);
            }
            if (acts->mLife <= 0) {
                fn_7F15932C(acts, 1, 17);
                fn_7F15A1CC(acts);
            }
            if (fn_7F158A98(acts)) {
                fn_7F11599C(acts, fn_7F15DA00);
            } else {
                fn_7F11599C(acts, fn_7F15D05C);
            }
            return 1;
        }
    }

    target = acts->mTargets3;
    place = lbl_7F47C448.mLists[2];
    n = fn_7F15A3CC(target, 8);
    if (n >= 0) {
        target += n;
        place += n;
        kind = target->mKind;
        acts->mHitKind = kind;
        acts->mHitPart = place->mPart;
        acts->mHitTarget = target;
        target->mKind = 0;
        target->mHit = 0;
        if (kind & 2) {
            acts->mWake -= 500;
            acts->xf14_[6]++;
            fn_7F12BFFC(acts->mBody, acts->mHitPart, &acts->mHitTarget->x80_);
            acts->mJerk = 6;
            acts->mFlags |= 0x800000800LL;
            SoundPlayAt(0x86, &acts->mControl->mPosition, 1);
            return 0;
        } else if (kind & 0x80000000000LL) {
            acts->mFlags |= 0x8000000800LL;
            acts->mJerk = 6;
            return 0;
        } else if (kind & 0x10000000000LL) {
            if (gWeaponFlags[SnakeStance()] & 0x30000) {
                SoundPlayAt(0x88, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_punch_01"), 0);
                acts->mFaint -= 2;
            } else if (gWeaponFlags[SnakeStance()] & 0x40000) {
                SoundPlayAt(0x88, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_punch_02"), 0);
                acts->mFaint -= 3;
            } else {
                SoundPlayAt(0x34, &acts->mControl->mPosition, 0);
                NewPadVibrationTimed(NameHash("rai_punch_01"), 0);
                acts->mFaint -= 1;
            }
            if (acts->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                fn_7F11599C(acts, fn_7F15D05C);
            } else {
                acts->mMotion = 0x89;
                fn_7F11599C(acts, fn_7F15F95C);
            }
            return 1;
        } else if (kind & 0x20000000000LL) {
            if (gWeaponFlags[SnakeStance()] & 0x40000) {
                SoundPlayAt(0x88, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_punch_02"), 0);
                acts->mFaint -= 3;
            } else {
                acts->mFaint -= 1;
                SoundPlayAt(0x34, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_punch_01"), 0);
            }
            if (acts->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                fn_7F11599C(acts, fn_7F15D05C);
            } else {
                acts->mMotion = fn_7F1262E4(acts);
                fn_7F11599C(acts, fn_7F15F95C);
            }
            return 1;
        } else if (kind & 0x10000000) {
            SoundPlayAt(0x35, &acts->mControl->mPosition, 1);
            NewPadVibrationTimed(NameHash("rai_kick_02"), 0);
            acts->mFaint -= 1;
            if (acts->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                fn_7F11599C(acts, fn_7F15D05C);
            } else {
                acts->mMotion = 0x89;
                fn_7F11599C(acts, fn_7F15F95C);
            }
        } else if (kind & 0x200000000LL) {
            if ((gWeaponFlags[SnakeStance()] & 0x80000) && !(gSnakeStatus & 0x10000000000000LL)) {
                acts->mFaint -= 10;
                SoundPlayAt(0xC1, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_punch_03"), 0);
            } else {
                acts->mFaint -= 3;
                SoundPlayAt(0x35, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_kick_02"), 0);
            }
            acts->mMotion = 0x80;
            acts->mLies = 0;
            fn_7F11599C(acts, fn_7F15D470);
            return 1;
        } else if (kind & 0x2002000) {
            fn_7F1603F8(acts);
            acts->mLife -= 1500;
            if (kind & 0x2000) {
                SoundPlayAt(0xE2, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_katana_01"), 0);
            } else {
                SoundPlayAt(0xE2, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_katana_02"), 0);
            }
            if (acts->mLife <= 0) {
                fn_7F159390(acts);
                acts->mMotion = 0xAC;
                acts->mLies = 0;
                fn_7F11599C(acts, fn_7F15D05C);
            } else {
                acts->mMotion = fn_7F1262FC(acts);
                fn_7F11599C(acts, fn_7F15F95C);
            }
            return 1;
        } else if (kind & 0x1000000) {
            acts->mFaint -= 6;
            SoundPlayAt(0xE4, &acts->mControl->mPosition, 1);
            NewPadVibrationTimed(NameHash("rai_katana_03"), 0);
            if (acts->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                fn_7F11599C(acts, fn_7F15D05C);
            } else {
                acts->mMotion = fn_7F1262E4(acts);
                fn_7F11599C(acts, fn_7F15F95C);
            }
            return 1;
        } else if (kind & BULLET_KINDS) {
            if (acts->xf1c_[2] > 0) {
                acts->xf1c_[2]--;
                fn_7F159138(acts);
                acts->mFlags |= 0x8000000800LL;
                acts->mJerk = 6;
                return 0;
            }
            acts->xf14_[2]++;
            acts->mMotion = place->mMotion;
            acts->xf0c_ += 16;
            if (acts->mTraits & 0x80) {
                acts->mLife -= 1000;
            } else {
                acts->mLife -= 500;
            }
            if (acts->mLife <= 0) {
                fn_7F15932C(acts, 1, 17);
                fn_7F15A1CC(acts);
                if (fn_7F158A98(acts)) {
                    fn_7F11599C(acts, fn_7F15DA00);
                } else {
                    HitPlace* fall = lbl_7F47C448.mLists[4];

                    fall += gFrames % 5;
                    acts->mMotion = fall->mMotion;
                    acts->mLies = fall->mLies;
                    fn_7F11599C(acts, fn_7F15D05C);
                }
                return 1;
            }
            if ((n == 4 || n == 5) && (acts->xf0e_ & kHurtLeg2) && !(acts->xf0e_ & kHurtLeg1)) {
                acts->xf0e_ |= kHurtLeg1;
                acts->mMotion = 0xB1;
                acts->mLies = 1;
                if (acts->mLife <= 0) {
                    fn_7F15932C(acts, 1, 17);
                    fn_7F15A1CC(acts);
                }
                fn_7F11599C(acts, fn_7F15D05C);
                return 1;
            }
            if ((n == 6 || n == 7) && (acts->xf0e_ & kHurtLeg1) && !(acts->xf0e_ & kHurtLeg2)) {
                acts->xf0e_ |= kHurtLeg2;
                acts->mMotion = 0xB1;
                acts->mLies = 1;
                if (acts->mLife <= 0) {
                    fn_7F15932C(acts, 1, 17);
                    fn_7F15A1CC(acts);
                }
                fn_7F11599C(acts, fn_7F15D05C);
                return 1;
            }
            if ((n == 0 || n == 1) && (acts->xf0e_ & kHurtArm2) && !(acts->xf0e_ & kHurtArm1)) {
                acts->mLife = 0;
                acts->xf0e_ |= kHurtArm1;
                acts->mMotion = 0x7D;
                acts->mLies = 1;
                if (acts->mLife <= 0) {
                    fn_7F15932C(acts, 1, 17);
                    fn_7F15A1CC(acts);
                }
                fn_7F11599C(acts, fn_7F15D05C);
                return 1;
            }
            if ((n == 2 || n == 3) && (acts->xf0e_ & kHurtArm1) && !(acts->xf0e_ & kHurtArm2)) {
                acts->mLife = 0;
                acts->xf0e_ |= kHurtArm2;
                acts->mMotion = 0x7D;
                acts->mLies = 1;
                if (acts->mLife <= 0) {
                    fn_7F15932C(acts, 1, 17);
                    fn_7F15A1CC(acts);
                }
                fn_7F11599C(acts, fn_7F15D05C);
                return 1;
            }
            if (acts->xf0c_ > 32) {
                acts->mMotion = 0x7D;
                acts->mLies = 1;
                fn_7F11599C(acts, fn_7F15D05C);
                return 1;
            }
            fn_7F11599C(acts, fn_7F15F95C);
            return 1;
        }
    }

    target = acts->mTargets4;
    place = lbl_7F47C448.mLists[3];
    n = fn_7F15A3CC(target, 1);
    if (n >= 0) {
        target += n;
        place += n;
        kind = target->mKind;
        acts->mHitKind = kind;
        acts->mHitPart = place->mPart;
        acts->mHitTarget = target;
        target->mKind = 0;
        target->mHit = 0;
        if (kind & 2) {
            acts->mWake -= 1000;
            acts->xf14_[7]++;
            fn_7F12BFFC(acts->mBody, acts->mHitPart, &acts->mHitTarget->x80_);
            acts->mFlags |= 0x800000800LL;
            acts->mJerk = 6;
            SoundPlayAt(0x86, &acts->mControl->mPosition, 1);
            return 0;
        } else if (kind & 0x2000000000000LL) {
            acts->mFlags |= 0x8000000800LL;
            acts->mJerk = 6;
            return 0;
        } else if (kind & 0x80000000000LL) {
            acts->mFlags |= 0x8000000800LL;
            acts->mJerk = 6;
            return 0;
        } else if (kind & 0x10000000000000LL) {
            fn_7F11599C(acts, fn_7F15F644);
        } else if (kind & 0x10000000000LL) {
            if (gWeaponFlags[SnakeStance()] & 0x30000) {
                SoundPlayAt(0x88, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_punch_01"), 0);
                acts->mFaint -= 2;
            } else if (gWeaponFlags[SnakeStance()] & 0x40000) {
                SoundPlayAt(0x88, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_punch_02"), 0);
                acts->mFaint -= 3;
            } else {
                SoundPlayAt(0x34, &acts->mControl->mPosition, 0);
                NewPadVibrationTimed(NameHash("rai_punch_01"), 0);
                acts->mFaint -= 1;
            }
            if (acts->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                fn_7F11599C(acts, fn_7F15D05C);
            } else {
                acts->mMotion = 0x89;
                fn_7F11599C(acts, fn_7F15F95C);
            }
            return 1;
        } else if (kind & 0x20000000000LL) {
            if (gWeaponFlags[SnakeStance()] & 0x40000) {
                SoundPlayAt(0x88, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_punch_02"), 0);
                acts->mFaint -= 3;
            } else {
                acts->mFaint -= 1;
                SoundPlayAt(0x34, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_punch_01"), 0);
            }
            if (acts->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                fn_7F11599C(acts, fn_7F15D05C);
            } else {
                acts->mMotion = fn_7F1262E4(acts);
                fn_7F11599C(acts, fn_7F15F95C);
            }
            return 1;
        } else if (kind & 0x10000000) {
            SoundPlayAt(0x35, &acts->mControl->mPosition, 1);
            NewPadVibrationTimed(NameHash("rai_kick_02"), 0);
            acts->mFaint -= 1;
            if (acts->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                fn_7F11599C(acts, fn_7F15D05C);
            } else {
                acts->mMotion = 0x89;
                fn_7F11599C(acts, fn_7F15F95C);
            }
        } else if (kind & 0x200000000LL) {
            if ((gWeaponFlags[SnakeStance()] & 0x80000) && !(gSnakeStatus & 0x10000000000000LL)) {
                acts->mFaint -= 10;
                SoundPlayAt(0xC1, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_punch_03"), 0);
            } else {
                acts->mFaint -= 3;
                SoundPlayAt(0x35, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_kick_02"), 0);
            }
            acts->mMotion = 0x80;
            acts->mLies = 0;
            fn_7F11599C(acts, fn_7F15D470);
            return 1;
        } else if (kind & 0x2002000) {
            fn_7F1603F8(acts);
            acts->mLife -= 1500;
            if (kind & 0x2000) {
                SoundPlayAt(0xE2, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_katana_01"), 0);
            } else {
                SoundPlayAt(0xE2, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_katana_02"), 0);
            }
            if (acts->mLife <= 0) {
                fn_7F159390(acts);
                acts->mMotion = 0xAC;
                acts->mLies = 0;
                fn_7F11599C(acts, fn_7F15D05C);
            } else {
                acts->mMotion = fn_7F1262FC(acts);
                fn_7F11599C(acts, fn_7F15F95C);
            }
            return 1;
        } else if (kind & 0x1000000) {
            acts->mFaint -= 6;
            SoundPlayAt(0xE4, &acts->mControl->mPosition, 1);
            NewPadVibrationTimed(NameHash("rai_katana_03"), 0);
            if (acts->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                fn_7F11599C(acts, fn_7F15D05C);
            } else {
                acts->mMotion = fn_7F1262E4(acts);
                fn_7F11599C(acts, fn_7F15F95C);
            }
            return 1;
        } else if (kind & BULLET_KINDS) {
            if (acts->xf1c_[1] > 0) {
                acts->xf1c_[1]--;
                fn_7F159138(acts);
                acts->mFlags |= 0x8000000800LL;
                acts->mJerk = 6;
                return 0;
            }
            acts->mLife -= 1000;
            acts->xf14_[3]++;
            fn_7F115D00(acts, 0x1000);
            if (acts->mLife <= 0) {
                fn_7F15932C(acts, 1, 17);
                fn_7F15A1CC(acts);
                if (fn_7F158A98(acts)) {
                    fn_7F11599C(acts, fn_7F15DA00);
                } else {
                    HitPlace* fall = lbl_7F47C448.mLists[4];

                    fall += gFrames % 5;
                    acts->mMotion = fall->mMotion;
                    acts->mLies = fall->mLies;
                    fn_7F11599C(acts, fn_7F15D05C);
                }
            } else {
                if (acts->mMotion == 0x71) {
                    acts->mMotion = fn_7F1262FC(acts);
                } else if (acts->mMotion == fn_7F1262FC(acts)) {
                    acts->mMotion = 0x70;
                } else {
                    acts->mMotion = 0x71;
                }
                fn_7F11599C(acts, fn_7F15F95C);
            }
        } else {
            acts->mLife -= 3000;
            acts->mMotion = 0x7E;
            acts->mLies = 1;
            fn_7F11599C(acts, fn_7F15D470);
        }
        return 1;
    }
    return 0;
}

/* Looks at everything that hit or touched him. 1: he does something else now. */
s32 fn_7F162058(WatcherActs* acts) {
    Target* target;
    u64 kind;

    if (fn_7F158D8C(acts)) {
        fn_7F115D00(acts, 0x100);
        acts->mLife = 0;
        fn_7F11599C(acts, fn_7F15E1C4);
        return 1;
    }
    if (acts->xf08_ < 0) {
        acts->mMotion = 0x92;
        acts->mLies = 0;
        acts->mLife = 0;
        fn_7F11599C(acts, fn_7F15EE20);
        acts->mFlags |= 0x400000000800LL;
        fn_7F15A348(acts);
        return 1;
    }
    if (fn_7F160400(acts)) {
        fn_7F115CE4(acts, 0x800);
        fn_7F15A348(acts);
        return 1;
    }
    target = &acts->mTarget;
    if (target->mHit & 1) {
        kind = target->mKind;
        acts->mHitKind = kind;
        acts->mHitTarget = target;
        fn_7F15A348(acts);
        target->mKind = 0;
        fn_7F115CE4(acts, 0x800);
        if (kind & 2) {
            acts->mWake -= 1000;
            acts->xf14_[7]++;
            fn_7F12BFFC(acts->mBody, acts->mHitPart, &acts->mHitTarget->x80_);
            acts->mFlags |= 0x800000800LL;
            acts->mJerk = 6;
            SoundPlayAt(0x86, &acts->mControl->mPosition, 1);
            return 0;
        } else if (kind & 0x2000000000000LL) {
            acts->mFlags |= 0x8000000800LL;
            acts->mJerk = 6;
            return 0;
        } else if (kind & 0x80000000000LL) {
            acts->mFlags |= 0x8000000800LL;
            acts->mJerk = 6;
            return 0;
        } else if (kind & 0x10000000000000LL) {
            fn_7F11599C(acts, fn_7F15F644);
        } else if (kind & BULLET_KINDS) {
            if (acts->xf1c_[1] > 0) {
                acts->xf1c_[1]--;
                fn_7F159138(acts);
                acts->mFlags |= 0x8000000800LL;
                acts->mJerk = 6;
                return 0;
            }
            fn_7F115D00(acts, 0x1000);
            acts->xf14_[3]++;
            acts->mLife -= 1000;
            if (acts->mLife <= 0) {
                if (fn_7F158A98(acts)) {
                    fn_7F11599C(acts, fn_7F15DA00);
                } else {
                    HitPlace* fall = lbl_7F47C448.mLists[4];

                    fall += gFrames % 5;
                    acts->mMotion = fall->mMotion;
                    acts->mLies = fall->mLies;
                    if (acts->mLife <= 0) {
                        fn_7F15932C(acts, 1, 17);
                        fn_7F15A1CC(acts);
                    }
                    fn_7F11599C(acts, fn_7F15D05C);
                }
            } else {
                if (acts->mMotion == 0x71) {
                    acts->mMotion = fn_7F1262FC(acts);
                } else if (acts->mMotion == fn_7F1262FC(acts)) {
                    acts->mMotion = 0x70;
                } else {
                    acts->mMotion = 0x71;
                }
                fn_7F11599C(acts, fn_7F15F95C);
            }
        } else if (kind & 0x203E0) {
            acts->mLife -= 3000;
            acts->mMotion = acts->mControl->mRotation.y % 2 ? kMotionThrownBack : kMotionThrown;
            acts->mLies = 1;
            fn_7F11599C(acts, fn_7F15D470);
        } else if (kind & 0x800) {
            if ((acts->mTraits & 0x20) || (*acts->mWorkFlags2 & 0x2000)) {
                acts->mFaint -= 3;
            } else {
                acts->mFaint = 0;
            }
            acts->mMotion = 0x96;
            acts->mLies = 0;
            if (*acts->mWorkFlags2 & 0x2000) {
                s32 frames = fn_7F173B30(20) + 60;
                s32 times = rand() % 8 + 1;

                acts->mSleepTime = times * frames;
            }
            fn_7F11599C(acts, fn_7F15D05C);
        } else if (kind & 0x400000000000000LL) {
            acts->mLife -= 500;
            if (acts->mLife <= 0) {
                acts->mMotion = 0x73;
                acts->mLies = 0;
                fn_7F11599C(acts, fn_7F15D05C);
            } else {
                acts->mMotion = 0x97;
                fn_7F11599C(acts, fn_7F15F780);
            }
        } else if (kind & 0x80000000000000LL) {
            acts->mMotion = 0x97;
            fn_7F11599C(acts, fn_7F15F780);
        } else if (kind & 0x4000) {
            acts->mMotion = 0x97;
            fn_7F11599C(acts, fn_7F15F780);
        } else if (kind & 0x400000000000LL) {
            acts->mMotion = acts->mTraits & 0x4000 ? 0x176 : 0x95;
            fn_7F11599C(acts, fn_7F15F898);
        } else if (kind & 0x10000000000LL) {
            if (gWeaponFlags[SnakeStance()] & 0x30000) {
                SoundPlayAt(0x88, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_punch_01"), 0);
                acts->mFaint -= 2;
            } else if (gWeaponFlags[SnakeStance()] & 0x40000) {
                SoundPlayAt(0x88, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_punch_02"), 0);
                acts->mFaint -= 3;
            } else {
                SoundPlayAt(0x34, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_punch_01"), 0);
                acts->mFaint -= 1;
            }
            if (acts->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                fn_7F11599C(acts, fn_7F15D05C);
            } else {
                acts->mMotion = 0x89;
                fn_7F11599C(acts, fn_7F15F95C);
            }
        } else if (kind & 0x20000000000LL) {
            if (gWeaponFlags[SnakeStance()] & 0x40000) {
                SoundPlayAt(0x88, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_punch_02"), 0);
                acts->mFaint -= 3;
            } else {
                acts->mFaint -= 1;
                SoundPlayAt(0x34, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_punch_01"), 0);
            }
            if (acts->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                fn_7F11599C(acts, fn_7F15D05C);
            } else {
                acts->mMotion = fn_7F1262E4(acts);
                fn_7F11599C(acts, fn_7F15F95C);
            }
        } else if (kind & 0x10000000) {
            SoundPlayAt(0x35, &acts->mControl->mPosition, 1);
            NewPadVibrationTimed(NameHash("rai_kick_02"), 0);
            acts->mFaint -= 1;
            if (acts->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                fn_7F11599C(acts, fn_7F15D05C);
            } else {
                acts->mMotion = 0x89;
                fn_7F11599C(acts, fn_7F15F95C);
            }
        } else if (kind & 0x200000000LL) {
            if ((gWeaponFlags[SnakeStance()] & 0x80000) && !(gSnakeStatus & 0x10000000000000LL)) {
                acts->mFaint -= 10;
                SoundPlayAt(0xC1, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_punch_03"), 0);
            } else {
                acts->mFaint -= 3;
                SoundPlayAt(0x35, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_kick_02"), 0);
            }
            PSVEC4Subtract(&acts->mControl->mPosition, &acts->mHitFrom, acts->mHitTarget->mDamage);
            acts->mMotion = 0x80;
            acts->mLies = 0;
            fn_7F11599C(acts, fn_7F15D470);
        } else if (kind & 0x40000000000000LL) {
            acts->mFaint -= 3;
            acts->mMotion = 0x80;
            acts->mLies = 0;
            fn_7F11599C(acts, fn_7F15D470);
            SoundPlayAt(0x35, &acts->mControl->mPosition, 0);
        } else if (kind & 0x1000000000000LL) {
            NewPadVibrationTimed(NameHash("push"), 0);
            acts->mFaint -= 100;
            acts->mMotion = 0x91;
            acts->mLies = 0;
            fn_7F11599C(acts, fn_7F15D470);
            SoundPlayAt(0x35, &acts->mControl->mPosition, 0);
        } else if (kind & 0x2002000) {
            fn_7F1603F8(acts);
            acts->mLife -= 1500;
            if (kind & 0x2000) {
                SoundPlayAt(0xE2, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_katana_01"), 0);
            } else {
                SoundPlayAt(0xE2, &acts->mControl->mPosition, 1);
                NewPadVibrationTimed(NameHash("rai_katana_02"), 0);
            }
            if (acts->mLife <= 0) {
                acts->mMotion = 0xAC;
                acts->mLies = 0;
                if (acts->mLife <= 0) {
                    fn_7F15932C(acts, 1, 17);
                    fn_7F15A1CC(acts);
                }
                fn_7F11599C(acts, fn_7F15D05C);
            } else {
                acts->mMotion = fn_7F1262FC(acts);
                fn_7F11599C(acts, fn_7F15F95C);
            }
        } else if (kind & 0x1000000) {
            acts->mFaint -= 6;
            SoundPlayAt(0xE4, &acts->mControl->mPosition, 1);
            NewPadVibrationTimed(NameHash("rai_katana_03"), 0);
            if (acts->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                fn_7F11599C(acts, fn_7F15D05C);
            } else {
                acts->mMotion = fn_7F1262E4(acts);
                fn_7F11599C(acts, fn_7F15F95C);
            }
        } else {
            acts->mLife -= 1000;
            if (acts->mLife <= 0) {
                acts->mMotion = 0x73;
                acts->mLies = 0;
                if (acts->mLife <= 0) {
                    fn_7F15932C(acts, 1, 17);
                    fn_7F15A1CC(acts);
                }
                fn_7F11599C(acts, fn_7F15D05C);
            } else {
                acts->mMotion = fn_7F1262FC(acts);
                fn_7F11599C(acts, fn_7F15F95C);
            }
        }
        return 1;
    }
    if (gState->mDifficulty < 30 && !(acts->mTraits & 0x20) && !(*acts->mWorkFlags2 & 0x2000) &&
        !(acts->mFlagsBefore & 0x100000000800LL) && (gGameStatus & 0x20)) {
        acts->mFaint = 0;
        acts->mMotion = 0x96;
        acts->mLies = 0;
        acts->mFlags |= 0x800000000800LL;
        acts->mHitTarget = target;
        fn_7F11599C(acts, fn_7F15D05C);
        return 1;
    }
    if ((acts->mTarget.mHit & 2) && acts->mTouch.mOther != NULL) {              /* somebody takes hold of him */
        if (acts->mTouch.xc_ & 0x1000) {
            fn_7F15A218(acts);
            fn_7F115CE4(acts, 0x800);
            if (*acts->mWorkFlags0 & 0x10) {
                fn_7F11599C(acts, fn_7F15BEE4);
            } else {
                fn_7F11599C(acts, fn_7F15BFDC);
            }
            fn_7F15A2C4(acts);
            return 1;
        }
        if (acts->mTouch.xc_ & 0x8000) {
            fn_7F15A218(acts);
            fn_7F115CE4(acts, 0x800);
            fn_7F11599C(acts, fn_7F15CBD0);
            fn_7F15A2C4(acts);
            return 1;
        }
        acts->mTarget.mHit &= ~2;
        acts->mTouch.mOther = NULL;
    }
    target = &acts->mTouchBox;
    if (target->mHit & 0x80) {
        kind = target->mKind;
        acts->mHitKind = kind;
        acts->mHitTarget = target;
        fn_7F15A348(acts);
        target->mKind = 0;
        fn_7F115CE4(acts, 0x800);
        if (kind & 0x4000000000LL) {
            s32 yaw = fn_7F17427C(&acts->mControl->mPosition, &target->x80_);

            acts->mMotion = AngleBetween(acts->mControl->mTurn.y, yaw) > 0x400 ? kMotionPushedBack : kMotionPushed;
            fn_7F11599C(acts, fn_7F15FDFC);
        }
        return 1;
    }
    if ((acts->mTraits & 0x1000000) && (*acts->mWorkFlags0 & 0x10000)) {
        fn_7F11599C(acts, fn_7F15FFB8);
        acts->mFlags |= 0x800;
        return 1;
    }
    if (acts->mWake < 0) {
        if (gFrames % 2) {
            acts->mMotion = 0x8E;
            acts->mLies = 0;
        } else {
            acts->mMotion = 0x8D;
            acts->mLies = 1;
        }
        fn_7F11599C(acts, fn_7F15CE04);
        acts->mFlags |= 0x400000800LL;
        return 1;
    }
    return 0;
}

/* He lies from the beginning: 1 asleep, 2 stunned, 3 dead; how: 1 on his back, 2 not, 3 on something, 4 dragged or the like (guesses). */
void fn_7F163064(WatcherActs* acts, s32 lies, s32 sleepTime, s32 r6) {
    if (lies == 3) {
        fn_7F115CE4(acts, 0x80081C00ULL);
        fn_7F115CE4(acts, 0x40000000);
        fn_7F11599C(acts, fn_7F15F298);
        return;
    }
    fn_7F115CE4(acts, 0x4000);
    acts->mFace->mStars = 5;
    acts->mSleepTime = sleepTime;
    if (lies == 1) {
        fn_7F12ED30(acts, 2, 2);
        acts->mWake = -1;
    } else {
        fn_7F12ED30(acts, 1, 1);
    }
    switch (r6) {
    case 1:
        acts->mMotion = kMotionLiesOnBack;
        acts->mLies = 1;
        break;
    case 2:
        acts->mMotion = kMotionLies;
        acts->mLies = 0;
        break;
    case 3:
        acts->mMotion = kMotionLiesOnSomething;
        acts->mLies = 2;
        break;
    case 4:
        acts->mTouch.xc_ |= 0x40000;
        fn_7F115B94(acts, 0, 0xE1, 0, ALL_BONES, 0);
        fn_7F11599C(acts, fn_7F15BB28);
        fn_7F115CE4(acts, 0xC00000);
        acts->mControl->mFlags |= 3;
        return;
    }
    fn_7F11599C(acts, fn_7F15EA74);
    fn_7F115B94(acts, 0, acts->mMotion, 0, ALL_BONES, 0);
}

/* From here on: what he thinks while something is done to him. */
static void fn_7F163220(WatcherWork* work) {
    WatcherActs* acts = work->mActs;

    if ((acts->mTouchFlags & 0x20LL) && (work->x32c_ & 0x2000000) && (u32)acts->mTime == 1 && acts->mLife <= 0) {
        fn_7F16DC0C(work);
    }
    if (work->x328_ & 0x10) {
        fn_7F16D914(0xC000031, work);
    }
}

static void fn_7F1632B8(WatcherWork* work) {
    fn_7F163220(work);
    if (work->mActs->xf4c_) {
        if (work->mActs->mLife <= 0) {
            work->x308_ = kStateIsGone;
            work->x30c_ = 3;
        } else if ((work->mActs->xf0e_ & kHurtLegs) == kHurtLegs) {
            work->x308_ = kStateDies;
            work->x30c_ = 1;
        } else {
            if (!(work->mActs->xf0e_ & kHurtAny) && work->mActs->xf4c_ == 2) {
                work->x258_ = 1;
            }
            work->mNoticed |= 0x20;
            work->x30c_ = 1;
        }
        work->x324_ &= ~0x4000;
        work->x314_ = 0;
    } else {
        if (work->mActs->mFlags & 0x4000) {
            work->x258_ = 4;
        }
        work->x314_++;
    }
}

static void fn_7F1633B8(WatcherWork* work) {
    fn_7F163220(work);
    if (work->mActs->xf4c_) {
        fn_7F16EACC(work->x138_);
        if (work->mActs->mLife <= 0) {
            work->x308_ = kStateIsGone;
            work->x30c_ = 3;
        } else {
            work->mNoticed |= 0x20;
            if (!(work->mActs->xf0e_ & kHurtAny)) {
                work->x258_ = 1;
            }
            work->x30c_ = 1;
        }
        work->x324_ &= ~0x4000;
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void fn_7F163470(WatcherWork* work) {
    fn_7F163220(work);
    if (work->mActs->xf4c_) {
        if (work->mActs->mLife <= 0) {
            work->x308_ = kStateIsGone;
            work->x30c_ = 3;
        } else {
            if (!(work->mActs->xf0e_ & kHurtAny) && work->mActs->xf4c_ == 2) {
                work->x258_ = 1;
            }
            work->mNoticed |= 0x20;
            work->x30c_ = 1;
        }
        work->x324_ &= ~0x4000;
        work->x314_ = 0;
    } else {
        if (work->mActs->mFlags & 0x4000) {
            work->x258_ = 4;
        }
        work->x314_++;
    }
}

/* The same again. */
static void fn_7F163550(WatcherWork* work) {
    fn_7F163220(work);
    if (work->mActs->xf4c_) {
        if (work->mActs->mLife <= 0) {
            work->x308_ = kStateIsGone;
            work->x30c_ = 3;
        } else {
            if (!(work->mActs->xf0e_ & kHurtAny) && work->mActs->xf4c_ == 2) {
                work->x258_ = 1;
            }
            work->mNoticed |= 0x20;
            work->x30c_ = 1;
        }
        work->x324_ &= ~0x4000;
        work->x314_ = 0;
    } else {
        if (work->mActs->mFlags & 0x4000) {
            work->x258_ = 4;
        }
        work->x314_++;
    }
}

static void fn_7F163630(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->x254_ = 0;
    }
    fn_7F163220(work);
    if (work->mActs->xf4c_) {
        if (work->mActs->mLife <= 0) {
            work->x308_ = kStateIsGone;
            work->x30c_ = 3;
        } else {
            if (work->mActs->xef8_ == 7 && !(work->mActs->xf0e_ & kHurtAny)) {
                work->x258_ = 2;
            }
            if (work->mActs->xef8_ == 9 && !(work->mActs->xf0e_ & kHurtAny)) {
                work->x258_ = 8;
            }
            work->mNoticed |= 0x20;
            work->x30c_ = 1;
        }
        work->x324_ &= ~0x4000;
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

/* The first one who is hit has the script told so, with a random number from 0 to 3; the play ends four seconds later (guesses). */
void fn_7F163720(WatcherWork* work) {
    if ((work->x330_ & 0x400) && !(s8)fn_7F13AEB8()) {
        work->x33c_[2 + work->x33c_[1]] = rand() & 3;
        work->x33c_[1]++;
        fn_7F129B98(work->x33c_);
        fn_7F13AEAC(1);
        PlayEndAfter(240);
    }
}

/* He is gone; what he had falls down there, and he waits until he may come back. */
static void fn_7F16379C(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F16F8B0(work->x130_, work->x132_);
        if (!(work->x330_ & 0x400)) {
            fn_7F129B98(work->x33c_);
        }
        if (work->mActs->mPocket.x20_ == 0 && (work->x330_ & 0x2000)) {
            if (work->mActs->mPocket.mChances[work->mActs->mPocket.mCount] == 0) {
                work->mActs->mPocket.mCount++;
            } else if (!(work->x330_ & 0x200000)) {
                fn_7F14B18C(&work->mActs->mPocket, &work->mActs->mControl->mPosition, *work->mActs->mWorkFlags1, 1.0f);
            }
        }
        work->mActs->mPocket.x20_ = 0;
        work->x314_++;
    }
    if ((work->mActs->mFlags & 0x40000000) && fn_7F1700CC(work)) {
        work->x30c_ = 1;
        work->x314_ = 0;
        work->x324_ &= ~0x4000;
        if (work->x330_ & 0x200000) {
            work->mControl->mFlags &= ~0x10;
            work->x330_ &= ~0x200000;
        }
    }
}

static void fn_7F1638EC(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mNoticed |= 0x80000000;
    }
    work->x314_++;
}

static void fn_7F163914(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = 1;
    }
    if (work->mActs->xf4c_) {
        work->x308_ = kStateIsGone;
        work->x30c_ = 3;
        work->x314_ = 0;
        return;
    }
    work->x314_++;
}

static void fn_7F163968(WatcherWork* work) {
    if (work->mActs->xf4c_) {
        work->x308_ = kStateIsGone;
        work->x30c_ = 3;
        work->x314_ = 0;
        return;
    }
    work->x314_++;
}

static void fn_7F1639B4(WatcherWork* work) {
    switch (work->x30c_) {
    case 0:
        fn_7F1632B8(work);
        break;
    case 1:
        WatcherStepDone(work);
        break;
    }
}

static void fn_7F1639F8(WatcherWork* work) {
    switch (work->x30c_) {
    case 0:
        fn_7F1633B8(work);
        break;
    case 1:
        WatcherStepDone(work);
        break;
    }
}

static void fn_7F163A3C(WatcherWork* work) {
    switch (work->x30c_) {
    case 0:
        fn_7F163470(work);
        break;
    case 1:
        WatcherStepDone(work);
        break;
    }
}

static void fn_7F163A80(WatcherWork* work) {
    switch (work->x30c_) {
    case 0:
        fn_7F163550(work);
        break;
    case 1:
        WatcherStepDone(work);
        break;
    }
}

static void fn_7F163AC4(WatcherWork* work) {
    switch (work->x30c_) {
    case 0:
        fn_7F163630(work);
        break;
    case 1:
        WatcherStepDone(work);
        break;
    }
}

static void fn_7F163B08(WatcherWork* work) {
    fn_7F163720(work);
    switch (work->x30c_) {
    case 2:
        break;
    case 3:
        fn_7F16379C(work);
        break;
    case 1:
        fn_7F1638EC(work);
        break;
    }
}

static void fn_7F163B6C(WatcherWork* work) {
    switch (work->x30c_) {
    case 1:
        fn_7F163914(work);
        break;
    }
}

static void fn_7F163B9C(WatcherWork* work) {
    switch (work->x30c_) {
    case 0:
        fn_7F163968(work);
        break;
    }
}

/* He is taken out of the stage, or falls down, as he was told. */
static void fn_7F163BCC(WatcherWork* work) {
    if ((work->x328_ & 2) || work->mControl->mPosition.y < -400000.0f) {
        work->mActs->mOrders = 3;
        work->x308_ = kStateIsGone;
        work->x30c_ = 3;
        work->x314_ = 0;
    } else if (work->x328_ & 0x20) {
        work->mActs->mOrders = 4;
    }
}

void fn_7F163C2C(WatcherWork* work) {
    switch (work->x308_) {
    case 0:
        fn_7F1639B4(work);
        fn_7F163BCC(work);
        break;
    case 1:
        fn_7F1639F8(work);
        fn_7F163BCC(work);
        break;
    case 2:
        fn_7F163A3C(work);
        fn_7F163BCC(work);
        break;
    case 3:
        fn_7F163A80(work);
        fn_7F163BCC(work);
        break;
    case 6:
        fn_7F163AC4(work);
        fn_7F163BCC(work);
        break;
    case kStateIsGone:
        fn_7F163B08(work);
        break;
    case kStateDies:
        fn_7F163B6C(work);
        break;
    case 7:
        fn_7F163B9C(work);
        break;
    }
    if (work->mActs->mFlags & 0x80004000ULL) {
        work->x324_ &= ~1;
        work->x324_ &= ~0x800;
        work->x254_ = 0;
    }
    if (work->mActs->mFlags & 4) {
        work->x324_ |= 0x8000;
        work->x324_ &= ~0x20000;
    }
    if ((work->x324_ & 1) && !(work->x330_ & 0x400)) {
        fn_7F16F298(1);
    }
}
