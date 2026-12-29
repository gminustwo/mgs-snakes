#include "Game/Watcher.h"

#include "Engine/GameState.h"
#include "Engine/Vector.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/Status.h"

/* What the guard does after somebody hurt him or he lost sight of an enemy (WatcherWork.x254_ 0x20): he looks for him, first with his
 * binoculars, calls for help by radio or runs to where the alarm is, and sees to his wounds. Two other files have most of the radio
 * part again (WatcherWake.c). What most of the bits mean is a guess. */

enum {                              /* WatcherActs.mOrders here */
    kOrderStand = 1,
    kOrderRadio = 2,                /* takes the radio, */
    kOrderRadioAway = 3,            /* puts it away */
    kOrderArm = 4,                  /* a hand goes to the hurt arm */
    kOrderRadioTalk = 5,
    kOrderPlace = 6,
    kOrderGlassTake = 7,            /* the binoculars */
    kOrderGlassLook = 8,
    kOrderGoggles = 9,
    kOrderWounds = 10
};

enum {                              /* WatcherWork.x30c_ */
    kStepNone = 0,
    kStepSign = 1,
    kStepGlassTake = 2,
    kStepGoggles = 3,
    kStepDecide = 4,
    kStepGlassLook = 5,
    kStepChoose = 6,
    kStepZone = 7,                  /* goes to a zone out of the way */
    kStepWounds = 8,
    kStepAbout = 9,                 /* looks to the left and to the right */
    kStepRadioTake = 10,
    kStepRadioBroken = 11,
    kStepRadioTalk = 12,
    kStepAlarmGo = 13,
    kStepAlarmGoNear = 14,
    kStepAlarmReached = 15,
    kStepWithoutRadio = 16,
    kStepWait = 17,                 /* for others that call already */
    kStepSearch = 18,               /* aims into the zones around */
    kStepDoorGo = 19,
    kStepDoor = 20,
    kStepDone = 21
};

enum { kNoticedHurt = 0x20 };       /* WatcherWork.x254_ */

#define STEP(work, step) ((work)->x30c_ = (step), (work)->x314_ = 0)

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
    case kOrderRadio:
        fn_7F1159D8(acts, fn_7F127518, 0x5F, orders);
        break;
    case kOrderRadioAway:
        acts->mMotion = 0x19;
        acts->xfd8_ = acts->mOrders;
        acts->mTime = 600;
        return 0;
    case kOrderGlassTake:
        fn_7F1159D8(acts, fn_7F1287D8, 6, orders);
        break;
    case kOrderGlassLook:
        fn_7F1159D8(acts, fn_7F128930, 7, orders);
        break;
    case kOrderGoggles:
        fn_7F1159D8(acts, fn_7F127E14, 0x15, orders);
        break;
    case kOrderArm:
        fn_7F1159D8(acts, fn_7F127940, 0xA, orders);
        break;
    case kOrderRadioTalk:
        fn_7F1159D8(acts, fn_7F127290, 0x5D, orders);
        break;
    case kOrderPlace:
        fn_7F1159D8(acts, fn_7F128EBC, fn_7F126174(acts), orders);
        break;
    case kOrderWounds:
        fn_7F1159D8(acts, fn_7F12801C, 0xC1, orders);
        break;
    }
    return 1;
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
    }
    if (work->x314_ == 1 && (work->mActs->xf0e_ & 0xC) != 0xC) {
        work->mActs->mWantedYaw = work->x184_;
    }
    if (work->x314_ > 30) {
        if (work->mActs->xf0e_ & 0xF) {
            if (work->x258_ == 4) {
                work->x30c_ = kStepDecide;
            } else if (work->x32c_ & 0x20) {
                work->x30c_ = work->mActs->mFace->mGoggles == 1 ? kStepGoggles : kStepDecide;
            } else if (work->mSnakeDistance < work->mLookLength + work->mLookLength / 2) {
                work->x30c_ = kStepDecide;
            } else {
                work->x30c_ = work->mActs->mTraits & 0x200000 ? kStepDecide : kStepGlassTake;
            }
        } else {
            work->x30c_ = kStepDecide;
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
    if (work->mActs->xf4c_) {
        work->mActs->mOrders = kOrderGlassLook;
        STEP(work, kStepGlassLook);
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void GlassLook(WatcherWork* work) {
    work->mActs->mOrders = kOrderGlassLook;
    work->x334_ = 0x10;
    if (work->x314_ > 90) {
        STEP(work, kStepChoose);
    } else {
        work->x314_++;
    }
}

static void GogglesDown(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderGoggles;
    }
    if (work->mActs->xf4c_) {
        STEP(work, kStepDecide);
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void Decide(WatcherWork* work) {
    s32 distance;

    if (work->x314_ == 0 && (work->x330_ & 0x400)) {
        STEP(work, kStepChoose);
        return;
    }
    if (work->x314_ > 30) {
        if ((work->mActs->xf0e_ & 0xC) != 0xC) {
            work->x30c_ = kStepChoose;
        } else if ((work->mActs->xf0e_ & 3) == 3) {
            work->x30c_ = kStepWait;
        } else if (fn_7F16F65C(work, 8, &distance) != NULL && distance < work->x234_) {
            work->x30c_ = kStepSearch;
        } else {
            Call(work, 0x1C000006, kNoticedHurt);
        }
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void Choose(WatcherWork* work) {
    s32 distance;

    if (work->x314_ == 4) {
        if (work->x330_ & 0x400) {
            work->x30c_ = kStepSearch;
            return;
        }
        if ((work->mActs->xf0e_ & 3) == 3 || (work->x324_ & 4)) {
            Call(work, 0x1C000006, kNoticedHurt);
            work->x314_ = 0;
        } else if (gState->x13e_ == 2) {
            if (work->mActs->xf0e_) {
                fn_7F12DCEC(&work->mGoal, work->mControl->mPlace & 0xFF, work->mControl->mMap);
                work->x30c_ = kStepZone;
                work->mActs->xf4e_ = kGoesRunning;
            } else {
                work->x254_ &= ~kNoticedHurt;
                work->x324_ = 0;
                work->x30c_ = kStepDone;
            }
        } else if (fn_7F16F65C(work, 8, &distance) != NULL && distance < work->x234_) {
            work->x30c_ = kStepSearch;
        } else {
            Call(work, 0x1C000006, kNoticedHurt);
        }
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void Search(WatcherWork* work) {
    s32 zone;
    s32 distance;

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
        if (fn_7F129390() || (work->x330_ & 0x400)) {
            if (work->mActs->xf0e_) {
                if ((work->mActs->xf0e_ & 0xC) != 0xC) {
                    fn_7F12DCEC(&work->mGoal, work->mControl->mPlace & 0xFF, MapBitAgain(PlaceMap(work->mControl->mPlace)));
                    work->x30c_ = kStepZone;
                    work->mActs->xf4e_ = kGoesRunning;
                } else {
                    work->x30c_ = kStepWounds;
                }
            } else {
                work->x254_ &= ~kNoticedHurt;
                work->x324_ = 0;
                work->x30c_ = kStepDone;
            }
        } else if (fn_7F16F65C(work, 8, &distance) != NULL && distance < work->x234_) {
            work->x30c_ = kStepSearch;
        } else {
            Call(work, 0x1C000006, kNoticedHurt);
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

static void ZoneGo(WatcherWork* work) {
    if (work->x330_ & 0x400) {
        STEP(work, kStepDoorGo);
        return;
    }
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        STEP(work, kStepWounds);
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void DoorGo(WatcherWork* work) {
    if (work->x314_ == 0) {
        if ((s8)fn_7F13AE9C()) {
            work->mActs->mOrders = kOrderPlace;
            STEP(work, kStepDoor);
            return;
        }
        fn_7F13AEC8(work, work->x30c_);
    } else if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        fn_7F13AFA8(1);
        STEP(work, kStepDoor);
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void Wounds(WatcherWork* work) {
    work->mActs->mOrders = kOrderWounds;
    if (work->mActs->xf4c_ || work->x314_ > 500) {
        work->x254_ &= ~kNoticedHurt;
        work->x324_ = 0;
        STEP(work, kStepDone);
    } else {
        work->x314_++;
    }
}

static void LookAbout(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mWantedYaw = work->x184_;
    }
    if (work->x314_ == 180) {
        fn_7F12A928(work->mActs, 12, 0x8005);
    }
    if (work->x314_ > 60 && work->x314_ < 120) {
        work->x334_ |= 0x800;
        work->mActs->mAimYaw = work->mControl->mTurn.y + 0x200;
    } else if (work->x314_ > 120 && work->x314_ < 180) {
        work->x334_ |= 0x800;
        work->mActs->mAimYaw = work->mControl->mTurn.y - 0x200;
    }
    if (work->x314_ == 240) {
        work->x254_ &= ~kNoticedHurt;
        work->x324_ = 0;
        work->mActs->xf4e_ = kGoesWalking;
        STEP(work, kStepDone);
    } else {
        work->x314_++;
    }
}

static void Wait(WatcherWork* work) {
    work->x314_++;
}

static void Done(WatcherWork* work) {
    work->x314_++;
}

void fn_7F13AC14(WatcherWork* work) {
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
    case kStepGoggles:
        GogglesDown(work);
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
    case kStepDecide:
        Decide(work);
        break;
    case kStepChoose:
        Choose(work);
        break;
    case kStepSearch:
        Search(work);
        break;
    case kStepZone:
        ZoneGo(work);
        break;
    case kStepWounds:
        Wounds(work);
        break;
    case kStepAbout:
        LookAbout(work);
        break;
    case kStepWait:
        Wait(work);
        break;
    case kStepDoorGo:
        DoorGo(work);
        break;
    case kStepDoor:
        fn_7F13C4D4(work);
        break;
    case kStepDone:
        Done(work);
        break;
    }
}

/* Begins when he was hurt. */
void fn_7F13ACF8(WatcherWork* work) {
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    work->x254_ = kNoticedHurt;
    work->x30c_ = kStepSign;
    if (work->x324_ & 1) {
        work->x314_ = 1;
    } else {
        work->x314_ = 0;
    }
    work->x318_ = 0;
    work->mActs->xf4e_ = kGoesRunning;
    work->mLookColor = 2;
    work->x324_ |= 2;
}

/* Begins when that was some time ago. */
void fn_7F13AD7C(WatcherWork* work) {
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    fn_7F1292D0(work);
    work->x254_ = kNoticedHurt;
    work->x318_ = 0;
    work->mActs->xf4e_ = kGoesWalking;
    work->mLookColor = 2;
    if ((work->mActs->xf0e_ & 3) == 3) {
        Call(work, 0x1C000006, kNoticedHurt);
    } else {
        STEP(work, kStepWounds);
    }
}
