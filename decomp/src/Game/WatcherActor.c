#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/GuardTools.h"
#include "Game/Map.h"
#include "Game/MapBoxes.h"
#include "Game/SoundPlace.h"
#include "Game/Watcher.h"
#include "Game/WatcherHurt.h"
#include "Engine/GameState.h"

/* The usual guard of the stages: his actor. What he does is in the files around, by the state of the game (GameState.x13e_, 0: nothing is
 * wrong, 1: the alarm, 2: they search, 3: they are careful; guesses). */

typedef struct Watcher {
    Actor mActor;                   /* 0x0000 */
    Control mControl;               /* 0x0030 */
    u8 x110_[0xB0];                 /* 0x0110 */
    Body mBody;                     /* 0x01C0 */
    Body mGun;                      /* 0x01EC */
    u8 x218_[0x58];
    Lighting mLighting;             /* 0x0270 */
    u8 x2f0_[0x200];
    WatcherActs mActs;              /* 0x04F0 */
    WatcherWay mWay;                /* 0x1830 */
    WatcherState mState;            /* 0x2444 */
    u8 x2478_[0x8];
    WatcherWork mWork;              /* 0x2480 */
    s32 x2860_[6];                  /* 0x2860  option 'w': a script call, see fn_7F129B98 */
    u8 x2878_[0x8];
} Watcher;
CHECK_SIZEOF(Watcher, 0x2880);
CHECK_OFFSETOF(Watcher, mActs, 0x4F0);
CHECK_OFFSETOF(Watcher, mWork, 0x2480);

enum { kBoxSafe = 0x8E42A8 };       /* the name of a box where he leaves the alarm to others (a guess) */

enum { kIsKept = 0x10000 };         /* WatcherWork.x254_: fn_7F1298AC is still to be called */

static void ReadMessages(WatcherWork* work, Watcher* self) {
    Message* message;
    s32 count;

    count = work->mControl->mMessageCount;
    message = work->mControl->mMessages;
    while (count-- > 0) {
        switch (message->mWords[0]) {
        case 1:
            work->mWay->mPatrolBefore = message->mWords[1];
            if (message->mWordCount >= 6) {
                work->x294_.x = message->mWords[2];
                work->x294_.y = message->mWords[3];
                work->x294_.z = message->mWords[4];
                work->x2a4_ = MapsGrounds(MapBitOfName(message->mWords[5]));
                if (message->mWordCount >= 7) {
                    work->mWay->xc12_ = message->mWords[6];
                } else {
                    work->mWay->xc12_ = -1;
                }
            }
            break;
        case 2:
            work->x328_ |= 8;
            break;
        case 3:
            work->mFace.xd0_ |= 2;
            break;
        case 4:
            work->mFace.xd0_ &= ~2;
            break;
        case 5:
            self->mActs.mFlags |= 0x1000;
            break;
        case 6:
            self->mActs.mFlags &= ~0x1000LL;
            break;
        case 7:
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

static void WatcherLooks(Watcher* self) {
    WatcherWork* work = &self->mWork;

    ReadMessages(work, self);
    if (!(self->mWork.x32c_ & 1)) {
        fn_7F12C12C(work, &work->mSnake);
        fn_7F1342B0(work);
        fn_7F12CDA4(work);
    }
}

static void WatcherActsOut(Watcher* self) {
    WatcherWork* work = &self->mWork;

    fn_7F12EBF8(work);
    fn_7F115788(&self->mActs);
    fn_7F129314(work);
    fn_7F12ED84(work);
    fn_7F12FC18(work);
}

/* After a frame of each of his states: to the one that the game's state asks for. The second of each pair is for the guard who isn't to
 * leave the box. */
static void AfterWay(WatcherWork* work) {
    switch (gState->x13e_) {
    case 3:
        break;
    case 1:
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        fn_7F1584AC(work);
        break;
    case 2:
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        fn_7F16C920(work);
        break;
    }
    if (fn_7F12B4F0(work)) {
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        fn_7F163D8C(work);
    }
}

static void AfterWay2(WatcherWork* work) {
    switch (gState->x13e_) {
    case 3:
        break;
    case 1:
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        if (!MapBoxHolds(work->mControl->mMap, &work->mControl->mPosition, kBoxSafe)) {
            fn_7F1584AC(work);
        }
        break;
    case 2:
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        if (!MapBoxHolds(work->mControl->mMap, &work->mControl->mPosition, kBoxSafe)) {
            fn_7F16C920(work);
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

static void AfterAlarm(WatcherWork* work) {
    switch (gState->x13e_) {
    case 0:
        fn_7F168C44(work);
        break;
    case 2:
        fn_7F16C920(work);
        break;
    case 3:
        fn_7F168C44(work);
        break;
    }
    if (fn_7F12B4F0(work)) {
        fn_7F163D8C(work);
    }
}

static void AfterAlarm2(WatcherWork* work) {
    switch (gState->x13e_) {
    case 0:
        if (!MapBoxHolds(work->mControl->mMap, &work->mControl->mPosition, kBoxSafe)) {
            fn_7F168C44(work);
        }
        break;
    case 2:
        if (!MapBoxHolds(work->mControl->mMap, &work->mControl->mPosition, kBoxSafe)) {
            fn_7F16C920(work);
        }
        break;
    case 3:
        if (!MapBoxHolds(work->mControl->mMap, &work->mControl->mPosition, kBoxSafe)) {
            fn_7F168C44(work);
        }
        break;
    }
    if (fn_7F12B4F0(work)) {
        fn_7F163D8C(work);
    }
}

static void AfterSearch(WatcherWork* work) {
    switch (gState->x13e_) {
    case 0:
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        fn_7F168C44(work);
        break;
    case 1:
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        fn_7F1584AC(work);
        break;
    case 3:
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        fn_7F168C44(work);
        break;
    }
    if (fn_7F12B4F0(work)) {
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        fn_7F163D8C(work);
    }
}

static void AfterSearch2(WatcherWork* work) {
    switch (gState->x13e_) {
    case 0:
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        if (!MapBoxHolds(work->mControl->mMap, &work->mControl->mPosition, kBoxSafe)) {
            fn_7F168C44(work);
        }
        break;
    case 1:
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        if (!MapBoxHolds(work->mControl->mMap, &work->mControl->mPosition, kBoxSafe)) {
            fn_7F1584AC(work);
        }
        break;
    case 3:
        if (work->x254_ & kIsKept) {
            fn_7F1298AC(work);
        }
        if (!MapBoxHolds(work->mControl->mMap, &work->mControl->mPosition, kBoxSafe)) {
            fn_7F168C44(work);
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
    if (work->mNoticed & 0x20) {
        switch (gState->x13e_) {
        case 0:
            fn_7F168D74(work);
            if (fn_7F170398() & 0x4000) {
                fn_7F168C44(work);
            }
            break;
        case 1:
            fn_7F1584AC(work);
            break;
        case 3:
            fn_7F168D74(work);
            break;
        default:
            fn_7F16CC1C(work);
            break;
        }
        if (fn_7F12B4F0(work)) {
            fn_7F163D8C(work);
        }
    }
    if (work->mNoticed & 0x80000000) {
        fn_7F16A68C(work);
    }
}

static void AfterFifth(WatcherWork* work) {
    if (!(work->mNoticed & 0x80000000)) {
        return;
    }
    switch (gState->x13e_) {
    case 0:
        fn_7F168C44(work);
        break;
    case 1:
        fn_7F1584AC(work);
        break;
    case 3:
        fn_7F168C44(work);
        break;
    default:
        fn_7F16C920(work);
        break;
    }
}

static void WatcherClear(Watcher* self) {
    self->mActs.mWantedYaw = -1;
    self->mActs.xf54_ = -1;
    self->mActs.mOrders = 0;
    self->mWork.x334_ = 0;
    self->mWork.x320_ = 0;
    self->mActs.xfd0_ = 0;
}

static void WatcherThinks(Watcher* self) {
    WatcherWork* work = &self->mWork;

    WatcherClear(self);
    switch (work->x304_) {
    case 0:
        fn_7F1689B4(work);
        AfterWay(work);
        break;
    case 1:
        fn_7F1582A8(work);
        AfterAlarm(work);
        break;
    case 2:
        fn_7F16C7D8(work);
        AfterSearch(work);
        break;
    case 4:
        fn_7F163C2C(work);
        AfterHurt(work);
        break;
    case 5:
        fn_7F16A600(work);
        AfterFifth(work);
        break;
    }
}

static void CountInBox(Watcher* self) {
    if (!MapBoxHolds(self->mWork.mControl->mMap, &self->mWork.mControl->mPosition, kBoxSafe)) {
        gState->x15d0_ = 0;
    } else {
        gState->x15d0_++;
    }
}

/* For the one in the clothes of whom Snake looks for (x330_ 0x400, model "mrl_dis"). */
static void WatcherThinks2(Watcher* self) {
    WatcherWork* work = &self->mWork;

    WatcherClear(self);
    if (work->mActs->mLife <= 0) {
        fn_7F163720(work);
    }
    CountInBox(self);
    switch (work->x304_) {
    case 0:
        fn_7F168AFC(work);
        AfterWay2(work);
        break;
    case 1:
        fn_7F1583C4(work);
        AfterAlarm2(work);
        break;
    case 2:
        fn_7F16C7D8(work);
        AfterSearch2(work);
        break;
    case 4:
        fn_7F163C2C(work);
        AfterHurt(work);
        break;
    }
}

static void WatcherIsHit(Target* attack, Target* target, void* data) {
    Watcher* self = data;

    fn_7F13200C(attack, target, &self->mWork);
}

enum { kNoGuns = 0x100000 };        /* WatcherWork.x32c_: no model of his own (a guess) */

static s32 WatcherInitParts(Watcher* self, s32 name) {
    WatcherWork* work = &self->mWork;
    Control* control = &self->mControl;
    WatcherActs* acts = &self->mActs;
    Body* body = &self->mBody;
    Body* gun = &self->mGun;
    s32 patrol, now, gunModel, number, faint, width, model, life;
    char* at;

    acts->mActor = self;
    work->mActor = self;
    if ((work->x32c_ = ScriptNumber('s', -1)) < 0) {
        work->x32c_ = 0;
    }
    if ((work->x330_ = ScriptNumber('t', -1)) < 0) {
        work->x330_ = 0;
    }
    if (ScriptFind('e') != NULL) {
        work->x33c_[1] = ScriptFirstAndRest(work->x33c_, &work->x33c_[2]);
        if (work->x33c_[1] > 4) {
            return -1;
        }
    } else {
        work->x33c_[0] = 0;
    }
    work->x33c_[6] = 0;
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
    work->mSquadPoint = -1;
    if (fn_7F170398() & 0x10) {
        work->x32c_ |= kNoGuns;
    }
    if (work->x32c_ & kNoGuns) {
        model = 0;
    } else if (work->x330_ & 0x40) {
        model = 0x26E012;           /* "out_cold" */
    } else if (work->x330_ & 0x100) {
        model = 0x112BEC;           /* "in_gus" */
    } else if (work->x330_ & 0x200) {
        model = 0x23E574;           /* "in_door" */
    } else if (work->x330_ & 0x400) {
        model = 0x1030A2;           /* "mrl_dis" */
        fn_7F115900(acts, 0x40240000);
        fn_7F13AE54(0);
        fn_7F13AEAC(0);
    }                               /* without any of them it isn't set */
    if (work->x32c_ & kNoGuns) {
        gunModel = 0x6174AD;
    } else if ((work->x330_ & 0x40) || (work->x330_ & 0x200) || (work->x330_ & 0x400)) {
        gunModel = 0x6174AD;
    } else {
        gunModel = 0x6174AD;
    }
    fn_7F1703A8(work);
    fn_7F130040((WatcherLook*)&work->mRadar, 0, 0x200, work->mLookLengths[0], width, 6000);
    fn_7F130060(&work->mSnake, &lbl_80580A90, &lbl_80580B20, 0, &gSnakeControl->mMap);
    fn_7F130084(work, control, name);
    fn_7F130190(work, 0x1A8B3, 0x6EE2B2);
    fn_7F13019C(work, body, model, control, &self->mLighting);
    fn_7F132190(work, control, body, acts);
    TargetSetFunc(&acts->mTarget, WatcherIsHit, self);
    fn_7F131214(work, body, gun, gunModel, (s32)&acts->mHits);
    fn_7F130EC8(work, body, NULL, 0);
    fn_7F1317C0(work, acts, control, body, life, faint, 6000, NULL);
    fn_7F115970(&acts->mHits, 0, 0, 0, 0);
    number = ScriptNumber('v', -1);
    if (number < 0) {
        work->x26c_ = work->mNumber % 4;
    } else {
        work->x26c_ = number;
    }
    if (work->x32c_ & kNoGuns) {
        fn_7F115900(acts, 0x12000);
    }
    if (fn_7F131B48(work, control, &self->mWay, &self->mState, acts, patrol, now) < 0) {
        return -1;
    }
    number = ScriptNumber('z', -1);
    if (number >= 0) {
        work->mLookLengthMost = number;
    }
    if (work->x330_ & 0x20000) {
        Vec4 mouth;

        mouth.x = 0.0f;
        mouth.y = -30.0f;
        mouth.z = 130.0f;
        mouth.w = 1.0f;
        work->mBreath = fn_7F2C5C9C(self, 0x24FA50, &self->mBody, 12, &mouth, 172.0f + 36.0f * Random01(), 16);
        if (work->mBreath != NULL) {
            acts->x1334_ = fn_7F2C5D88(work->mBreath);
        }
    }
    return 0;
}

static void WatcherFrame(Watcher* self) {
    WatcherLooks(self);
    if (!(self->mWork.x32c_ & 1)) {
        if (self->mWork.x330_ & 0x400) {
            WatcherThinks2(self);
        } else {
            WatcherThinks(self);
        }
        WatcherActsOut(self);
    }
}

static void WatcherUpdate(Watcher* self) {
    fn_7F12DF84(&self->mWork);
    fn_7F12E500(&self->mWork);
    WatcherFrame(self);
    fn_7F12E604(&self->mWork);
}

static void WatcherEnd(Watcher* self) {
    fn_7F12EAC0(&self->mWork);
}

static s32 WatcherInit(Watcher* self, s32 name) {
    WatcherWork* work = &self->mWork;
    WatcherActs* acts = &self->mActs;
    char* at;

    if (WatcherInitParts(self, name) < 0) {
        return -1;
    }
    fn_7F115900(acts, 1);
    if ((work->mActs->mVoice = ScriptNumber('b', -1)) < 0) {
        work->mActs->mVoice = 0;
    } else {
        SoundAdjust(work->mActs->mVoice, 0x20, 0);
    }
    at = ScriptFind('d');
    if (at != NULL) {
        ScriptVector(at, &work->x294_);
        work->x2a4_ = MapsGrounds(MapBitOfName(ScriptNextNumber()));
    } else {
        work->x294_ = self->mControl.mPosition;
        work->x2a4_ = gCurrentMap;
    }
    if (ScriptFind('w') != NULL) {
        self->x2860_[1] = ScriptFirstAndRest(self->x2860_, &self->x2860_[2]);
        if (self->x2860_[1] > 4) {
            return -1;
        }
    } else {
        self->x2860_[0] = 0;
    }
    work->x398_ = self->x2860_;
    if (ScriptFind('A') != NULL) {
        if (ScriptMore() != NULL && ScriptNextNumber() == 0) {
            work->x3cc_ = 0;
        } else {
            work->x3cc_ = 1;
        }
    } else {
        work->x3cc_ = 0;
    }
    if (ScriptFind('c') != NULL) {
        fn_7F174920(&work->mOwnGoal, &work->mOwnGoalMap);
    } else {
        work->mOwnGoal = lbl_7F493220;
        work->mOwnGoalMap = -1;
    }
    if (gState->x13e_ == 1) {
        fn_7F158628(&self->mWork);
    } else if (gState->x13e_ == 2) {
        fn_7F16C9F8(&self->mWork);
    } else if (fn_7F170398() & 0x4000) {
        fn_7F168E5C(&self->mWork);
    } else {
        fn_7F168C44(&self->mWork);
    }
    self->mActs.mCheck = fn_7F162058;
    fn_7F131D74(work);
    fn_7F1311D0(work);
    self->mActs.mFlags |= 0x1000;
    return 0;
}

void* fn_7F1560A8(s32 name) {
    Watcher* self = ActorNew(6, 0x4000, sizeof(Watcher), 0x30);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WatcherUpdate, (ActorFunc)WatcherEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (WatcherInit(self, name) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
