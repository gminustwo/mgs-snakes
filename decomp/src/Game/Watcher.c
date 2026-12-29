#include "Game/TagNames.h"
#include "Game/Watcher.h"

#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Refraction.h"
#include "Game/BodyTie.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/Items.h"
#include "Game/MeshLag.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"

/* The usual guard's frame, apart from what he does: the messages he gets, and what the flags of WatcherActs.mFlags do to his body, his
   gun, his boxes and his mark on the radar. Near to Game/GuardWork.c. */

/* He is taken out of the stage, but his actor goes on. */
void fn_7F12DE18(WatcherWork* work) {
    WatcherActs* acts = work->mActs;

    fn_7F173864(acts->mBody->mObject, 0x3000);
    fn_7F173808(acts->mBody->mShadow, 0x300);
    acts->mBody->mObject->mFlags &= ~0x1000000;
    work->mAim.mFlags |= 9;
    fn_7F115CC4(acts, kTargetOff);
    acts->mTouchBox.mFlags |= kTargetOff;
    acts->mTarget.mFlags &= ~0x200;
    work->mGunFlags &= ~4;
    acts->mBody->mObject->mFlags |= 0x3000;
    fn_7F173808(acts->mBody->mShadow, 0x300);
    work->mGun->mObject->mFlags |= 0x3000;
    if (work->mFiles.mMagazine) {
        work->mMagazine->mObject->mFlags |= 0x3000;
    }
    if (work->mActs->mTraits & 0x2010) {
        acts->mFace->mGunAction.mFlags |= 0x800;
    }
    if (work->mFiles.mMagazine) {
        acts->mFace->mMagazineAction.mFlags |= 0x800;
        WeaponActionUpdate(&work->mFace.mMagazineAction);
    }
    work->mHasLaser = 0;
    work->mHasLamp = 0;
    work->mAlarm = 0;
    work->mRadar.mFlags &= ~1;
    if (acts->mFace->mShakes & 0x100) {
        acts->mFace->mShakes |= 0x1000;
    }
}

void fn_7F12DF84(WatcherWork* work) {
    WatcherActs* acts = work->mActs;

    if (acts->mFlags & 0x100000000000ULL || work->x32c_ & 1) {
        work->mControl->mMessageCount = MessagesFor(work->mControl->mName, &work->mControl->mMessages);
        return;
    }
    acts->mHeightBefore = acts->mBody->mHeight;
    fn_7F04291C(work->mActs->mBody);
    work->mControl->mHeight = work->mActs->mBody->mHeight;
    fn_7F132D3C(work->mActs);
    fn_7F023170(work->mControl);
    fn_7F0429C4(work->mActs->mBody);
    fn_7F12A9C0(work);
    if (work->mActs->mBody->mShadow != NULL) {
        LightsAt(&work->mControl->mPosition, work->mLighting, (LightSources*)&work->mActs->mBody->mShadow->x5c_[4]);
    } else {
        LightsAt(&work->mControl->mPosition, work->mLighting, &work->mActs->mBody->mObject->mLights);
    }
    if (work->x37c_ != NULL) {
        MeshLagsUpdate(work->x37c_, work->x378_);
    }
    if (work->mFace.mHasMagazine) {
        work->mMagazine->mObject->mFlags &= ~0x3000;
        acts->mFace->mMagazineAction.mFlags &= ~0x800;
        WeaponActionUpdate(&work->mFace.mMagazineAction);
        fn_7F173C6C(work->mMagazine, work->mActs->mBody->mTextureSet);
    } else if (work->mFiles.mMagazine) {
        work->mMagazine->mObject->mFlags |= 0x3000;
    }
    if (work->mActs->mTraits & 0x2010) {
        acts->mFace->mGunAction.mFlags &= ~0x800;
    }
    if (work->mActs->mTraits & 0x8000) {
        switch (work->mActs->mFace->xda_) {
        case 1:
            fn_7F271338(&acts->mFace->mGunAction, 1);
            break;
        case 2:
            fn_7F271338(&acts->mFace->mGunAction, 2);
            break;
        default:
            fn_7F271338(&acts->mFace->mGunAction, 0);
            break;
        }
    } else if (work->mActs->mTraits & 0x20000000) {
        switch (work->mActs->mFace->xda_) {
        case 1:
            fn_7F271538(&acts->mFace->mGunAction, 1);
            break;
        case 2:
            fn_7F271538(&acts->mFace->mGunAction, 2);
            break;
        default:
            fn_7F271538(&acts->mFace->mGunAction, 0);
            break;
        }
    }
    MotionSetSounds(work->mActs->mBody->mMotion, gCurrentMap, work->mNumber % 4 + 1, (work->mControl->mGroundKinds[0] & 0xF0000000) >> 28, 0);
    if (work->x330_ & 1) {
        if (SnakeItemInUse() == 13) {
            RefractionRemove(work->mActs->mBody->mObject);
            RefractionRemove(work->mGun->mObject);
        } else {
            {
                GXColor color = {10, 15, 10, 255};

                RefractionAdd(work->mActs->mBody->mObject, color, 2);
            }
            {
                GXColor color = {10, 15, 10, 255};

                RefractionAdd(work->mGun->mObject, color, 2);
            }
        }
    }
}

/* What scripts and others tell him. */
static void WatcherReadMessages(WatcherWork* work) {
    Message* message;
    s32 count;
    count = work->mControl->mMessageCount;
    message = work->mControl->mMessages;
    while (count-- > 0) {
        switch (message->mWords[0]) {
        case 0x100:
            work->x32c_ |= 0x80000000;
            break;
        case 0x101:
            work->x32c_ &= ~0x80000000;
            break;
        case 0x103:
            work->x32c_ &= ~0x100;
            break;
        case 0x104:
            work->x32c_ |= 0x100;
            break;
        case 0x105:
            if (work->mActs->mTouchFlags & 3LL) {
                work->mActs->mSleepTime = message->mWords[1];
            }
            break;
        case 0x106:
            work->x32c_ |= 1;
            fn_7F12DE18(work);
            fn_7F12A928(work->mActs, 0, 0x40000000);
            break;
        case 0x107:
            work->x32c_ &= ~1;
            fn_7F173820(work->mActs->mBody->mObject, 0x3000);
            fn_7F1737F0(work->mActs->mBody->mShadow, 0x300);
            break;
        case 0x108:
            work->x330_ |= 0x1000;
            break;
        case 0x109:
            work->x330_ &= ~0x1000;
            break;
        case 0x10A:
            if (work->mBreath != NULL) {
                fn_7F2C5DA0(work->mBreath);
            }
            break;
        case 0x10B:
            if (work->mBreath != NULL) {
                fn_7F2C5DB0(work->mBreath);
            }
            break;
        case 0x10C:
            if (!(work->x330_ & 0x200000)) {
                Vec4 at = work->mControl->mPosition;

                work->mRadar.mFlags &= ~1;
                fn_7F11599C(work->mActs, fn_7F15EF6C);
                SoundPlayAt(0x6F9, &at, 1);
                work->x330_ |= 0x200000;
            }
            break;
        case 0x10D:
            work->mActs->mTraits &= ~0x40000;
            break;
        case 0x10E:
            work->mActs->mTraits |= 0x40000;
            break;
        case 0x10F:
            if (work->mActs->mLife > 1000) {
                work->mActs->mLife = 1000;
            }
            break;
        }
        message++;
    }
}

void fn_7F12E500(WatcherWork* work) {
    WatcherReadMessages(work);
    if (!(work->x32c_ & 1) && !(work->mActs->mFlags & 0x100000000000ULL)) {
        s32 place;

        work->mState->mAt = work->mControl->mPosition;
        work->mState->mAt.y = work->mControl->mGround;
        place = work->mControl->mPlace;
        if ((place & 0xFF) == (place >> 8 & 0xFF) && place != work->mPlaces[0]) {
            work->mPlaces[3] = work->mPlaces[2];
            work->mPlaces[2] = work->mPlaces[1];
            work->mPlaces[1] = work->mPlaces[0];
            work->mPlaces[0] = work->mControl->mPlace;
        }
        work->mLookLength = work->mLookLengths[gState->x13e_];
    }
}

/* His boxes go where he is. */
void fn_7F12E604(WatcherWork* work) {
    WatcherHits* hits;
    Body* body;

    work->x328_ = 0;
    if (!(work->x32c_ & 1) && !(work->mActs->mFlags & 0x100000000000ULL)) {
        body = work->mActs->mBody;
        hits = &work->mActs->mHits;
        gCurrentMap = work->mControl->mMapBit;
        TargetSetPlace(&hits->mTarget, &work->mControl->mPosition, gCurrentMap);
        TargetSetPlace(&hits->mTouchBox, &work->mControl->mPosition, gCurrentMap);
        TargetSetMatrix(&hits->mTargets1[0], &body->mObject->mParts[0].mMatrix, gCurrentMap);
        TargetSetMatrix(&hits->mTargets1[1], &body->mObject->mParts[12].mMatrix, gCurrentMap);
        TargetSetMatrix(&hits->mTargets1[2], &body->mObject->mParts[12].mMatrix, gCurrentMap);
        TargetSetMatrix(&hits->mTargets2[0], &body->mObject->mParts[12].mMatrix, gCurrentMap);
        TargetSetMatrix(&hits->mTargets2[1], &body->mObject->mParts[2].mMatrix, gCurrentMap);
        TargetSetMatrix(&hits->mTargets2[2], &body->mObject->mParts[0].mMatrix, gCurrentMap);
        TargetSetMatrix(&hits->mTargets3[0], &body->mObject->mParts[4].mMatrix, gCurrentMap);
        TargetSetMatrix(&hits->mTargets3[1], &body->mObject->mParts[5].mMatrix, gCurrentMap);
        TargetSetMatrix(&hits->mTargets3[2], &body->mObject->mParts[8].mMatrix, gCurrentMap);
        TargetSetMatrix(&hits->mTargets3[3], &body->mObject->mParts[9].mMatrix, gCurrentMap);
        TargetSetMatrix(&hits->mTargets3[4], &body->mObject->mParts[13].mMatrix, gCurrentMap);
        TargetSetMatrix(&hits->mTargets3[5], &body->mObject->mParts[14].mMatrix, gCurrentMap);
        TargetSetMatrix(&hits->mTargets3[6], &body->mObject->mParts[17].mMatrix, gCurrentMap);
        TargetSetMatrix(&hits->mTargets3[7], &body->mObject->mParts[18].mMatrix, gCurrentMap);
        TargetSetMatrix(&hits->mTargets4[0], &body->mObject->mParts[2].mMatrix, gCurrentMap);
        work->mActs->mYawBefore = work->mActs->mControl->mRotation.y;
    }
}

/* Keeps how he is for when Snake comes back. */
static void WatcherKeep(WatcherWork* work) {
    WatcherActs* acts = work->mActs;
    Control* control = work->mControl;
    s32 pockets = 0;
    s32 state = 0;
    s32 lies = 0;
    WatcherRecord record;

    if (acts->mFlags & 0x40000000) {
        state = 3;
    }
    if (acts->mTouchFlags & 3LL) {
        if (work->mActs->mTouchFlags & 1LL) {
            state = 2;
        } else {
            state = 1;
        }
        if (acts->mFlags & 0x8000000000000ULL) {
            lies = 4;
        } else if (acts->mLies == 1) {
            lies = 1;
        } else if (acts->mLies == 2) {
            lies = 3;
        } else {
            lies = 2;
        }
        pockets = acts->mPocket.mCount | acts->mPocket2.mCount << 4;
    }
    fn_7F14ADBC(&record, gStageNow, control->mMap, control->mName, &control->mPosition, control->mRotation.y, state, lies,
                acts->mSleepTime, pockets, acts->mLife, acts->mFaint, acts->xf0e_, 0);
    fn_7F14AE34(&record);
}

/* The same for one who had been asleep when he was made (a guess). */
static void WatcherKeepAsleep(WatcherWork* work) {
    WatcherRecord record;
    s32 lies;
    WatcherActs* acts;
    Control* control;

    if (work->x168_ && work->mActs->mSleepTime >= 300) {
        acts = work->mActs;
        control = work->mControl;
        if (acts->mFlags & 0x8000000000000ULL) {
            lies = 4;
        } else if (acts->mLies == 1) {
            lies = 1;
        } else if (acts->mLies == 2) {
            lies = 3;
        } else {
            lies = 2;
        }
        fn_7F14ADBC(&record, gStageNow, control->mMap, control->mName, &control->mPosition, control->mRotation.y, 5, lies,
                    acts->mSleepTime, acts->mPocket.mCount | acts->mPocket2.mCount << 4, acts->mLife, acts->mFaint, acts->xf0e_,
                    work->x168_);
        fn_7F14AE34(&record);
    }
}

void fn_7F12EAC0(WatcherWork* work) {
    if (ActorIsEndedByLevel(work->mActor)) {
        if (work->x32c_ & 0x200) {
            WatcherKeepAsleep(work);
        } else {
            WatcherKeep(work);
        }
    }
    if (work->x164_ != NULL) {
        TagNameEnd(work->x164_);
    }
    if (work->x37c_ != NULL) {
        MeshLagsFree(work->x37c_);
    }
    if (work->mMagazine != NULL) {
        ObjectDetach(work->mActs->mBody->mObject, work->mMagazine->mObject);
        fn_7F042AAC(work->mMagazine);
    }
    fn_7F2D23E8(work->mActs->mShake);
    if (!ActorIsEndedByLevel(work->mActor) && work->mActs->mScars != NULL) {
        ActorEndNow(work->mActs->mScars);
    }
    fn_7F2F6F10(work->mActs->mBody);
    ZoneUserRemove(&work->mZoneUser);
    AimTargetRemove(&work->mAim);
    RadarRemove(&work->mRadar);
    fn_7F023E10(work->mControl);
    fn_7F042AAC(work->mActs->mBody);
    TargetEnd(&work->mActs->mTarget);
    TargetEnd(&work->mActs->mTouchBox);
    if (work->x3a4_ != NULL) {
        BodyTieFree(work->x3a4_);
        work->x3a4_ = NULL;
    }
}

/* The beginning of a frame: what counts for one frame only is cleared. */
void fn_7F12EBF8(WatcherWork* work) {
    WatcherActs* acts = work->mActs;
    Body* body = acts->mBody;
    s32 darts;

    acts->mTarget.mFlags = 0x2040213;
    if (work->x32c_ & 0x40000) {
        acts->mTarget.mFlags &= ~2;
    }
    body->mMotion->mTurnedBones = 0;
    body->mFlags = 0;
    work->mAim.mFlags &= ~1;
    if (--acts->xf0c_ < 0) {
        acts->xf0c_ = 0;
    }
    if (acts->xf08_ < 0) {
        acts->xf08_ = -1;
    }
    if (gState->mDifficulty < 20) {
        darts = 0;
        darts += acts->xf14_[5] * 3000;
        darts += acts->xf14_[6] * 3000;
        darts += acts->xf14_[7] * 3000;
    } else if (gState->mDifficulty < 30) {
        darts = 0;
        darts += acts->xf14_[5] * 3000;
        darts += acts->xf14_[6] * 3;
        darts += acts->xf14_[7] * 6;
    } else {
        darts = 0;
        darts += acts->xf14_[5] * 3000;
        darts += acts->xf14_[6] * 2;
        darts += acts->xf14_[7] * 4;
    }
    acts->mWake -= darts;
    if (acts->mWake < 0) {
        acts->mWake = -1;
    }
    if (work->x186_ == 3) {
        work->x320_ |= 0x10;
    }
}

void fn_7F12ED30(WatcherActs* acts, s32 marks, s32 out) {
    acts->mFace->mMarks = marks;
    acts->mOut = out;
    if (out == 1) {
        acts->mOutStage = 3;
    }
    if (out == 2) {
        acts->mOutStage = 4;
    }
    fn_7F22DA88(acts->mMarks, out);
}

/* What the flags say is done. */
void fn_7F12ED84(WatcherWork* work) {
    WatcherActs* acts = work->mActs;
    s32 every;
    s32 length, width;
    u16 sound;
    s32 low, high;
    s32 turn;
    u64 flags;

    if (acts->mFlags & 0x100000000000ULL) {
        fn_7F12DE18(work);
        return;
    }
    if (acts->mFlagsBefore & 0x100000000000ULL) {
        fn_7F173820(acts->mBody->mObject, 0x3000);
        fn_7F1737F0(acts->mBody->mShadow, 0x300);
    }
    work->mAim.mFlags &= ~8;
    every = acts->xefa_;
    if (acts->mFlags & 0x4000) {
        every = every * 3 / 2;
    } else if (gState->x13e_ == 1 || gState->x13e_ == 2) {
        every /= 2;
    }
    if (gState->mFrames % every == 0) {
        SoundPlayAt(acts->mFiles->x18_[3] % 4 + 0x8F, &acts->mControl->mPosition, 5);
    }
    if (acts->mFlags & 0x4000) {
        acts->mTarget.mFlags = 0x2040113;
        if (work->x32c_ & 0x40000) {
            acts->mTarget.mFlags &= ~2;
        }
        if (acts->mOut == 2) {
            fn_7F115D00(acts, 2);
            if (work->x32c_ & 0x80000) {
                fn_7F16F298(2);
            }
            if (!GameStatus(0x80000000) && acts->mSleepTime > 400 && acts->mSleepTime % 180 == 0) {
                sound = work->mNumber % 4 + 0x11C;
                if (work->x32c_ & 0x80000) {
                    if (SnakeStance() != 12) {
                        u8 volume = SoundVolumeAt(&acts->mControl->mPosition, 0);

                        WatcherSay(0x36E, volume, &acts->mControl->mPosition);
                    } else {
                        WatcherSay(0x36E, 63, &acts->mControl->mPosition);
                    }
                } else if (!(work->x32c_ & 0x100)) {
                    u8 volume = SoundVolumeAt(&acts->mControl->mPosition, 0);

                    WatcherSay(sound, volume, &acts->mControl->mPosition);
                }
            }
            if (acts->mSleepTime < 3600 && acts->mOutStage != 1) {
                acts->mFace->mMarks = 0x800;
                acts->mOutStage = 1;
                fn_7F22DA88(acts->mMarks, acts->mFace->mMarks);
            } else if (acts->mSleepTime >= 3600 && acts->mSleepTime < 7200 && acts->mOutStage != 2) {
                acts->mFace->mMarks = 0x801;
                acts->mOutStage = 2;
                fn_7F22DA88(acts->mMarks, acts->mFace->mMarks);
            } else if (acts->mSleepTime >= 7200 && acts->mSleepTime < 10800 && acts->mOutStage != 3) {
                acts->mFace->mMarks = 0x802;
                acts->mOutStage = 3;
                fn_7F22DA88(acts->mMarks, acts->mFace->mMarks);
            } else if (acts->mSleepTime >= 10800 && acts->mOutStage != 4) {
                acts->mFace->mMarks = 0x803;
                acts->mOutStage = 4;
                fn_7F22DA88(acts->mMarks, acts->mFace->mMarks);
            }
        }
        if (work->x32c_ & 0x80000 && acts->mFlags & 0x200000000000000ULL) {
            fn_7F16F298(2);
        }
        if (acts->mOut == 1) {
            fn_7F115D00(acts, 1);
            if (acts->mSleepTime < 600 && acts->mOutStage != 1) {
                acts->mFace->mMarks = 0x1801;
                acts->mOutStage = 1;
                fn_7F22DA88(acts->mMarks, acts->mFace->mMarks);
            } else if (acts->mSleepTime >= 600 && acts->mSleepTime < 1200 && acts->mOutStage != 2) {
                acts->mFace->mMarks = 0x1802;
                acts->mOutStage = 2;
                fn_7F22DA88(acts->mMarks, acts->mFace->mMarks);
            }
        }
    }
    acts->mTarget.mSide = acts->mFlags & 0x80000000000ULL ? 1 : 2;
    if (acts->mFlags & 0x1000080000004ULL) {
        acts->mBody->mObject->mFlags &= ~0x1000000;
        work->mFace.xcc_ = 0;
        fn_7F129620(&work->mControl->mPosition);
    } else {
        if (work->x32c_ & 0x4000) {
            if (work->x32c_ & 0x80000000) {
                acts->mBody->mObject->mFlags |= 0x1000000;
            } else {
                acts->mBody->mObject->mFlags &= ~0x1000000;
            }
        } else {
            acts->mBody->mObject->mFlags |= 0x1000000;
        }
        work->mFace.xcc_ = 1;
    }
    if (acts->mFlags & 0x400000) {
        acts->mControl->mFlags |= 2;
    } else {
        acts->mControl->mFlags &= ~2;
    }
    if (acts->mFlags & 0x800000) {
        acts->mControl->mFlags |= 1;
    } else {
        acts->mControl->mFlags &= ~1;
    }
    flags = acts->mFlags;
    if (work->x334_ & 0x4000) {
        fn_7F12B764(work);
    } else if (flags & 0x100) {
        fn_7F12B6A8(work);
        fn_7F12B764(work);
    } else {
        fn_7F12B868(work);
    }
    if (acts->mJerk > 0) {
        fn_7F12B5E0(work);
    }
    if (acts->mFlags & 0x400) {
        work->mAim.mFlags |= 1;
    }
    if (acts->mFlags & 0x800) {
        fn_7F115CC4(acts, kTargetOff);
    }
    if (acts->mFlags & 0x1200000000804ULL) {
        acts->mTouchBox.mFlags |= kTargetOff;
    } else {
        acts->mTouchBox.mFlags &= ~kTargetOff;
    }
    if (acts->mFlags & 0x1000000000ULL) {
        work->x378_ = 1;
    } else {
        work->x378_ = 0;
    }
    if (acts->mFlags & 0x200000000ULL) {
        work->x334_ |= 0x10;
    }
    if (work->mFace.mHasMagazine) {
        acts->mFlags |= 0x80000;
    }
    if (work->mActs->xf0e_ & 1) {
        acts->mFlags |= 0x80000;
    }
    if (acts->mFlags & 0x80000) {
        work->mGunFlags |= 4;
    } else {
        work->mGunFlags &= ~4;
    }
    if (acts->mFlags & 0x50000000) {
        acts->mBody->mObject->mFlags |= 0x3000;
        fn_7F173808(acts->mBody->mShadow, 0x300);
        work->mGun->mObject->mFlags |= 0x3000;
        work->mHasLaser = 0;
        work->mHasLamp = 0;
    } else {
        acts->mBody->mObject->mFlags &= ~0x3000;
        fn_7F1737F0(acts->mBody->mShadow, 0x300);
        work->mGun->mObject->mFlags &= ~0x3000;
        work->mHasLaser = acts->mFlags & 0x4000 ? 0 : 1;
        if (work->mSquad->mFlags & 0x40000000) {
            work->mHasLamp = 0;
        } else if (work->x32c_ & 2) {
            if (acts->mFlags & 0x80000) {
                work->mHasLamp = 0;
            } else if (acts->mFlags & 0x200000) {
                work->mHasLamp = 0;
            } else if (acts->mFlags & 0x10000000000ULL) {
                work->mHasLamp = 2;
            } else {
                work->mHasLamp = 1;
            }
        } else if (work->x334_ & 0x20) {
            work->mHasLamp = 1;
        } else {
            work->mHasLamp = 0;
        }
    }
    if (!(work->x32c_ & 0x100)) {
        if (--acts->mSleepTime < 0) {
            acts->mSleepTime = 0;
        }
    }
    turn = acts->mBody->mMotion->x5c_;
    if (turn != 0) {
        acts->mControl->mRotation.y += turn;
        acts->mControl->mRotation.y &= 0xFFF;
        acts->mControl->mTurn.y = acts->mControl->mRotation.y;
        if (turn > 0x400 || turn < -0x400) {
            acts->mControl->mRotation.x = acts->mControl->mTurn.x = -acts->mControl->mTurn.x;
        }
        acts->mBody->mMotion->x5c_ = 0;
    }
    if (work->mActs->mFlags & 0x1000) {
        length = 0;
        width = 0;
    } else if (work->x334_ & 0x10) {
        length = EaseBy4(work->mRadar.mLength, work->mLookLength + work->mLookLengthMost);
        width = 0x100;
    } else {
        length = work->mLookLength;
        width = work->mLookWidth * 2;
    }
    if (work->x320_ & 0x1008) {
        fn_7F03C1BC(&work->mRadar, 4);
    } else {
        fn_7F03C1CC(&work->mRadar, 4);
    }
    if (work->x334_ & 0x10) {
        fn_7F03C1BC(&work->mRadar, 8);
    } else {
        fn_7F03C1CC(&work->mRadar, 8);
    }
    fn_7F03C1BC(&work->mRadar, 1);
    if (work->mLookPitch > 0) {
        low = -(length * fn_7F174330(-0x200));
        high = -(length * fn_7F174330(work->mLookPitch + 0x200));
    } else {
        low = -(length * fn_7F174330(work->mLookPitch - 0x200));
        high = -(length * fn_7F174330(0x200));
    }
    fn_7F03C1DC(&work->mRadar, low + 500, high - 1500);
    fn_7F041A9C(&work->mRadar, work->mLookYaw, width, length, work->mLookColor);
    if (work->x32c_ & 0x40) {
        if (gState->x13e_ != 0 || acts->mFlags & 0x4000 || !(gShownGrounds & work->mControl->mMap)) {
            SoundAdjust(work->mActs->mVoice, 32, 0);
        } else if (work->mActs->mFlags & 0xC0000000ULL) {
            SoundAdjust(work->mActs->mVoice, 32, 0);
        } else {
            SoundAdjustAt(work->mActs->mVoice, &work->mControl->mPosition, 0);
        }
    }
    work->mLookYaw = fn_7F173D6C(&work->mActs->mBody->mObject->mParts[12].mMatrix) & 0xFFF;
    work->mLookPitch = fn_7F173E40(&work->mActs->mBody->mObject->mParts[12].mMatrix);
    if (acts->mFlags & 0x20000000000000ULL) {
        acts->mControl->x40_ = 100;
    } else if (acts->mFlags & 0x40000000000000ULL) {
        acts->mControl->x40_ = 200;
    } else if (acts->mFlags & 0x800000000000000ULL) {
        acts->mControl->x40_ = 250;
    } else {
        acts->mControl->x40_ = 400;
    }
    if (acts->mTouchFlags & 0x400LL) {
        fn_7F02407C(work->mControl, 195.0f);
    }
    if (acts->mTouchFlags & 0x80LL) {
        work->x13c_ = work->x138_;
        work->x138_ = work->mFiles.x20_ = fn_7F17036C();
    }
}

/* How fast he falls. */
void fn_7F12FC18(WatcherWork* work) {
    WatcherActs* acts = work->mActs;

    if (!(acts->mControl->mFlags & 2)) {
        if (!(acts->mFlagsBefore & 0x100040000000ULL)) {
            if (work->mControl->mOnGround & 1) {
                work->mControl->mStep.y = 0.0f;
            }
            if (work->mControl->mName == 0x4E35C) {
                work->mControl->mStep.y -= 500.0f;
            }
            work->mControl->mStep.y -= 16.0f;
        } else {
            work->mControl->mStep.y = 0.0f;
        }
    } else {
        work->mControl->mStep.y = acts->mBody->mHeight - acts->mHeightBefore;
    }
}
