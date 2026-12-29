#include "Game/Watcher.h"

#include "Engine/GameState.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/MapBoxes.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Runtime/String.h"

/* How the guard fights (WatcherWork.x254_ 0x100): he turns to Snake, calls for help by radio, shoots, loads, strikes when Snake is near,
 * or runs to where the alarm is given. The same against somebody else (WatcherWork.x194_). What most of the bits mean is a guess. */

enum {                              /* WatcherActs.mOrders here */
    kOrderAim = 1,
    kOrderSign = 2,
    kOrderStand = 3,
    kOrderStart = 4,
    kOrderRadio = 5,                /* takes the radio, */
    kOrderRadioAway = 6,            /* puts it away */
    kOrderArm = 7,                  /* a hand goes to the hurt arm */
    kOrderBlow = 8,
    kOrderShoot = 9,
    kOrderLoad = 10,
    kOrderKick = 11,
    kOrderWounds = 12,
    kOrderPlace = 13
};

enum {                              /* motions; those with 0x10 in mTraits have none for the radio */
    kMotionStand = 0,
    kMotionRadioAway = 0x19,
    kMotionRadio = 0x5F
};

enum {                              /* WatcherWork.x30c_ */
    kStepAim = 0,
    kStepSign = 1,
    kStepSignLoud = 2,
    kStepNoiseNear = 3,             /* a noise was all he noticed */
    kStepNoise = 4,
    kStepNoiseFar = 5,
    kStepRadioTalk = 6,
    kStepRadioTurn = 7,             /* the same, and he looks around */
    kStepFight = 8,
    kStepShoot = 9,
    kStepCover = 10,                /* while others call */
    kStepCoverShoot = 11,
    kStepCoverLoad = 12,
    kStepCoverBlow = 13,
    kStepRadioTake = 14,
    kStepRadioBroken = 15,
    kStepLowered = 16,
    kStepBegin = 17,
    kStepLoad = 18,
    kStepBlow = 19,
    kStepAlarmGo = 20,
    kStepFlee = 21,
    kStepSignOther = 22,
    kStepOther = 24,                /* those against somebody else */
    kStepOtherShoot = 25,
    kStepOtherLoad = 26,
    kStepOtherWait = 27,
    kStepOtherGo = 28,
    kStepOtherNear = 29,
    kStepAlarmReached = 30,
    kStepSignAgain = 31,
    kStepBlowFirst = 32,
    kStepOtherWounds = 33,
    kStepAlarmGoNear = 34,
    kStepDoorGo = 35,
    kStepDoor = 36,
    kStepDoorWait = 37
};

enum { kNoticedFight = 0x100 };     /* WatcherWork.x254_ */

enum { kShots = 31 };               /* then he has to load */

#define STEP(work, step) ((work)->x30c_ = (step), (work)->x314_ = 0)

static u8 sDoorIsShut;              /* 805710E0  a guess */
static u8 sFlag;                    /* 805710E1 */

static const Vec4 kInside = {6375.0f, 0.0f, -19225.0f, 0.0f};
static const Vec4 kOutside = {7662.0f, 0.0f, -19250.0f, 0.0f};
static const Vec4 kElsewhere = {250.0f, 0.0f, -8125.0f, 0.0f};

void fn_7F13AE30(void) {
    fn_7F13AFA8(0);
}

void fn_7F13AE54(s8 on) {
    sDoorIsShut = on;
    if (on) {
        gState->x15d4_ |= 0x10;
    } else {
        gState->x15d4_ &= ~0x10;
    }
}

s32 fn_7F13AE9C(void) {
    return sDoorIsShut;
}

void fn_7F13AEAC(s8 on) {
    sFlag = on;
}

s32 fn_7F13AEB8(void) {
    return sFlag;
}

/* He runs to the place behind the door. */
void fn_7F13AEC8(WatcherWork* work, s32 step) {
    s32 zone;
    s32 map = fn_7F103FC0(0, &kOutside, &zone);

    fn_7F12DC24(&work->mGoal, zone, map);
    work->x30c_ = step;
    work->mActs->xf4e_ = kGoesRunning;
    work->x314_ = 0;
    fn_7F13AFA8(0);
}

void fn_7F13AF3C(WatcherWork* work, s32 step) {
    s32 zone;
    s32 map = fn_7F103FC0(0, &kElsewhere, &zone);

    fn_7F12DC24(&work->mGoal, zone, map);
    work->x30c_ = step;
    work->mActs->xf4e_ = kGoesRunning;
    work->x314_ = 0;
}

/* Asks the door between the two places to open or close. */
void fn_7F13AFA8(s32 isShut) {
    s32 isOn;
    s32 inside;
    s32 outside;
    s32 map;
    ZoneDoor* door;
    s32 zone = 0;

    map = fn_7F103FC0(0, &kInside, &zone);
    inside = PlaceMake(MapNumber(map), zone, zone);
    map = fn_7F103FC0(0, &kOutside, &zone);
    outside = PlaceMake(MapNumber(map), zone, zone);
    isOn = isShut != 0;
    door = ZoneDoorBetween(inside, outside);
    if (door != NULL) {
        ZoneDoorAsk(door, 100, isShut, isOn);
    }
}

/* Has a motion once, then stands. */
static void ActSign(WatcherActs* acts, s32 time) {
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, 0xFFFFFF, 40, 3);
        acts->mFace->mStars = 2;
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 1;
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        acts->mFace->mStars = 1;
        return;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & 4) {
        acts->xf4c_ = 1;
        acts->mFace->mStars = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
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
    case kOrderSign:
        fn_7F1159D8(acts, ActSign, fn_7F126314(acts), orders);
        break;
    case kOrderStand:
        fn_7F1159D8(acts, fn_7F127290, fn_7F1261DC(acts), orders);
        break;
    case kOrderAim:
        motion = fn_7F126274(acts);
        fn_7F1159D8(acts, fn_7F1281BC, motion, acts->mOrders);
        break;
    case kOrderBlow:
        fn_7F1159D8(acts, fn_7F1282B8, 0x57, orders);
        break;
    case kOrderShoot:
        motion = fn_7F126274(acts);
        fn_7F1159D8(acts, fn_7F128510, motion, acts->mOrders);
        break;
    case kOrderLoad:
        fn_7F1159D8(acts, fn_7F128684, acts->mTraits & 0x4000 ? 0x159 : 0x40, orders);
        break;
    case kOrderKick:
        fn_7F1159D8(acts, fn_7F1284D8, 0xF7, orders);
        break;
    case kOrderRadio:
        fn_7F1159D8(acts, fn_7F127518, acts->mTraits & 0x10 ? kMotionStand : kMotionRadio, orders);
        break;
    case kOrderArm:
        fn_7F1159D8(acts, fn_7F127940, 0xA, orders);
        break;
    case kOrderStart:
        fn_7F1159D8(acts, fn_7F127434, 0x13, orders);
        break;
    case kOrderWounds:
        fn_7F1159D8(acts, fn_7F12801C, 0xC1, orders);
        break;
    case kOrderRadioAway:
        acts->mMotion = acts->mTraits & 0x10 ? kMotionStand : kMotionRadioAway;
        acts->xfd8_ = acts->mOrders;
        acts->mTime = 600;
        return 0;
    case kOrderPlace:
        fn_7F1159D8(acts, fn_7F128EBC, fn_7F126174(acts), orders);
        break;
    }
    return 1;
}

/* Now everybody knows. */
static void Alarm(WatcherWork* work) {
    if (!(work->x330_ & 0x400)) {
        if (work->x324_ & 0x1000) {
            fn_7F16E364(1);
        }
        if (work->x324_ & 0x2000) {
            fn_7F16E364(2);
        }
    }
    work->mAlarm = 0x400;
}

static void Begin(WatcherWork* work) {
    if (work->x314_ == 0) {
        STEP(work, kStepSign);
    } else {
        work->x314_++;
    }
}

static void Sign(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderSign;
        fn_7F12A928(work->mActs, 12, 0x8000);
        if (!(gGameStatus & 1)) {
            SoundPlayAt(0x53, &work->mActs->mControl->mPosition, 1);
            fn_7F171C94();
        }
    }
    if (work->mActs->xf4c_) {
        if (work->x330_ & 0x400) {
            work->x30c_ = kStepDoorGo;
        } else {
            if (fn_7F129460(work->mActs) && gState->x13e_ != 2) {
                fn_7F16D914(0x20008003, work);
            }
            work->x30c_ = kStepAim;
        }
        work->x254_ = 0;
        Alarm(work);
        work->x314_ = 0;
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void SignAgain(WatcherWork* work) {
    if (work->x314_ == 1) {
        if (fn_7F129460(work->mActs) && gState->x13e_ != 2) {
            fn_7F16D914(0x20008003, work);
        }
        work->x254_ = 0;
        Alarm(work);
        STEP(work, kStepAim);
    } else {
        work->mActs->mWantedYaw = work->x184_;
        work->x314_++;
    }
}

static void DoorWait(WatcherWork* work) {
    if (work->x314_ == 1) {
        STEP(work, kStepDoorGo);
    } else {
        work->mActs->mWantedYaw = work->x184_;
        work->x314_++;
    }
}

static void SignLoud(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderSign;
        fn_7F12A928(work->mActs, 12, 0x8000);
        if (work->x330_ & 0x400) {
            fn_7F16D090(0x749, work);
        } else {
            fn_7F16D01C(0x148, work);
            NoiseMake(8, &work->mActs->mControl->mPosition, work->mActs->mControl->mMapBit);
        }
        if (!(gGameStatus & 1)) {
            SoundPlayAt(0x53, &work->mActs->mControl->mPosition, 1);
            fn_7F171C94();
        }
    }
    if (work->x314_ > 6 && work->mSnakeDistance < 1000 && !(gSnakeStatus & 0x620)) {
        if (work->x330_ & 0x400) {
            STEP(work, kStepDoorGo);
            return;
        }
        STEP(work, kStepFight);
        SoundPlayAt(300 + work->mActs->mFiles->x18_[3] % 4, &work->mActs->mControl->mPosition, 1);
        return;
    }
    if (work->mActs->xf4c_) {
        if (work->x330_ & 0x400) {
            work->x30c_ = kStepDoorGo;
        } else if (work->x32c_ & 0x10000) {
            if (gState->x13e_ != 2) {
                fn_7F16D914(0x20008003, work);
            }
            work->x254_ = 0;
            Alarm(work);
            STEP(work, kStepAim);
        } else {
            work->x30c_ = kStepFight;
        }
        work->x314_ = 0;
        if (!(work->x330_ & 0x400)) {
            SoundPlayAt(300 + work->mActs->mFiles->x18_[3] % 4, &work->mActs->mControl->mPosition, 1);
        }
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void SignOther(WatcherWork* work) {
    s32 distance;

    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderSign;
        fn_7F12A928(work->mActs, 12, 0x8000);
        fn_7F16D01C(0x148, work);
        NoiseMake(8, &work->mActs->mControl->mPosition, work->mActs->mControl->mMapBit);
        if (!(gGameStatus & 1)) {
            SoundPlayAt(0x53, &work->mActs->mControl->mPosition, 1);
            fn_7F171C94();
        }
    }
    if (work->mActs->xf4c_) {
        if (fn_7F129460(work->mActs)) {
            if (gState->x13e_ != 2) {
                fn_7F16D914(0x20008003, work);
            }
            work->x254_ = 0;
            Alarm(work);
            STEP(work, kStepAim);
            return;
        }
        if (gState->x13e_ == 2) {
            work->x254_ = 0;
            Alarm(work);
            STEP(work, kStepAim);
            return;
        }
        if (work->x324_ & 4) {
            work->x30c_ = kStepOther;
        } else if (fn_7F16F65C(work, 8, &distance) != NULL && distance < work->x234_ && fn_7F16DDD0() < 2) {
            work->x30c_ = kStepCover;
        } else if (work->x186_ == 3) {
            work->x30c_ = kStepFight;
        } else {
            work->x320_ |= 8;
            work->x30c_ = kStepRadioTake;
            if (lbl_80571100 & 1) {
                work->x2ec_ = 0x2C000004;
            } else {
                work->x2ec_ = 0x2C000000;
            }
        }
        work->x314_ = 0;
        return;
    }
    if (work->x324_ & 0x1000) {
        work->mActs->mWantedYaw = work->x184_;
    } else if (work->x324_ & 0x2000) {
        work->mActs->mWantedYaw = work->x194_.x18_;
    }
    work->x314_++;
}

static void RadioTake(WatcherWork* work) {
    if (!(work->x330_ & 0x400)) {
        work->x320_ |= 8;
        if (work->x314_ == 0) {
            work->mActs->mOrders = kOrderRadio;
        }
        if (work->mActs->xf4c_ == 3) {
            if ((work->mFace.xac_ & 0x10000) || (gGameStatus & 0x10)) {
                work->x30c_ = kStepRadioBroken;
            } else {
                work->x30c_ = work->x186_ == 3 ? kStepRadioTalk : kStepRadioTurn;
            }
            work->x314_ = 0;
            return;
        }
        if (work->x324_ & 0x1000) {
            work->mActs->mWantedYaw = work->x184_;
        } else if (work->x324_ & 0x2000) {
            work->mActs->mWantedYaw = work->x194_.x18_;
        }
    } else {
        STEP(work, kStepDoorGo);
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
        NoiseMake(8, &work->mActs->mControl->mPosition, work->mActs->mControl->mMapBit);
    }
    if (work->x314_ < work->x318_ && ((work->mFace.xac_ & 0x10000) || (gGameStatus & 0x10))) {
        fn_7F16DC0C(work);
        STEP(work, kStepRadioBroken);
        return;
    }
    if (work->x314_ == work->x318_) {
        work->mActs->mOrders = kOrderRadioAway;
        Alarm(work);
    }
    if (work->mActs->xf4c_ == 1) {
        work->x254_ = 0;
        STEP(work, kStepAim);
        return;
    }
    if (work->x324_ & 0x1000) {
        work->mActs->mWantedYaw = work->x184_;
    } else if (work->x324_ & 0x2000) {
        work->mActs->mWantedYaw = work->x194_.x18_;
    }
    work->x314_++;
}

static void RadioTurn(WatcherWork* work) {
    work->x320_ |= 8;
    if (work->x314_ == 0) {
        work->x318_ = fn_7F16D914(work->x2ec_, work);
        if (work->x318_ < 0) {
            work->x318_ = 240;
        }
        fn_7F129438(work, &work->mControl->mPosition, work->mControl->mMap);
        NoiseMake(8, &work->mActs->mControl->mPosition, work->mActs->mControl->mMapBit);
    }
    if (work->x186_ == 3) {
        work->mActs->mWantedYaw = work->x184_;
    } else if (work->x314_ > 60 && work->x314_ < 120) {
        work->x334_ |= 0x800;
        work->mActs->mAimYaw = work->mControl->mTurn.y + 0x200;
    } else if (work->x314_ > 120 && work->x314_ < 180) {
        work->x334_ |= 0x800;
        work->mActs->mAimYaw = work->mControl->mTurn.y - 0x200;
    }
    if (work->x314_ < work->x318_ && ((work->mFace.xac_ & 0x10000) || (gGameStatus & 0x10))) {
        fn_7F16DC0C(work);
        STEP(work, kStepRadioBroken);
        return;
    }
    if (work->x314_ == work->x318_) {
        work->mActs->mOrders = kOrderRadioAway;
        Alarm(work);
    }
    if (work->mActs->xf4c_ == 1) {
        work->x254_ = 0;
        STEP(work, kStepAim);
    } else {
        work->x314_++;
    }
}

static void RadioBroken(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderArm;
    }
    if (work->x314_ == 115) {
        work->x324_ |= 4;
    }
    if (work->mActs->xf4c_ == 1) {
        if (work->x324_ & 0x1000) {
            work->x30c_ = kStepFight;
        } else if (work->x324_ & 0x2000) {
            work->x30c_ = kStepOther;
        } else {
            work->x30c_ = kStepFight;
        }
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void NoiseSign(WatcherWork* work) {
    s32 distance;

    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8000);
        if (!(gGameStatus & 1)) {
            SoundPlayAt(0x53, &work->mActs->mControl->mPosition, 1);
            fn_7F171C94();
        }
    }
    if (work->x314_ > 30) {
        work->mActs->mOrders = kOrderSign;
        if (work->mActs->xf4c_) {
            if (work->x330_ & 0x400) {
                work->x30c_ = kStepDoorGo;
            } else if (fn_7F129460(work->mActs)) {
                if (gState->x13e_ != 2) {
                    fn_7F16D914(0x20008003, work);
                }
                work->x254_ = 0;
                fn_7F1701B4(&work->mGoal.mAt, work->mGoal.mMap);
                work->mAlarm = 0x400;
                STEP(work, kStepAim);
                return;
            } else if (work->x32c_ & 0x10000) {
                if (gState->x13e_ != 2) {
                    fn_7F16D914(0x20008003, work);
                }
                work->x254_ = 0;
                fn_7F1701B4(&work->mGoal.mAt, work->mGoal.mMap);
                work->mAlarm = 0x400;
                STEP(work, kStepAim);
                return;
            } else if ((work->x324_ & 4) || (work->mActs->xf0e_ & 3) == 3) {
                fn_7F12DA40(work, &work->mGoal);
                work->x30c_ = kStepAlarmGo;
                fn_7F1701B4(&work->mGoal.mAt, work->mGoal.mMap);
            } else {
                fn_7F1701B4(&work->mGoal.mAt, work->mGoal.mMap);
                if (fn_7F16F65C(work, 8, &distance) != NULL && distance < work->x234_ && fn_7F16DDD0() < 2) {
                    work->x30c_ = kStepCover;
                } else {
                    work->x320_ |= 8;
                    work->x30c_ = kStepRadioTake;
                    if (lbl_80571100 & 1) {
                        work->x2ec_ = 0x2C000004;
                    } else {
                        work->x2ec_ = 0x2C000000;
                    }
                }
            }
            work->x314_ = 0;
            return;
        }
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
    }
    work->x314_++;
}

static void NoiseHeard(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderSign;
        fn_7F12A928(work->mActs, 12, 0x8000);
        if (!(gGameStatus & 1)) {
            SoundPlayAt(0x53, &work->mActs->mControl->mPosition, 1);
            fn_7F171C94();
        }
    }
    if (work->mActs->xf4c_) {
        work->x254_ = 0;
        work->mAlarm = 0x400;
        if (work->x330_ & 0x400) {
            work->x30c_ = kStepDoorGo;
        } else {
            fn_7F1701B4(&work->mGoal.mAt, work->mGoal.mMap);
            work->x30c_ = kStepAim;
        }
        work->x314_ = 0;
        return;
    }
    work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
    work->x314_++;
}

static void NoiseHeardFar(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderStart;
        fn_7F12A928(work->mActs, 12, 0x8000);
        if (!(gGameStatus & 1)) {
            SoundPlayAt(0x53, &work->mActs->mControl->mPosition, 1);
            fn_7F171C94();
        }
    }
    if (work->mActs->xf4c_) {
        work->x254_ = 0;
        work->mAlarm = 0x400;
        if (work->x330_ & 0x400) {
            work->x30c_ = kStepDoorGo;
        } else {
            fn_7F1701B4(&work->mGoal.mAt, work->mGoal.mMap);
            work->x30c_ = kStepAim;
        }
        work->x314_ = 0;
        return;
    }
    work->x314_++;
}

static void AlarmGo(WatcherWork* work) {
    fn_7F12DA40(work, &work->mGoal);
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        STEP(work, kStepAlarmReached);
        return;
    }
    if (work->x186_ == 3 && work->mSnakeDistance < 1000 && !(work->mActs->xf0e_ & 0xC) && !(gSnakeStatus & 0x620)) {
        STEP(work, kStepBlowFirst);
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void AlarmGoNear(WatcherWork* work) {
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 250) < 0) {
        STEP(work, kStepAlarmReached);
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
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

/* He stays behind the door until Snake has gone. */
void fn_7F13C4D4(WatcherWork* work) {
    work->mActs->mOrders = kOrderPlace;
    if (work->x314_ == 0 && !(s8)fn_7F13AE9C()) {
        fn_7F13AFA8(1);
    }
    fn_7F13AE54(1);
    if (work->x314_ > 360 && !(work->x314_ & 63) && gState->x13e_ != 1 && gState->x13e_ != 2
        && !MapBoxHolds(gSnakeControl->mMap, &gSnakePosition, 0x8E42A8)) {
        fn_7F13AE54(0);
        fn_7F13AFA8(0);
        fn_7F168C44(work);
        work->mActs->xf4e_ = kGoesWalking;
        work->x324_ = 0;
        return;
    }
    work->x314_++;
}

static void AlarmReached(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mFace.xac_ &= ~0x10000;
        fn_7F12C0EC(work->mActs);
        work->x318_ = fn_7F16D914(0x1C000006, work);
        if (work->x318_ < 0) {
            work->x318_ = 240;
        }
    }
    if (work->x314_ == work->x318_) {
        fn_7F16F938(lbl_80571120);
        work->x324_ |= 0x10000;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void Flee(WatcherWork* work) {
    if (!(work->x330_ & 0x400)) {
        if (fn_7F12D240(work->mState, &work->mGoal, work->mControl, work->x314_)) {
            work->x320_ |= 8;
            work->x30c_ = kStepRadioTake;
            work->x2ec_ = 0x2C000004;
            work->x314_ = 0;
            return;
        }
    } else if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        STEP(work, kStepDoor);
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void BlowFirst(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = work->mActs->xf0e_ & 1 ? kOrderKick : kOrderBlow;
    }
    if (work->mActs->xf4c_ || work->x314_ > 120) {
        fn_7F12DA40(work, &work->mGoal);
        STEP(work, kStepAlarmGo);
    } else {
        work->x314_++;
    }
}

static void Blow(WatcherWork* work) {
    s32 zone;

    if (work->x314_ == 0) {
        work->mActs->mOrders = work->mActs->xf0e_ & 1 ? kOrderKick : kOrderBlow;
    }
    if (work->mActs->xf4c_) {
        if (work->x32c_ & 0x10000) {
            if (gState->x13e_ != 2) {
                fn_7F16D914(0x20008003, work);
            }
            work->x254_ = 0;
            Alarm(work);
            STEP(work, kStepAim);
            return;
        }
        if (work->x324_ & 4) {
            fn_7F12DA40(work, &work->mGoal);
            work->x30c_ = kStepAlarmGo;
        } else {
            zone = fn_7F12A5CC(work->mControl, gSnakeControl);
            fn_7F12DC24(&work->mGoal, zone, work->mControl->mMap);
            work->x30c_ = kStepFlee;
        }
        work->mActs->xf4e_ = kGoesRunning;
        work->x314_ = 0;
        return;
    }
    work->x314_++;
}

static void Shoot(WatcherWork* work) {
    s32 zone;

    if (work->x28c_ >= kShots) {
        STEP(work, kStepLoad);
        return;
    }
    if (work->x314_ % 4 == 0 && !(work->x330_ & 0x400)) {
        if ((work->x314_ > 6 && rand() % 3 == 0) || ((work->mActs->mTraits & 0x10) && work->x28c_ > 0)) {
            if (work->x324_ & 4) {
                work->x324_ |= 0x100;
                fn_7F12DA40(work, &work->mGoal);
                work->x30c_ = kStepAlarmGo;
            } else {
                zone = fn_7F12A5CC(work->mControl, gSnakeControl);
                fn_7F12DC24(&work->mGoal, zone, work->mControl->mMap);
                work->x30c_ = kStepFlee;
            }
            work->mActs->xf4e_ = kGoesRunning;
            work->x314_ = 0;
            return;
        }
        work->mActs->mOrders = kOrderShoot;
        work->x28c_++;
    } else {
        work->mActs->mOrders = kOrderAim;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void Load(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderLoad;
        work->x28c_ = 0;
    }
    if (work->mActs->xf4c_) {
        STEP(work, kStepFight);
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void Lowered(WatcherWork* work) {
    if (!(work->mActs->xf0e_ & 1)) {
        work->mActs->mOrders = kOrderAim;
    }
    if (work->x186_ == 3) {
        STEP(work, kStepFight);
        return;
    }
    if (work->x314_ > 15) {
        STEP(work, kStepFight);
        return;
    }
    if (!(work->mActs->xf0e_ & 1)) {
        work->mActs->mWantedYaw = work->x184_;
    }
    work->x314_++;
}

static void Fight(WatcherWork* work) {
    s32 zone;

    if (!(work->mActs->xf0e_ & 1)) {
        work->mActs->mOrders = kOrderAim;
    }
    if (work->x314_ == 5 && work->x186_ != 3) {
        if (work->x32c_ & 0x10000) {
            if (gState->x13e_ != 2) {
                fn_7F16D914(0x20008003, work);
            }
            Alarm(work);
            work->x254_ = 0;
            work->mAlarm = 0x400;
            work->x30c_ = kStepAim;
        } else if ((work->x324_ & 4) || (work->mActs->xf0e_ & 3) == 3) {
            work->x324_ |= 0x100;
            fn_7F12DA40(work, &work->mGoal);
            work->x30c_ = kStepAlarmGo;
        } else {
            zone = fn_7F12A5CC(work->mControl, gSnakeControl);
            fn_7F12DC24(&work->mGoal, zone, work->mControl->mMap);
            work->x30c_ = kStepFlee;
        }
        work->mActs->xf4e_ = kGoesRunning;
        work->x314_ = 0;
        return;
    }
    if (work->x314_ > 6) {
        if ((work->x324_ & 4) || (work->mActs->xf0e_ & 3) == 3) {
            work->x324_ |= 0x100;
            fn_7F12DA40(work, &work->mGoal);
            work->x30c_ = kStepAlarmGo;
        } else if ((work->mActs->xf0e_ & 1) || work->x28c_ >= kShots) {
            zone = fn_7F12A5CC(work->mControl, gSnakeControl);
            fn_7F12DC24(&work->mGoal, zone, work->mControl->mMap);
            work->x30c_ = kStepFlee;
        } else {
            work->x30c_ = kStepShoot;
        }
        work->x314_ = 0;
        return;
    }
    if (work->mSnakeDistance < 1000 && !(work->mActs->xf0e_ & 0xC) && !(gSnakeStatus & 0x620) && !(work->x330_ & 0x400)
        && work->x186_ == 3) {
        STEP(work, kStepBlow);
        return;
    }
    if (!(work->mActs->xf0e_ & 1)) {
        work->mActs->mWantedYaw = work->x184_;
    }
    work->x314_++;
}

static void CoverBlow(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = work->mActs->xf0e_ & 1 ? kOrderKick : kOrderBlow;
    }
    if (work->mActs->xf4c_) {
        STEP(work, kStepCover);
        return;
    }
    work->x314_++;
}

static void CoverShoot(WatcherWork* work) {
    if (work->x28c_ >= kShots) {
        STEP(work, kStepCoverLoad);
        return;
    }
    if (work->x314_ % 4 == 0) {
        if (work->x314_ > 6 && rand() % 3 == 0) {
            STEP(work, kStepCover);
            return;
        }
        work->mActs->mOrders = kOrderShoot;
        work->x28c_++;
    } else {
        work->mActs->mOrders = kOrderAim;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void CoverLoad(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderLoad;
        work->x28c_ = 0;
    }
    if (work->mActs->xf4c_) {
        STEP(work, kStepCover);
        return;
    }
    if (work->x186_ != 3) {
        work->mActs->mWantedYaw = work->x184_;
    }
    work->x314_++;
}

static void Cover(WatcherWork* work) {
    s32 distance;

    if (!(work->mActs->xf0e_ & 1)) {
        work->mActs->mOrders = kOrderAim;
    }
    if ((fn_7F16DDD0() < 2 || fn_7F16DDC0() < 0) && (fn_7F16F65C(work, 8, &distance) == NULL || distance >= work->x234_)) {
        work->x320_ |= 8;
        work->x30c_ = kStepRadioTake;
        if (lbl_80571100 & 1) {
            work->x2ec_ = 0x2C000002;
        } else {
            work->x2ec_ = 0x2C000000;
        }
        work->x314_ = 0;
        return;
    }
    if (work->mSnakeDistance < 1000 && !(gSnakeStatus & 0x20)) {
        STEP(work, kStepCoverBlow);
        return;
    }
    if (work->x314_ > 6 && work->x186_ == 3 && !(work->mActs->xf0e_ & 1)) {
        STEP(work, kStepCoverShoot);
        return;
    }
    if (!(work->mActs->xf0e_ & 1)) {
        work->mActs->mWantedYaw = work->x184_;
    }
    work->x314_++;
}

static void Aim(WatcherWork* work) {
    work->mActs->mOrders = kOrderAim;
    if (work->x186_ == 3) {
        Alarm(work);
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void Other(WatcherWork* work) {
    work->x334_ |= 0x4000;
    work->mActs->mOrders = kOrderAim;
    work->mActs->mAimAt = *work->x194_.mAt;
    if (work->x324_ & 0x1000) {
        STEP(work, kStepFight);
        return;
    }
    if (work->x314_ > 8) {
        if (work->x194_.mSeen != 3) {
            STEP(work, kStepOtherGo);
            return;
        }
        if (work->mActs->xf0e_ & 0xF) {
            STEP(work, kStepOtherWounds);
            return;
        }
    }
    if (!(gSnakeStatus & 0x8000) && work->x314_ > 60) {
        STEP(work, kStepOtherShoot);
        return;
    }
    work->mActs->mWantedYaw = work->x194_.x18_;
    work->x314_++;
}

static void OtherShoot(WatcherWork* work) {
    work->x334_ |= 0x4000;
    work->mActs->mAimAt = *work->x194_.mAt;
    if (work->x28c_ >= kShots) {
        if (work->mActs->xf0e_ & 3) {
            STEP(work, kStepOtherWounds);
            return;
        }
        STEP(work, kStepOtherLoad);
        return;
    }
    if (work->x314_ % 4 == 0) {
        if (rand() % 3 == 0) {
            work->mActs->mOrders = kOrderAim;
            STEP(work, kStepOtherWait);
            return;
        }
        work->mActs->mOrders = kOrderShoot;
        work->x28c_++;
    } else {
        work->mActs->mOrders = kOrderAim;
    }
    work->mActs->mWantedYaw = work->x194_.x18_;
    work->x314_++;
}

static void OtherLoad(WatcherWork* work) {
    work->x334_ |= 0x4000;
    work->mActs->mAimAt = *work->x194_.mAt;
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderLoad;
        work->x28c_ = 0;
    }
    if (work->mActs->xf4c_) {
        STEP(work, kStepOther);
        return;
    }
    work->mActs->mWantedYaw = work->x194_.x18_;
    work->x314_++;
}

static void OtherWait(WatcherWork* work) {
    work->mActs->mOrders = kOrderAim;
    if (work->x314_ > 180) {
        STEP(work, kStepOther);
        return;
    }
    if (work->x324_ & 0x1000) {
        STEP(work, kStepFight);
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void OtherGo(WatcherWork* work) {
    fn_7F12DB14(&work->x194_, &work->mGoal);
    if (work->x324_ & 0x1000) {
        STEP(work, kStepFight);
        return;
    }
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        STEP(work, kStepOtherNear);
        return;
    }
    if (work->x194_.mSeen >= 3) {
        STEP(work, kStepOther);
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void OtherNear(WatcherWork* work) {
    fn_7F12DB14(&work->x194_, &work->mGoal);
    if (work->x324_ & 0x1000) {
        STEP(work, kStepFight);
        return;
    }
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 500) < 0) {
        STEP(work, kStepOther);
        return;
    }
    if (work->x314_ & 0x20) {
        work->mState->mPlace = fn_7F1025F8(work->mControl->mMap, &work->mState->mAt, -1);
    }
    if (!fn_7F12B578(work)) {
        STEP(work, kStepOtherGo);
        return;
    }
    if (work->x194_.mSeen == 3) {
        STEP(work, kStepOther);
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void OtherWounds(WatcherWork* work) {
    work->mActs->mOrders = kOrderWounds;
    if (work->mActs->xf4c_ || work->x314_ > 500) {
        STEP(work, kStepOther);
    } else {
        work->x314_++;
    }
}

void fn_7F13D678(WatcherWork* work) {
    if (work->x30c_ != kStepBegin && !(work->x330_ & 0x400)) {
        fn_7F16F298(1);
    }
    switch (work->x30c_) {
    case kStepBegin:
        Begin(work);
        break;
    case kStepSign:
        Sign(work);
        break;
    case kStepSignLoud:
        SignLoud(work);
        break;
    case kStepSignAgain:
        SignAgain(work);
        break;
    case kStepSignOther:
        SignOther(work);
        break;
    case kStepOther:
        Other(work);
        break;
    case kStepOtherShoot:
        OtherShoot(work);
        break;
    case kStepOtherLoad:
        OtherLoad(work);
        break;
    case kStepOtherWait:
        OtherWait(work);
        break;
    case kStepOtherGo:
        OtherGo(work);
        break;
    case kStepOtherNear:
        OtherNear(work);
        break;
    case kStepOtherWounds:
        OtherWounds(work);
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
    case kStepRadioTurn:
        RadioTurn(work);
        break;
    case kStepNoiseNear:
        NoiseSign(work);
        break;
    case kStepNoise:
        NoiseHeard(work);
        break;
    case kStepNoiseFar:
        NoiseHeardFar(work);
        break;
    case kStepFight:
        Fight(work);
        break;
    case kStepShoot:
        Shoot(work);
        break;
    case kStepLoad:
        Load(work);
        break;
    case kStepBlow:
        Blow(work);
        break;
    case kStepLowered:
        Lowered(work);
        break;
    case kStepCover:
        Cover(work);
        break;
    case kStepCoverShoot:
        CoverShoot(work);
        break;
    case kStepCoverLoad:
        CoverLoad(work);
        break;
    case kStepCoverBlow:
        CoverBlow(work);
        break;
    case kStepAlarmGo:
        AlarmGo(work);
        break;
    case kStepAlarmGoNear:
        AlarmGoNear(work);
        break;
    case kStepBlowFirst:
        BlowFirst(work);
        break;
    case kStepFlee:
        Flee(work);
        break;
    case kStepAlarmReached:
        AlarmReached(work);
        break;
    case kStepAim:
        Aim(work);
        break;
    case kStepDoorGo:
        DoorGo(work);
        break;
    case kStepDoor:
        fn_7F13C4D4(work);
        break;
    case kStepDoorWait:
        DoorWait(work);
        break;
    }
    if (gState->mFlags & 0x800) {
        work->x324_ |= 1;
    }
    if (work->x186_ == 3) {
        work->x324_ |= 0x1000;
    }
    if (work->x194_.mSeen == 3) {
        work->x324_ |= 0x2000;
    }
}

/* Begins when he sees Snake, aloud, */
void fn_7F13D8F0(WatcherWork* work) {
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    fn_7F1292D0(work);
    work->x254_ = kNoticedFight;
    if (work->x324_ & 1) {
        if (work->x330_ & 0x400) {
            work->x30c_ = kStepDoorWait;
        } else {
            work->x30c_ = kStepLowered;
        }
    } else {
        work->x30c_ = kStepSignLoud;
        if (!(work->x330_ & 0x400)) {
            fn_7F16E290();
        }
    }
    work->x318_ = 0;
    work->x314_ = 0;
    work->mActs->xf4e_ = kGoesRunning;
    work->mLookColor = 2;
    work->x324_ |= 0x1000;
    if (!(gState->mFlags & 0x800)) {
        work->x324_ |= 1;
    }
    if (!(work->x330_ & 0x400)) {
        fn_7F16DC0C(work);
    }
}

/* when he hears something that can only be him, */
void fn_7F13DA00(WatcherWork* work) {
    s32 kind = fn_7F16F2B0();
    s32 distance;

    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    distance = fn_7F1742F8(&work->mControl->mPosition, &gNoisePlace);
    fn_7F1292D0(work);
    work->x254_ = kNoticedFight;
    switch (kind) {
    case 10:
        work->x30c_ = gState->x13e_ == 2 ? kStepNoise : kStepNoiseNear;
        break;
    default:
        work->x30c_ = distance < 8000 ? kStepNoiseFar : kStepNoise;
        break;
    }
    work->x318_ = 0;
    work->x314_ = 0;
    work->mActs->xf4e_ = kGoesRunning;
    fn_7F12D9E0(&work->mGoal, &gNoisePlace, gNoiseMap);
    work->mLookColor = 2;
    work->x324_ |= 1;
    if (!(work->x330_ & 0x400)) {
        fn_7F16DC0C(work);
    }
}

/* and when he sees him the usual way. */
void fn_7F13DB28(WatcherWork* work) {
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = 0;
    fn_7F1292D0(work);
    work->x254_ = kNoticedFight;
    if (work->x324_ & 1) {
        work->x30c_ = kStepSignAgain;
    } else {
        work->x30c_ = kStepSign;
        if (!(work->x330_ & 0x400)) {
            fn_7F16E290();
        }
    }
    work->x318_ = 0;
    work->x314_ = 0;
    work->mActs->xf4e_ = kGoesRunning;
    work->mLookColor = 2;
    if (!(gState->mFlags & 0x800)) {
        work->x324_ |= 1;
    }
    work->x324_ |= 0x1000;
    if (!(work->x330_ & 0x400)) {
        fn_7F16DC0C(work);
    }
}

/* The same, with a step of its own to begin. */
void fn_7F13DC20(WatcherWork* work) {
    fn_7F13DB28(work);
    work->x30c_ = kStepBegin;
}
