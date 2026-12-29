#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/GuardShield.h"
#include "Game/JailGuard.h"
#include "Game/LampSpot.h"
#include "Game/Map.h"
#include "Game/SquadCommand.h"
#include "Game/SquadMembers.h"
#include "Game/Storm.h"
#include "Game/StormTools.h"
#include "Game/StormWork.h"
#include "Game/WatcherHurt.h"
#include "Runtime/String.h"

/* One of the guards that hunt Snake as a group: his actor, much as the usual guard's (Game/WatcherActor.c). What he does while there is no
 * alarm is the usual guards' or, with x32c_ 0x40000000, that of somebody's partner. */

typedef struct Storm {
    Actor mActor;                   /* 0x0000 */
    Control mControl;               /* 0x0030 */
    u8 x110_[0xB0];                 /* 0x0110 */
    Body mBody;                     /* 0x01C0 */
    Body mGun;                      /* 0x01EC */
    Body mMagazine;                 /* 0x0218  only the shield's kinds have it */
    Lighting mLighting;             /* 0x0244 */
    s32 mName;                      /* 0x02C4 */
    u8 x2c8_[0x8];
    WatcherActs mActs;              /* 0x02D0 */
    WatcherWay mWay;                /* 0x1610 */
    WatcherWay mWay2;               /* 0x2224 */
    WatcherState mState;            /* 0x2E38 */
    u8 x2e6c_[0x4];
    WatcherWork mWork;              /* 0x2E70 */
    StormMember mStorm;             /* 0x3250 */
} Storm;
CHECK_SIZEOF(Storm, 0x32C0);
CHECK_OFFSETOF(Storm, mActs, 0x2D0);
CHECK_OFFSETOF(Storm, mWork, 0x2E70);

enum { kIsKept = 0x10000 };         /* WatcherWork.x254_: fn_7F1298AC is still to be called */

enum {                              /* WatcherWork.x32c_ */
    kIsAway = 1,
    kIsUsual = 0x800000,            /* without the alarm he does what the usual guards do */
    kIsPartner = 0x40000000         /* he goes with mPartner */
};

enum { kShownWait = -60 };          /* StormMember.x5c_ at the start */

static void ReadMessages(WatcherWork* work) {
    Message* message;
    s32 count;

    count = work->mControl->mMessageCount;
    message = work->mControl->mMessages;
    while (count-- > 0) {
        switch (message->mWords[0]) {
        case 1:
            work->mWay->mPatrolBefore = message->mWords[1];
            if (work->mActs->mFlags & 0x100000000000LL) {
                fn_7F129BF4(work);
            }
            break;
        case 2:
            work->x328_ |= 8;
            break;
        case 4:
            work->mStartPatrol = message->mWords[1];
            if (message->mWordCount >= 3) {
                work->mWay2->xc12_ = message->mWords[2];
            }
            break;
        case 5: {
            Vec4 at;

            at.x = message->mWords[1];
            at.y = message->mWords[2] + 1000;
            at.z = message->mWords[3];
            fn_7F024198(work->mControl, &at, MapBitOfName(work->mControl->mMap));
            break;
        }
        case 6:
            work->x330_ |= 0x8000;
            work->mActs->mTraits |= 0x4000000;
            break;
        case 7:
            if (work->x330_ & 0x4000) {
                Vec4 at;
                s16 number = message->mWords[1];

                at.x = gMaps->mWays->mPatrols[number].mPoints->x;
                at.y = gMaps->mWays->mPatrols[number].mPoints->y;
                at.z = gMaps->mWays->mPatrols[number].mPoints->z;
                fn_7F12D9E0(&work->mGoal, &at, work->mControl->mMap);
            }
            break;
        case 8:
            switch (message->mWords[1]) {
            case 0:
                work->mLookLengths[0] = message->mWords[2];
                break;
            case 1:
                work->mLookLengths[1] = message->mWords[2];
                break;
            case 2:
                work->mLookLengths[2] = message->mWords[2];
                break;
            case 3:
                work->mLookLengths[3] = message->mWords[2];
                break;
            }
            break;
        }
        message++;
    }
}

static void CountShotWait(Storm* self);

static void StormLooks(Storm* self) {
    WatcherWork* work = &self->mWork;
    StormMember* storm = self->mWork.mStorm;

    ReadMessages(work);
    CountShotWait(self);
    if (!(self->mWork.x32c_ & kIsAway)) {
        fn_7F12C12C(work, &work->mSnake);
        if (lbl_80571100 & 0x40) {
            fn_7F12C12C(work, &work->x194_);
        }
        if (work->x32c_ & kIsPartner) {
            fn_7F12C12C(work, &work->mPartnerSeen);
        }
        fn_7F1342B0(work);
        fn_7F12CDA4(work);
        storm->mFlags &= ~0x2000;
    }
}

/* Below 0: no channel shows a box of that size that stands there. */
static s32 BoxIsHidden(Vec4* at, Vec4* size) {
    Matrix matrix = kIdentity;
    Vec4 min, max;

    matrix.mRow[3].x = at->x;
    matrix.mRow[3].y = at->y;
    matrix.mRow[3].z = at->z;
    min.x = -(size->x / 2.0f);
    min.y = 0.0f;
    min.z = -(size->z / 2.0f);
    max.x = size->x / 2.0f;
    max.y = size->y;
    max.z = size->z / 2.0f;
    return ChannelsMissBoxAll(&matrix, &max, &min);
}

/* He goes for Snake: if nobody sees the place where he stands, he is a part of the way there at once. */
static void SkipWay(WatcherWork* work) {
    Vec4 size = {2000.0f, 2000.0f, 2000.0f, 0.0f};
    StormMember* storm = work->mStorm;

    if (BoxIsHidden((Vec4*)work->mState, &size) < 0 && (work->mStormSquad->x226_ & 1)) {
        storm->x5c_ = kShownWait;
        fn_7F129D8C(work->mControl, work->mGoal.mPlace, 30);
        if (work->mStormSquad->x219_ == 0) {
            work->mStormSquad->x219_ = 1;
        }
    }
}

/* After a frame of each of his states: to the one that the game's state asks for. */
static void AfterWay(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    switch (gState->x13e_) {
    case 1:
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        if (work->mStormSquad->x20c_ == 0 && !(work->x330_ & 0x4000)) {
            fn_7F395C20(work);
            SkipWay(work);
            storm->x5c_ = kShownWait;
        }
        break;
    case 2:
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        if (work->mStormSquad->x210_ == 0) {
            fn_7F3794EC(work);
        }
        break;
    case 3:
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        fn_7F152AEC(work);
        break;
    }
    if (fn_7F12B4F0(work)) {
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        fn_7F163D8C(work);
    }
}

/* The same for the usual ones and partners. */
static void AfterWay2(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    switch (gState->x13e_) {
    case 1:
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        if (work->mStormSquad->x20c_ == 0) {
            fn_7F395C20(work);
            SkipWay(work);
            storm->x5c_ = kShownWait;
        }
        break;
    case 2:
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        if (work->mStormSquad->x210_ == 0) {
            fn_7F3794EC(work);
        }
        break;
    case 3:
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        if (work->x32c_ & kIsPartner) {
            work->mLookColor = 1;
            fn_7F121318(work);
        } else {
            work->x304_ = 3;
        }
        break;
    }
    if (fn_7F12B4F0(work)) {
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        fn_7F163D8C(work);
    }
}

static void AfterCare(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    if (!(work->x330_ & 0x4000)) {
        switch (gState->x13e_) {
        case 0:
            if (work->x254_ & kIsKept) {
                fn_7F1298AC(work);
            }
            fn_7F154C34(work);
            break;
        case 1:
            if (work->x254_ & kIsKept) {
                fn_7F1298AC(work);
            }
            fn_7F395C20(work);
            SkipWay(work);
            storm->x5c_ = kShownWait;
            break;
        case 2:
            if (work->x254_ & kIsKept) {
                fn_7F1298AC(work);
            }
            if (work->mStormSquad->x210_ == 0) {
                fn_7F3794EC(work);
            }
            break;
        }
    }
    if (fn_7F12B4F0(work)) {
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        fn_7F163D8C(work);
    }
}

/* His partner is left. */
static void AfterCarePartner(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    switch (gState->x13e_) {
    case 0:
        fn_7F154A98(work);
        break;
    case 1:
        fn_7F395C20(work);
        storm->x5c_ = kShownWait;
        work->mPartnerSeen.x1c_ |= 1;
        break;
    case 2:
        if (work->mStormSquad->x210_ == 0) {
            fn_7F3794EC(work);
            work->mPartnerSeen.x1c_ |= 1;
        }
        break;
    }
    if (fn_7F12B4F0(work)) {
        fn_7F163D8C(work);
        work->mPartnerSeen.x1c_ |= 1;
    }
}

static void AfterCareUsual(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    switch (gState->x13e_) {
    case 0:
        fn_7F168C44(work);
        break;
    case 1:
        fn_7F395C20(work);
        storm->x5c_ = kShownWait;
        work->mPartnerSeen.x1c_ |= 1;
        break;
    case 2:
        if (work->mStormSquad->x210_ == 0) {
            fn_7F3794EC(work);
            work->mPartnerSeen.x1c_ |= 1;
        }
        break;
    }
    if (fn_7F12B4F0(work)) {
        fn_7F163D8C(work);
        work->mPartnerSeen.x1c_ |= 1;
    }
}

static void AfterAlarm(WatcherWork* work) {
    switch (gState->x13e_) {
    case 0:
        if (work->x32c_ & kIsUsual) {
            fn_7F168C44(work);
        } else if (work->x32c_ & kIsPartner) {
            fn_7F154A98(work);
        } else {
            fn_7F154A98(work);
        }
        break;
    case 2:
        if (work->mStormSquad->x210_ == 0) {
            fn_7F3794EC(work);
        }
        break;
    case 3:
        if (work->x32c_ & kIsUsual) {
            fn_7F168C44(work);
            work->x304_ = 3;
        } else if (work->x32c_ & kIsPartner) {
            work->mLookColor = 1;
            fn_7F121318(work);
        } else {
            fn_7F152AEC(work);
        }
        break;
    }
    if (fn_7F12B4F0(work)) {
        fn_7F163D8C(work);
    }
    if (work->mNoticed & 0x1800) {
        work->mAlarm = 0x400;
    }
    if (work->mSnake.mSeen == 3) {
        fn_7F16E364(1);
    }
}

static void AfterSearch(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    switch (gState->x13e_) {
    case 0:
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        if (work->x32c_ & kIsUsual) {
            fn_7F168C44(work);
        } else if (work->x32c_ & kIsPartner) {
            fn_7F154A98(work);
        } else {
            fn_7F154A98(work);
        }
        break;
    case 1:
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        fn_7F395C20(work);
        storm->x5c_ = kShownWait;
        SkipWay(work);
        break;
    case 3:
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        if (work->x32c_ & kIsUsual) {
            fn_7F168C44(work);
            work->x304_ = 3;
        } else if (work->x32c_ & kIsPartner) {
            fn_7F1214A0(work);
        } else {
            fn_7F152D50(work);
        }
        break;
    }
    if (fn_7F12B4F0(work)) {
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        fn_7F163D8C(work);
    }
}

/* He was hit, or held. */
static void AfterHurt(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    if (work->mNoticed & 0x20) {
        work->mGunFlags &= ~4;
        switch (gState->x13e_) {
        case 0:
            if (work->x32c_ & kIsUsual) {
                fn_7F168D74(work);
            } else if (work->x32c_ & kIsPartner) {
                fn_7F154BC0(work);
            } else {
                fn_7F154BC0(work);
            }
            break;
        case 3:
            if (work->x32c_ & kIsUsual) {
                fn_7F168D74(work);
                work->x304_ = 3;
            } else if (work->x32c_ & kIsPartner) {
                fn_7F121318(work);
                fn_7F121430(work);
            } else {
                fn_7F152CD8(work);
            }
            break;
        case 1:
            storm->x5c_ = kShownWait;
            fn_7F395C20(work);
            fn_7F395E14(work);
            break;
        case 2:
            fn_7F379550(work);
            break;
        }
        if (fn_7F12B4F0(work)) {
            fn_7F163D8C(work);
        }
    }
    if (work->mNoticed & 0x80000000) {
        work->mGunFlags &= ~4;
        fn_7F376EA4(work);
    }
}

/* His gun, or his shield, is new. */
static void StormArm(Storm* self) {
    StormMember* storm = self->mWork.mStorm;

    self->mWork.mActs->mFace->mHasMagazine = 0;
    self->mWork.mActs->mTraits &= ~8;
    self->mWork.mFace.xb8_ = 0;
    if (self->mWork.mActs->mTraits & 0x10) {
        self->mWork.mGunFlags |= 1;
    }
    if (storm->x38_ == 1 || storm->x38_ == 2) {
        self->mWork.mFace.x20_ = 2;
        fn_7F115900(self->mWork.mActs, 8);
        self->mWork.mActs->mFace->mHasMagazine = 1;
        self->mWork.mFace.xb8_ = 0x20;
    }
    if (self->mWork.mActs->mFace->mHasMagazine == 1) {
        self->mWork.mShots = fn_7F132E24(self->mWork.mFiles.mMagazine);
    } else {
        self->mWork.mShots = fn_7F132E24(self->mWork.mFiles.mGun);
    }
}

/* After x304_ 5: he is as he was at first (a guess), and goes on. */
static void AfterFifth(Storm* self) {
    WatcherWork* work = &self->mWork;
    StormMember* storm = self->mWork.mStorm;

    if (!(self->mWork.mNoticed & 0x80000000)) {
        return;
    }
    StormArm(self);
    if (work->x330_ & 0x2000) {
        fn_7F154A98(work);
        if (work->x33c_[6] != 0) {
            work->x33c_[7] = 1;
            work->x33c_[8] = work->mFiles.mName;
            fn_7F129B98(&work->x33c_[6]);
        }
        return;
    }
    switch (gState->x13e_) {
    case 0:
        if (work->x32c_ & kIsUsual) {
            fn_7F168C44(work);
        } else if (work->x32c_ & kIsPartner) {
            fn_7F154A98(work);
        } else {
            fn_7F154A98(work);
        }
        break;
    case 1:
        storm->x5c_ = kShownWait;
        fn_7F395C20(work);
        break;
    case 2:
        fn_7F3794EC(work);
        break;
    case 3:
        if (work->x32c_ & kIsUsual) {
            fn_7F168C44(work);
            work->x304_ = 3;
        } else if (work->x32c_ & kIsPartner) {
            work->mLookColor = 1;
            fn_7F121318(work);
            work->x304_ = 3;
        } else {
            fn_7F154A98(work);
        }
        break;
    }
}

static void StormClear(Storm* self) {
    self->mActs.mWantedYaw = -1;
    self->mActs.xf54_ = -1;
    self->mActs.mOrders = 0;
    self->mWork.x334_ = 0;
    self->mWork.x320_ = 0;
}

/* The others look to where he fell (a guess). */
static void StormFell(WatcherWork* work) {
    if (work->mStormSquad->x23c_ <= 0) {
        work->mStormSquad->x224_ |= 0x20;
        work->mStormSquad->x20_ = work->mControl->mPosition;
        work->mStormSquad->x20_.w = work->mSnakeDistance;
        work->mStormSquad->x23c_ = 120;
    }
}

static void StormDies(WatcherWork* work) {
    if (lbl_80571118 == 0) {
        StormFell(work);
    }
    if (lbl_80571118 < 8) {
        lbl_80571118++;
    }
    work->mActs->mFace->mHasMagazine = 0;
    if (work->mActs->mTraits & 0x10) {
        work->mGunFlags &= ~1;
    }
    if (work->mActs->mTraits & 8) {
        work->mFace.x20_ = -2;
    }
}

static void StormCheckLife(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    if (storm->x3c_ > work->mActs->mLife) {
        work->mStormSquad->mFlags &= ~0x40;
        storm->x2e_ = 0xFF;
        if (work->mActs->mLife <= 0) {
            StormDies(work);
        }
    }
    storm->x3c_ = work->mActs->mLife;
}

static void StormThinks(Storm* self) {
    WatcherWork* work = &self->mWork;

    StormClear(self);
    ZonesSetWalker(2);
    switch (work->x304_) {
    case 0:
        if (work->x32c_ & kIsUsual) {
            fn_7F1689B4(work);
            AfterWay2(work);
        } else if (work->x32c_ & kIsPartner) {
            fn_7F154954(work);
            AfterWay2(work);
        } else {
            fn_7F154954(work);
            AfterWay(work);
        }
        break;
    case 3:
        if (work->x32c_ & kIsUsual) {
            fn_7F1689B4(work);
            AfterCareUsual(work);
        } else if (work->x32c_ & kIsPartner) {
            fn_7F1211C4(work);
            AfterCarePartner(work);
        } else {
            fn_7F1529B4(work);
            AfterCare(work);
        }
        break;
    case 1:
        fn_7F3959B8(work);
        AfterAlarm(work);
        break;
    case 2:
        fn_7F3791AC(work);
        AfterSearch(work);
        break;
    case 4:
        fn_7F163C2C(work);
        if (fn_7F379AB8(work)) {
            fn_7F374634(work);
        }
        AfterHurt(work);
        if (work->mNoticed & 0x80000000) {
            work->mFace.x20_ = -2;
        }
        break;
    case 5:
        fn_7F376E18(work);
        AfterFifth(self);
        break;
    }
    ZonesResetWalker(0);
    StormCheckLife(work);
}

static void StormActsOut(Storm* self) {
    WatcherWork* work = &self->mWork;

    fn_7F12EBF8(work);
    fn_7F115788(&self->mActs);
    fn_7F12ED84(work);
    fn_7F12FC18(work);
}

static void StormFrame(Storm* self) {
    StormLooks(self);
    if (!(self->mWork.x32c_ & kIsAway)) {
        StormThinks(self);
        StormActsOut(self);
    }
}

static void StormUpdate(Storm* self) {
    WatcherWork* work = &self->mWork;

    fn_7F12DF84(work);
    fn_7F12E500(work);
    StormFrame(self);
    fn_7F12E604(work);
    if (work->mActs->mLife <= 0 || (self->mBody.mObject->mFlags & 0x3000) || !(gTextureSet & self->mBody.mObject->mGroups)) {
        if (self->mStorm.x5c_ > 0) {
            self->mStorm.x5c_ = 0;
        }
    } else if (self->mStorm.x5c_ < 1) {
        self->mStorm.x5c_++;
    }
    fn_7F38D34C(work);
}

/* With x330_ 0x80000: how long he waits before he shoots again, a fifth more or less. */
static void CountShotWait(Storm* self) {
    s32 random;

    if (self->mWork.x330_ & 0x80000) {
        if (self->mWork.x3dc_ > 0) {
            self->mWork.x3dc_--;
        } else {
            random = rand();
            self->mWork.x3dc_ = random & 1 ? self->mWork.x3d8_ + random % (self->mWork.x3d8_ / 5)
                                           : self->mWork.x3d8_ - random % (self->mWork.x3d8_ / 5);
        }
    }
}

static void StormEnd(Storm* self) {
    fn_7F12EAC0(&self->mWork);
}

static void StormIsHit(Target* attack, Target* target, void* data) {
    Storm* self = data;

    fn_7F13200C(attack, target, &self->mWork);
}

static s32 StormInit(Storm* self, s32 name, s32 unused) {
    WatcherWork* work = &self->mWork;
    Control* control = &self->mControl;
    WatcherActs* acts = &self->mActs;
    Body* body = &self->mBody;
    Body* gun = &self->mGun;
    Body* magazine = NULL;
    StormMember* storm = &self->mStorm;
    s32 magazineModel, model, gunModel, faint, patrol, now, life, width, number;
    char* at;
    Control* other;

    self->mWork.mStorm = storm;
    fn_7F1703A8(work);
    acts->mActor = self;
    work->mActor = self;
    if (ScriptFind('p') != NULL) {
        work->x33c_[1] = ScriptFirstAndRest(work->x33c_, &work->x33c_[2]);
        if (work->x33c_[1] > 4) {
            return -1;
        }
    } else {
        work->x33c_[0] = 0;
    }
    if (ScriptFind('P') != NULL) {
        work->x33c_[7] = ScriptFirstAndRest(&work->x33c_[6], &work->x33c_[8]);
        if (work->x33c_[7] > 4) {
            return -1;
        }
    } else {
        work->x33c_[6] = 0;
    }
    if ((work->x32c_ = ScriptNumber('s', -1)) < 0) {
        work->x32c_ = 0;
    }
    if ((work->x330_ = ScriptNumber('t', -1)) < 0) {
        work->x330_ = 0;
    }
    if (fn_7F1701F4()->mOptions & 0x10) {
        work->x32c_ |= 0x100000;
    }
    patrol = ScriptNumber('r', -1);
    if (patrol < 0) {
        return -1;
    }
    now = ScriptNumber('n', -1);
    if (now < 0) {
        now = 0;
    }
    life = ScriptNumber('l', -1);
    if (life < 0) {
        life = 3000;
    }
    faint = ScriptNumber('f', -1);
    if (faint < 0) {
        faint = 9;
    }
    width = ScriptNumber('h', -1);
    if (width < 0) {
        width = 12000;
    }
    work->mSquadPoint = ScriptNumber('m', -1);
    work->mLookLengths[0] = 6000;
    work->mLookLengths[1] = 6000;
    work->mLookLengths[2] = 6000;
    work->mLookLengths[3] = -1;
    at = ScriptFind('i');
    if (at != NULL) {
        fn_7F174A8C(at, work->mLookLengths);
    }
    if (work->mLookLengths[3] < 0) {
        work->mLookLengths[3] = work->mLookLengths[0];
    }
    number = ScriptNumber('v', -1);
    if (number < 0) {
        work->x26c_ = work->mNumber % 4;
    } else {
        work->x26c_ = number;
    }
    storm->x38_ = ScriptNumber('e', 0);
    acts->mTraits = 0x82;
    storm->mFlags = 0;
    at = ScriptFind('d');
    if (at != NULL) {
        ScriptVector(at, &work->x294_);
        work->x2a4_ = MapsGrounds(MapBitOfName(ScriptNextNumber()));
        storm->x40_ = fn_7F1025F8(work->x2a4_, &work->x294_, -1);
        storm->mFlags |= 2;
    } else {
        work->x294_ = control->mPosition;
        work->x2a4_ = 0;
    }
    at = ScriptFind('o');
    if (at != NULL) {
        ScriptVector(at, &storm->x44_);
        storm->mFlags |= 0x20;
    }
    if (ScriptFind('c') != NULL) {
        work->mStartPatrol = ScriptNextNumber();
    } else {
        work->mStartPatrol = patrol;
    }
    if (ScriptFind('A') != NULL) {
        if (ScriptMore() != NULL && ScriptNextNumber() == 0) {
            work->x3cc_ = 0;
        } else {
            work->x3cc_ = 1;
        }
    } else {
        work->x3cc_ = 0;
    }
    if (ScriptFind('B') != NULL) {
        if (ScriptMore() != NULL && ScriptNextNumber() == 0) {
            work->x3d4_ = 0;
        } else {
            work->x3d4_ = 1;
        }
    } else {
        work->x3d4_ = 0;
    }
    work->x3dc_ = 0;
    if ((work->x3d8_ = ScriptNumber('S', -1)) < 0) {
        work->x3d8_ = 0;
    } else {
        rand();
        number = rand();
        work->x3dc_ = (work->x3d8_ + number) % work->x3d8_;
    }
    work->mFace.x20_ = 0;
    work->mFace.mHasMagazine = 0;
    magazineModel = 0;
    if (work->x32c_ & kIsUsual) {
        if (work->x32c_ & kIsPartner) {
            return -1;
        }
        acts->mTraits |= 0x20000;
        acts->mTraits |= 1;
    }
    if (work->x32c_ & kIsPartner) {
        acts->mTraits |= 0x100004;
        number = ScriptNumber('b', -1);
        if (number < 0) {
            return -1;
        }
        if ((work->mPartner = fn_7F170428(number)) == NULL) {
            return -1;
        }
        work->x1bc_ = work->mPartner->x138_;
        work->mPartnerSeen.x1c_ = 1;
    }
    if (storm->x38_ == 4) {
        acts->mTraits |= 0xC000;
        gunModel = 0x6174AD;
        model = 0;
    } else {
        model = 0x26E012;           /* "out_cold" */
        switch (storm->x38_) {
        case 3:
            acts->mTraits |= 0x10;
            gunModel = 0x38D6E6;
            break;
        case 1:
        case 2:
            if (work->x32c_ & 0x100000) {
                acts->mTraits |= 0x2000;
                gunModel = 0x190AB;
            } else if (fn_7F1701F4()->mOptions == 0x80000) {
                gunModel = 0x6174AD;
            } else {
                gunModel = 0x6174AD;
            }
            magazineModel = 0x544F58;
            magazine = &self->mMagazine;
            acts->mTraits |= 8;
            work->x3b4_ |= 1;
            break;
        default:
            if (work->x32c_ & 0x100000) {
                acts->mTraits |= 0x2000;
                gunModel = 0x190AB;
            } else if (fn_7F1701F4()->mOptions == 0x80000) {
                gunModel = 0x6174AD;
            } else {
                gunModel = 0x6174AD;
            }
            break;
        }
    }
    fn_7F130040((WatcherLook*)&work->mRadar, 0, 0x200, work->mLookLengths[0], width, 6000);
    fn_7F130060(&work->mSnake, &lbl_80580A90, &lbl_80580B20, 0, &lbl_80580AA8);
    if (lbl_80571100 & 0x40) {
        other = fn_7F0A8C1C();
        if (other != NULL) {
            fn_7F130060(&work->x194_, &other->mPosition, &other->mPlace, 0, &other->mMap);
        }
    }
    fn_7F130084(work, control, name);
    fn_7F130190(work, 0x1A8B3, 0x6EE2B2);
    if (work->x330_ & 0x80) {
        model = 0xDC0276;
    } else if (work->x330_ & 0x800) {
        model = 0x914575;
    } else if (work->x330_ & 0x100) {
        model = 0x112BEC;           /* "in_gus" */
        fn_7F115900(acts, 0x8000000);
    } else if (work->x330_ & 0x200) {
        model = 0x23E574;           /* "in_door" */
    }
    fn_7F13019C(work, body, model, control, &self->mLighting);
    fn_7F132190(work, control, body, acts);
    TargetSetFunc(&acts->mTarget, StormIsHit, self);
    fn_7F131214(work, body, gun, gunModel, 0);
    fn_7F130EC8(work, body, magazine, magazineModel);
    fn_7F1317C0(work, acts, control, body, life, faint, 6000, NULL);
    if ((acts->mTraits & 0x10) && (acts->mTraits & 0x8000000)) {
        fn_7F115900(acts, 0x10000000);
        fn_7F115900(acts, 0x20000000);
    }
    if (acts->mTraits & 0x10) {
        if (work->mGear != NULL) {
            ActorEndIfAlive(work->mGear);
            work->mGear = NULL;
        }
        work->mGear = fn_7F131130(work->mActor, body);
        work->mFace.xa8_ = 0;
    }
    if (acts->mTraits & 8) {
        ActorLink(work->mActor, NewGuardShield(&self->mBody, work, &acts->x118c_));
        work->mFace.mHasMagazine = 1;
        work->mFace.xb8_ = 0x20;
    } else {
        work->mFace.mHasMagazine = 0;
    }
    if (work->mFace.mHasMagazine == 1) {
        work->mShots = fn_7F132E24(work->mFiles.mMagazine);
    } else {
        work->mShots = fn_7F132E24(work->mFiles.mGun);
    }
    if (gState->mDifficulty < 20) {
        fn_7F115970(&acts->mHits, 0, 0, 0, 0);
    } else if (acts->mTraits & 0x4000) {
        fn_7F115970(&acts->mHits, 0, 10, 2, 0);
    } else if (acts->mTraits & 0x20000) {
        fn_7F115970(&acts->mHits, 0, 0, 0, 0);
    } else {
        fn_7F115970(&acts->mHits, 0, 5, 0, 0);
    }
    storm->x3c_ = life;
    if (fn_7F131B48(work, control, &self->mWay, &self->mState, acts, patrol, now) < 0) {
        return -1;
    }
    work->mWay2 = &self->mWay2;
    if (work->x330_ & 0x10000) {
        fn_7F115900(acts, 0x80000000);
    }
    if (work->x330_ & 0x2000) {
        work->x330_ |= 0x4000;
        fn_7F154A98(work);
    } else if (work->x32c_ & kIsUsual) {
        fn_7F168C44(work);
    } else if (work->x32c_ & kIsPartner) {
        if (gState->x13e_ == 3) {
            fn_7F1214D4(work);
        } else {
            fn_7F154C74(work);
        }
    } else if (gState->x13e_ == 3) {
        fn_7F152D90(work);
        storm->x5c_ = kShownWait;
    } else {
        fn_7F154C74(work);
    }
    self->mActs.mCheck = fn_7F162058;
    storm->x1c_ = 0xFF;
    if (acts->mTraits & 0x4000) {
        Vec4 lampAt = {-111.0f, 101.0f, 52.0f, 0.0f};
        GXColor color;

        color.r = 80;
        color.g = 20;
        color.b = 0;
        color.a = 127;
        storm->x5c_ = kShownWait;
        ActorLink(self, NewLampSpot(&self->mBody.mObject->mParts[12].mMatrix, &lampAt, &color, &storm->x5c_));
    }
    fn_7F131D74(work);
    fn_7F1311D0(work);
    self->mActs.mFlags |= 0x1000;
    if (work->x330_ & 0x20000) {
        Vec4 mouth;

        mouth.x = 0.0f;
        mouth.y = -30.0f;
        mouth.z = 130.0f;
        mouth.w = 1.0f;
        work->mBreath = fn_7F2C5C9C(self, 0xABD384, &self->mBody, 12, &mouth, 172.0f + 36.0f * Random01(), 16);
        if (work->mBreath != NULL) {
            acts->x1334_ = fn_7F2C5D88(work->mBreath);
        }
    }
    work->mOwnGoalMap = -1;
    return 0;
}

void* NewStorm(s32 name) {
    Storm* self = ActorNew(6, 0x4000, sizeof(Storm), 0x30);

    if (self != NULL) {
        self->mName = name;
        ActorSetFuncs(self, (ActorFunc)StormUpdate, (ActorFunc)StormEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (StormInit(self, name, 0) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
