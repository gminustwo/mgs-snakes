#include "Game/Watcher.h"

#include "Engine/GameState.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Status.h"

/* What the guard does about another one who is out (WatcherWork.x2d8_; x254_ 0x40): he looks at him from afar, reports it by radio, goes
 * there and wakes him with a kick. The radio part is that of WatcherHunt.c. What most of the bits mean is a guess. */

enum {                              /* WatcherActs.mOrders here */
    kOrderGlassTake = 1,            /* the binoculars */
    kOrderGlassLook = 2,
    kOrderStand = 3,
    kOrderRadio = 4,                /* takes the radio, */
    kOrderRadioAway = 5,            /* puts it away */
    kOrderArm = 6,                  /* a hand goes to the hurt arm */
    kOrderRadioTalk = 7,
    kOrderPlace = 8,
    kOrderKick = 9,
    kOrderShake = 10
};

enum {                              /* WatcherWork.x30c_ */
    kStepSign = 0,
    kStepGlassTake = 1,
    kStepTurn = 2,
    kStepGlassLook = 3,
    kStepDecide = 4,
    kStepWonder = 5,
    kStepGo = 6,
    kStepKick = 7,
    kStepLeave = 8,
    kStepSearch = 9,                /* aims into the zones around */
    kStepRadioTake = 10,
    kStepRadioBroken = 11,
    kStepRadioTalk = 12,
    kStepAlarmGo = 13,
    kStepAlarmGoNear = 14,
    kStepAlarmReached = 15,
    kStepWithoutRadio = 16,
    kStepWatch = 17,                /* the other one gets up */
    kStepDone = 18,
    kStepShake = 19,
    kStepLeaveLater = 20,
    kStepGoNear = 21,
    kStepReport = 22,
    kStepFace = 23,
    kStepAngry = 24,
    kStepLost = 25,                 /* can't reach him */
    kStepGone = 27                  /* there is no such guard any more */
};

enum { kNoticedOut = 0x40 };        /* WatcherWork.x254_ */

/* WatcherActs.mFlags of the other one */
#define kActsHeld 0x4000LL
#define kActsStands 0x4000000000000LL
#define kActsRises 0x3000000000000LL

#define STEP(work, step) ((work)->x30c_ = (step), (work)->x314_ = 0)

/* A kick for the one at his feet. */
static void ActKick(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, 0xFFFFFF, 40, 3);
    }
    if (time == 22) {
        fn_7F12AEC8(acts, acts->mBlowTarget, 0);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & 4) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* WatcherActs.mObey for all this. */
static s32 Obey(WatcherActs* acts) {
    s32 orders = acts->mOrders;

    if (orders == 0) {
        return 0;
    }
    switch (orders) {
    case kOrderStand:
        fn_7F1159D8(acts, fn_7F127290, fn_7F1261DC(acts), orders);
        break;
    case kOrderGlassTake:
        fn_7F1159D8(acts, fn_7F1287D8, 6, orders);
        break;
    case kOrderGlassLook:
        fn_7F1159D8(acts, fn_7F128930, 7, orders);
        break;
    case kOrderRadio:
        fn_7F1159D8(acts, fn_7F127518, 0x5F, orders);
        break;
    case kOrderArm:
        fn_7F1159D8(acts, fn_7F127940, 0xA, orders);
        break;
    case kOrderRadioAway:
        acts->mMotion = 0x19;
        acts->xfd8_ = acts->mOrders;
        acts->mTime = 600;
        return 0;
    case kOrderRadioTalk:
        fn_7F1159D8(acts, fn_7F127290, 0x5D, orders);
        break;
    case kOrderPlace:
        fn_7F1159D8(acts, fn_7F128EBC, fn_7F126174(acts), orders);
        break;
    case kOrderKick:
        fn_7F1159D8(acts, ActKick, 0x4E, orders);
        break;
    case kOrderShake:
        fn_7F1159D8(acts, fn_7F127434, 0x2F, orders);
        break;
    }
    return 1;
}

/* Another guard who is about the same one stands near. */
static s32 IsHelped(WatcherWork* work) {
    s32 distance;
    WatcherWork* other = fn_7F16F65C(work, 0x40, &distance);

    if (other == NULL) {
        return 0;
    }
    if (work->x2d8_ != other->x2d8_) {
        return 0;
    }
    return distance <= 2000;
}

/* Nothing is between him and the other one. */
static s32 IsReached(WatcherWork* work) {
    WatcherThing thing;
    WatcherWork* other = fn_7F16E968(work->x284_);

    if (other != NULL) {
        fn_7F130060(&thing, &other->mControl->mPosition, &other->mControl->mPlace, 0, &other->mControl->mMap);
        fn_7F12C12C(work, &thing);
        if (thing.mSeen == 3 && fn_7F12D0BC(other->mControl->mPlace)) {
            return 1;
        }
        if (!fn_7F12D434(&work->mControl->mPosition, &other->mControl->mPosition, 2000, 3000, 2000)) {
            if (thing.mSeen == 3 && !fn_7F12D06C(&other->mControl->mPosition, other->mControl->mPlace)) {
                return 1;
            }
            return 0;
        }
        if (fn_7F12D434(&work->mControl->mPosition, &other->mControl->mPosition, 1000, 1500, 1000)) {
            return 1;
        }
        return thing.mSeen == 3;
    }
    return 0;
}

/* He reports with that voice, by radio or in person; "flags" (of x254_) are over when that is done. */
static void Call(WatcherWork* work, s32 voice, s32 flags) {
    work->x2ec_ = voice;
    work->x2f0_ = flags;
    if (work->x330_ & 0x400) {
        STEP(work, kStepWithoutRadio);
        return;
    }
    if ((work->mActs->xf0e_ & 3) == 3 || (work->x324_ & 4)) {
        fn_7F12DA40(work, &work->mGoal);
        work->x324_ |= 0x100;
        work->x30c_ = kStepAlarmGo;
        work->mActs->xf4e_ = kGoesRunning;
        work->x314_ = 0;
        return;
    }
    if (fn_7F129390()) {
        STEP(work, kStepWithoutRadio);
        return;
    }
    if (work->mActs->mTraits & 0x200000) {
        STEP(work, kStepWithoutRadio);
        return;
    }
    if (fn_7F129460(work->mActs)) {
        STEP(work, kStepRadioTalk);
        return;
    }
    work->x320_ |= 8;
    work->x30c_ = kStepRadioTake;
}

static void RadioTake(WatcherWork* work) {
    work->x320_ |= 8;
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderRadio;
    }
    if (work->mActs->xf4c_ == 3) {
        if ((work->mFace.xac_ & 0x10000) || (gGameStatus & 0x10)) {
            work->x30c_ = kStepRadioBroken;
        } else {
            work->x30c_ = kStepRadioTalk;
        }
        work->x314_ = 0;
        return;
    }
    work->x314_++;
}

static void RadioTalk(WatcherWork* work) {
    work->x320_ |= 8;
    if (work->x314_ == 0) {
        work->x318_ = fn_7F16D914(work->x2ec_, work);
        if (work->x318_ < 0) {
            work->x318_ = 240;
        }
        fn_7F129438(work, &work->mControl->mPosition, work->mControl->mMap);
    }
    if (fn_7F129460(work->mActs)) {
        work->mActs->mOrders = kOrderRadioTalk;
        if (work->x314_ > work->x318_) {
            work->mActs->mOrders = kOrderRadioAway;
            if (WatcherRaisesAlarm(work->x2f0_)) {
                fn_7F16F938(lbl_80571120);
            }
            work->x254_ &= ~work->x2f0_;
            if (work->x2f0_ & 0x220) {
                work->x324_ &= ~0x800;
            }
            STEP(work, kStepDone);
            return;
        }
    } else {
        if (work->x314_ == work->x318_) {
            work->mActs->mOrders = kOrderRadioAway;
            if (WatcherRaisesAlarm(work->x2f0_)) {
                fn_7F16F938(lbl_80571120);
            }
        }
        if (work->x314_ < work->x318_ && ((work->mFace.xac_ & 0x10000) || (gGameStatus & 0x10))) {
            fn_7F16DC0C(work);
            STEP(work, kStepRadioBroken);
            return;
        }
        if (work->mActs->xf4c_ == 1) {
            if (WatcherRaisesAlarm(work->x2f0_)) {
                fn_7F16F938(lbl_80571120);
            }
            work->x254_ &= ~work->x2f0_;
            if (work->x2f0_ & 0x220) {
                work->x324_ &= ~0x800;
            }
            STEP(work, kStepDone);
            return;
        }
    }
    work->x314_++;
}

static void RadioBroken(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderArm;
    }
    if (work->x314_ == 115) {
        work->x324_ |= 4;
    }
    if (work->mActs->xf4c_ == 1) {
        fn_7F12DA40(work, &work->mGoal);
        work->x30c_ = kStepAlarmGo;
        work->mActs->xf4e_ = kGoesRunning;
        work->x314_ = 0;
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void AlarmGo(WatcherWork* work) {
    fn_7F12DA40(work, &work->mGoal);
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        if (work->x2ec_ == 0) {
            work->x254_ &= ~work->x2f0_;
            work->x324_ = 0;
            if (work->x2f0_ & 0x220) {
                work->x324_ &= ~0x800;
            }
            STEP(work, kStepDone);
        } else {
            STEP(work, kStepAlarmReached);
        }
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void AlarmGoNear(WatcherWork* work) {
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 250) < 0) {
        if (work->x2ec_ == 0) {
            work->x254_ &= ~work->x2f0_;
            work->x324_ = 0;
            if (work->x2f0_ & 0x220) {
                work->x324_ &= ~0x800;
            }
            STEP(work, kStepDone);
        } else {
            STEP(work, kStepAlarmReached);
        }
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void AlarmReached(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mFace.xac_ &= ~0x10000;
        fn_7F12C0EC(work->mActs);
        work->x318_ = fn_7F16D914(0x18A00005, work);
        if (work->x318_ < 0) {
            work->x318_ = 240;
        }
    }
    if (work->x314_ > work->x318_) {
        if (WatcherRaisesAlarm(work->x2f0_)) {
            fn_7F16F938(lbl_80571120);
        }
        work->x254_ &= ~work->x2f0_;
        work->x324_ = 0;
        STEP(work, kStepDone);
    } else {
        work->x314_++;
    }
}

static void WithoutRadio(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8001);
    }
    if (work->x314_ > 120) {
        work->x254_ &= ~work->x2f0_;
        if (work->x2f0_ & 0x220) {
            work->x324_ &= ~0x800;
        }
        STEP(work, kStepDone);
    } else {
        work->x314_++;
    }
}

static void Sign(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8000);
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
        fn_7F16D01C(0x14C, work);
        work->mActs->mOrders = kOrderStand;
    }
    if (work->x314_ > 15) {
        if (work->x2d8_->x324_ & 0x100) {
            work->x2d8_->x324_ &= ~0x100;
            Call(work, 0x1C00000B, kNoticedOut);
        } else if (work->mSnakeDistance < work->mLookLength + work->mLookLength / 2) {
            work->x30c_ = kStepTurn;
        } else {
            work->x30c_ = work->mActs->mTraits & 0x200000 ? kStepTurn : kStepGlassTake;
        }
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void GlassTake(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderGlassTake;
    }
    work->mActs->mWantedYaw = work->x184_;
    if (work->mActs->xf4c_) {
        work->mActs->mOrders = kOrderGlassLook;
        STEP(work, kStepGlassLook);
    } else {
        work->x314_++;
    }
}

static void GlassLook(WatcherWork* work) {
    work->mActs->mOrders = kOrderGlassLook;
    work->x334_ = 0x10;
    if (work->x314_ > 90) {
        STEP(work, kStepDecide);
    } else {
        work->x314_++;
    }
}

static void Turn(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mWantedYaw = work->x184_;
    }
    if (work->x314_ > 90) {
        STEP(work, kStepDecide);
    } else {
        work->x314_++;
    }
}

static void Decide(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8001);
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
    }
    if (work->x314_ == 120) {
        if (gState->x13e_ == 2) {
            work->x254_ &= ~kNoticedOut;
            work->x30c_ = kStepDone;
        } else if ((work->x2d8_->mActs->mFlags & kActsHeld) || (work->x2d8_->mActs->xf0e_ & 3) == 3) {
            if (fn_7F1294B0(work)) {
                work->x30c_ = kStepSearch;
            } else {
                Call(work, 0x1C00000B, kNoticedOut);
            }
        } else {
            work->x30c_ = kStepLeave;
        }
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void Search(WatcherWork* work) {
    s32 zone;

    work->x320_ |= 2;
    if (work->x314_ == 0) {
        work->mActs->mAimYaw = work->mControl->mRotation.y;
    } else if (work->x314_ % 60 == 0) {
        zone = fn_7F12A774(work->mControl->mPlace & 0xFF, work->x314_ / 60 - 1, work->mControl->mMap);
        if (zone != 0xFF) {
            work->mActs->mAimYaw = fn_7F12A818(&work->mControl->mPosition, zone, work->mControl->mMap);
        }
    }
    if (work->x314_ >= 240) {
        if (fn_7F129390()) {
            work->x254_ &= ~kNoticedOut;
            work->x30c_ = kStepDone;
        } else if (fn_7F1294B0(work)) {
            work->x30c_ = kStepSearch;
        } else {
            Call(work, 0x1C00000B, kNoticedOut);
        }
        work->x314_ = 0;
        return;
    }
    if (AngleBetween(work->mControl->mRotation.y, work->mActs->mAimYaw) > 0x400) {
        work->mActs->mWantedYaw = work->mActs->mAimYaw;
    }
    work->x334_ |= 0x800;
    work->x314_++;
}

static void Wonder(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8004);
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
    }
    if (work->x314_ > 60) {
        STEP(work, kStepGo);
    } else {
        work->x314_++;
    }
}

static void Go(WatcherWork* work) {
    s32 distance;

    if (!(work->x2d8_->mActs->mFlags & (kActsStands | kActsHeld)) && !(work->x2d8_->mActs->mTouchFlags & 4LL)) {
        STEP(work, kStepLeave);
        return;
    }
    distance = fn_7F1742F8(&work->mControl->mPosition, &work->x2d8_->mControl->mPosition);
    if (distance < 3000) {
        work->x334_ |= 0x10200;
    }
    if (distance < 1300) {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->x2d8_->mControl->mPosition);
        if (work->x330_ & 0x400) {
            work->x30c_ = kStepSearch;
        } else if (IsHelped(work)) {
            if (work->x2d8_->mActs->mOut == 2) {
                work->x30c_ = kStepLeave;
            } else {
                work->x30c_ = kStepSearch;
            }
        } else if (!IsReached(work)) {
            work->x30c_ = kStepLost;
        } else if (work->x2d8_->mActs->mOut == 2) {
            work->x30c_ = kStepWatch;
        } else if (work->x2d8_->mActs->mFlags & kActsHeld) {
            work->x30c_ = kStepShake;
        } else if (work->x2d8_->mActs->mFlags & kActsStands) {
            work->x30c_ = kStepAngry;
        } else {
            work->x30c_ = kStepLeave;
        }
        work->x314_ = 0;
        return;
    }
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        STEP(work, kStepGoNear);
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void GoNear(WatcherWork* work) {
    work->x334_ |= 0x10200;
    if (!(work->x2d8_->mActs->mFlags & (kActsStands | kActsHeld)) && !(work->x2d8_->mActs->mTouchFlags & 4LL)) {
        STEP(work, kStepLeave);
        return;
    }
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 1300) < 0) {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->x2d8_->mControl->mPosition);
        if (work->x330_ & 0x400) {
            work->x30c_ = kStepSearch;
        } else if (IsHelped(work)) {
            if (work->x2d8_->mActs->mOut == 2) {
                work->x30c_ = kStepLeave;
            } else {
                work->x30c_ = kStepSearch;
            }
        } else if (!IsReached(work)) {
            work->x30c_ = kStepLost;
        } else if (work->x2d8_->mActs->mOut == 2) {
            work->x30c_ = kStepWatch;
        } else if (work->x2d8_->mActs->mFlags & kActsHeld) {
            work->x30c_ = kStepShake;
        } else if (work->x2d8_->mActs->mFlags & kActsStands) {
            work->x30c_ = kStepAngry;
        } else {
            work->x30c_ = kStepLeave;
        }
        work->x314_ = 0;
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void Shake(WatcherWork* work) {
    work->x320_ |= 0x40;
    work->x334_ |= 0x10200;
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8000);
        work->mLookColor = 2;
    }
    if (work->x314_ == 60) {
        work->mActs->mOrders = kOrderShake;
    }
    if (work->x314_ >= 60 && work->mActs->xf4c_) {
        if (work->x2d8_->mActs->mFlags & kActsHeld) {
            work->x2d8_->mActs->mSleepTime = 20;
        }
        if (gState->x13e_ == 2) {
            work->x254_ &= ~kNoticedOut;
            work->x30c_ = kStepDone;
        } else if (fn_7F1294B0(work)) {
            work->x30c_ = kStepSearch;
        } else {
            Call(work, 0x1C00000B, kNoticedOut);
        }
        work->x314_ = 0;
        return;
    }
    work->x314_++;
}

static void Watch(WatcherWork* work) {
    work->x320_ |= 0x40;
    work->x334_ |= 0x10200;
    if (work->x2d8_->mActs->mOut == 0) {
        if (gState->x13e_ == 0) {
            work->x30c_ = kStepReport;
        } else {
            work->x30c_ = kStepLeave;
        }
        work->x314_ = 0;
        return;
    }
    if (work->x314_ > 90) {
        if (IsHelped(work)) {
            work->x320_ &= ~0x40;
            work->x30c_ = kStepLeave;
        } else {
            work->x30c_ = kStepKick;
        }
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void Kick(WatcherWork* work) {
    work->x320_ |= 0x40;
    if (work->x314_ > 60) {
        work->x334_ |= 0x10200;
        work->mActs->mAimAt = work->x2d8_->mControl->mPosition;
    }
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderKick;
        work->mActs->mBlowTarget = &work->x2d8_->mActs->mTarget;
    }
    if (work->mActs->xf4c_) {
        if (gState->x13e_ == 0 && fn_7F129460(work->mActs)) {
            work->x30c_ = kStepReport;
        } else {
            work->x30c_ = kStepLeave;
        }
        work->x314_ = 0;
        return;
    }
    work->x314_++;
}

static void Report(WatcherWork* work) {
    work->mActs->mOrders = kOrderRadioTalk;
    if (work->x314_ == 0) {
        work->x318_ = fn_7F16D914(0xC000012, work);
        if (work->x318_ < 0) {
            work->x318_ = 60;
        }
        fn_7F129438(work, &work->mControl->mPosition, work->mControl->mMap);
    }
    if (work->x314_ > work->x318_) {
        work->x254_ &= ~kNoticedOut;
        STEP(work, kStepDone);
    } else {
        work->x314_++;
    }
}

static void Leave(WatcherWork* work) {
    if (work->x314_ < 120) {
        work->x334_ |= 0x10200;
        work->mActs->mAimAt = work->x2d8_->mControl->mPosition;
    }
    if (work->x314_ > 180) {
        work->x254_ &= ~kNoticedOut;
        STEP(work, kStepDone);
    } else {
        work->x314_++;
    }
}

static void LeaveLater(WatcherWork* work) {
    if (work->x314_ < 120) {
        work->x334_ |= 0x10200;
        work->mActs->mAimAt = work->x2d8_->mControl->mPosition;
    }
    if (work->x314_ > 300) {
        work->x254_ &= ~kNoticedOut;
        STEP(work, kStepDone);
    } else {
        work->x314_++;
    }
}

static void FaceHim(WatcherWork* work) {
    work->x334_ |= 0x10200;
    work->mActs->mAimAt = work->x2d8_->mControl->mPosition;
    if (work->x314_ == 0) {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->x2d8_->mControl->mPosition);
    }
    if (work->x314_ > 60) {
        work->x254_ &= ~kNoticedOut;
        STEP(work, kStepDone);
    } else {
        work->x314_++;
    }
}

static void Angry(WatcherWork* work) {
    work->x320_ |= 0x40;
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8005);
    }
    if (work->x314_ > 180) {
        work->x2d8_->x328_ |= 4;
        STEP(work, kStepLeave);
    } else {
        work->x314_++;
    }
}

static void Lost(WatcherWork* work) {
    s32 zone;
    s32 turn;

    if (work->x314_ == 200) {
        fn_7F12A928(work->mActs, 12, 0x8005);
        if (gState->x13e_ != 2) {
            fn_7F16D01C(0x144, work);
        }
    }
    if (work->x314_ % 60 == 0) {
        zone = fn_7F12A774(work->mControl->mPlace & 0xFF, work->x314_ / 60, work->mControl->mMap);
        if (zone != 0xFF) {
            work->mActs->mAimYaw = fn_7F12A818(&work->mControl->mPosition, zone, work->mControl->mMap);
        } else if (work->x314_ < 180) {
            work->x314_ = 180;
        }
    }
    turn = AngleBetween(work->mControl->mTurn.y, work->mActs->mAimYaw);
    if (turn < 0x400) {
        if (turn > 0x400) {             /* never */
            work->mActs->mWantedYaw = work->mActs->mAimYaw;
        }
        work->x334_ |= 0x800;
    } else if (work->x314_ > 180) {
        if (gState->x13e_ == 2) {
            work->x334_ |= 0x400;
        }
    }
    if (work->x314_ > 320) {
        work->x254_ &= ~kNoticedOut;
        STEP(work, kStepDone);
    } else {
        if (gState->x13e_ == 2) {
            work->mActs->mOrders = kOrderStand;
        }
        work->x314_++;
    }
}

static void Gone(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
    }
    if (work->x314_ > 40) {
        work->x254_ &= ~kNoticedOut;
        STEP(work, kStepDone);
    } else {
        work->x314_++;
    }
}

/* Another one is there already: he leaves it to him. */
static void LeaveToHelp(WatcherWork* work) {
    if (IsHelped(work)) {
        if (work->x2d8_->mActs->mOut == 2) {
            work->x30c_ = kStepLeave;
        } else {
            work->x30c_ = kStepSearch;
        }
        work->x314_ = 0;
    }
}

static void NoticeAgain(WatcherWork* work) {
    if (work->mNoticed & 0x40) {
        fn_7F13FB78(work);
    }
}

void fn_7F13F9A4(WatcherWork* work) {
    if (fn_7F16E968(work->x284_) == NULL && work->x30c_ != kStepGone) {
        STEP(work, kStepGone);
        return;
    }
    switch (work->x30c_) {
    case kStepSign:
        Sign(work);
        break;
    case kStepGlassTake:
        GlassTake(work);
        break;
    case kStepGlassLook:
        GlassLook(work);
        break;
    case kStepTurn:
        Turn(work);
        break;
    case kStepDecide:
        Decide(work);
        break;
    case kStepSearch:
        Search(work);
        break;
    case kStepWonder:
        Wonder(work);
        break;
    case kStepGo:
        Go(work);
        LeaveToHelp(work);
        break;
    case kStepGoNear:
        GoNear(work);
        LeaveToHelp(work);
        break;
    case kStepShake:
        Shake(work);
        break;
    case kStepRadioTake:
        RadioTake(work);
        break;
    case kStepRadioTalk:
        RadioTalk(work);
        break;
    case kStepRadioBroken:
        RadioBroken(work);
        break;
    case kStepAlarmGo:
        AlarmGo(work);
        break;
    case kStepAlarmGoNear:
        AlarmGoNear(work);
        break;
    case kStepAlarmReached:
        AlarmReached(work);
        break;
    case kStepWithoutRadio:
        WithoutRadio(work);
        break;
    case kStepWatch:
        Watch(work);
        break;
    case kStepReport:
        Report(work);
        break;
    case kStepKick:
        Kick(work);
        break;
    case kStepLeave:
        Leave(work);
        break;
    case kStepLeaveLater:
        LeaveLater(work);
        break;
    case kStepFace:
        FaceHim(work);
        break;
    case kStepAngry:
        Angry(work);
        break;
    case kStepLost:
        Lost(work);
        NoticeAgain(work);
        break;
    case kStepGone:
        Gone(work);
        break;
    case kStepDone:
        WatcherStepDone(work);
        break;
    }
}

/* Begins when he sees somebody who is out, x2d8_. */
void fn_7F13FB78(WatcherWork* work) {
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    fn_7F1292D0(work);
    work->x254_ = kNoticedOut;
    work->x288_ = work->x284_;
    work->x284_ = work->x2d8_->x138_;
    fn_7F12D9E0(&work->mGoal, &work->x2d8_->mControl->mPosition, work->x2d8_->mControl->mMap);
    work->mActs->mAimAt = work->x2d8_->mControl->mPosition;
    if (work->x2d8_->x324_ & 0x100) {
        work->x30c_ = kStepSign;
        work->mLookColor = 2;
    } else if (work->x2d8_->mActs->mFlagsBefore & 0x800000000LL) {
        work->x30c_ = kStepSign;
        work->mLookColor = 2;
    } else if ((work->x2d8_->mActs->mFlags & (kActsStands | kActsHeld)) || (work->x2d8_->mActs->mTouchFlags & 4LL)
               || (work->x2d8_->mActs->mFlags & kActsRises) == kActsRises) {
        work->x30c_ = kStepWonder;
        work->mLookColor = 3;
    } else {
        work->x30c_ = kStepSign;
        work->mLookColor = 2;
    }
    work->x318_ = 0;
    work->x314_ = 0;
    work->mActs->xf4e_ = kGoesWalking;
    if (!(work->x330_ & 0x400)) {
        fn_7F16DD8C(work);
    }
}
