#include "Engine/Actor.h"
#include "Engine/System.h"
#include "Engine/Vector.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/MantisThing.h"

/* A row of eight or six small things. Usually each one trembles, rises to the ceiling, turns there and comes back. When one of them is hit
 * (or with kThrowAll) they fall down for good, wherever they are. */

enum { kThrowMost = 8 };

enum { kThrowTrembles, kThrowRises, kThrowReturns, kThrowDone };        /* MantisThrow.mStates */

typedef struct MantisThrow {
    struct Actor* mNext;            /* 0x000  an Actor's first fields */
    u8 mActor[0x1C];
    ThingInfo* mThings[kThrowMost]; /* 0x020 */
    s32 mStates[kThrowMost];        /* 0x040 */
    s32 mTimes[kThrowMost];         /* 0x060 */
    u8 x080_[0xC0];
    s32 mTime;                      /* 0x140 */
    s32 mKind;                      /* 0x144 */
    s32 mGroup;                     /* 0x148 */
    s32* mIsOn;                     /* 0x14C  one of the numbers below; negative: it ends */
    s32* mIsDone;                   /* 0x150 */
    s32 mWasHit;                    /* 0x154 */
    s32 mHits;                      /* 0x158  -1 before the first */
    s32 mCount;                     /* 0x15C */
} MantisThrow;
CHECK_OFFSETOF(MantisThrow, mTime, 0x140);
CHECK_SIZEOF(MantisThrow, 0x160);

typedef s32 (*ThrowFunc)(MantisThrow* self, ThingInfo* info, s32 time, s32 which);


s32 gMantisThrow1;
s32 gThrow1Done;
s32 gMantisThrow2;
s32 gThrow2Done;
s32 gMantisThrow3;
s32 gThrow3Done;
static s32 sThrow4On;
s32 gThrow4Done;
static s32 sThrow5On;
s32 gThrow5Done;

static s32 ThrowNothing(MantisThrow* self, ThingInfo* info, s32 time, s32 which) {
    return 0;
}

static s32 ThrowTremble(MantisThrow* self, ThingInfo* info, s32 time, s32 which) {
    info->mControl->mPosition = info->mStart;
    if (time == 0) {
        SoundPlaySpaced(0x6C5, &info->mControl->mPosition, 1, 15);
    }
    if (time == 96) {
        info->mControl->mStep = lbl_7F493220;
        return 1;
    }
    if (which == 0) {
        info->mControl->mStep.x = RandomSigned(16);
        info->mControl->mStep.y = RandomSigned(16);
        info->mControl->mStep.z = RandomSigned(16);
    } else {
        info->mControl->mStep = self->mThings[0]->mControl->mStep;
    }
    return 0;
}

static s32 ThrowRise(MantisThrow* self, ThingInfo* info, s32 time, s32 which) {
    s32 before;

    if (time == 0) {
        Vec4 to;
        Vec4 way;

        to.x = info->mStart.x;
        to.y = 750.0f;
        to.z = 3500.0f;
        VecSubtract(&to, &info->mStart, &way);
        VecSetLength(&way, &info->mControl->mStep, VecLength(&way), 64.0f);
        SoundPlaySpaced(0x6C6, &info->mControl->mPosition, 1, 15);
    }
    before = info->mControl->mTurn.x;
    info->mControl->mTurn.x = before + 64;
    info->mControl->mTurn.x &= 0xFFF;
    if (before > info->mControl->mTurn.x || before == 0x800) {
        SoundPlaySpaced(0x6C6, &info->mControl->mPosition, 1, 15);
    }
    if (time == 136) {
        info->mControl->mStep = lbl_7F493220;
        return 1;
    }
    return 0;
}

static s32 ThrowReturn(MantisThrow* self, ThingInfo* info, s32 time, s32 which) {
    s32 before;

    if (time == 0) {
        Vec4 way;

        VecSubtract(&info->mStart, &info->mControl->mPosition, &way);
        VecSetLength(&way, &info->mControl->mStep, VecLength(&way), 64.0f);
    }
    before = info->mControl->mTurn.x;
    info->mControl->mTurn.x = before + 64;
    info->mControl->mTurn.x &= 0xFFF;
    if (before > info->mControl->mTurn.x || before == 0x800) {
        SoundPlaySpaced(0x6C6, &info->mControl->mPosition, 1, 15);
    }
    if (time == 136) {
        info->mControl->mPosition = info->mStart;
        info->mControl->mTurn = info->mStartRotation;
        info->mControl->mStep = lbl_7F493220;
        SoundPlaySpaced(0x6C5, &info->mControl->mPosition, 1, 15);
        return 1;
    }
    return 0;
}

static s32 ThrowFall(MantisThrow* self, ThingInfo* info, s32 time, s32 which) {
    Vec4 way;
    Vec4 to;
    Vec4 color = {0.0f, 0.0f, 1.0f, 0.0f};

    if (time == 0) {
        f32 x, y, z;

        info->mControl->mStep = lbl_7F493220;
        x = 400.0f * RandomBothWays();
        y = 400.0f * RandomBothWays();
        z = 400.0f * RandomBothWays();
        if (z < 0.0f) {
            z = -z;
        }
        to.x = info->mControl->mPosition.x + x;
        to.y = info->mControl->mPosition.y + y;
        to.z = info->mControl->mPosition.z + z;
        info->mControl->mRotation.x = Random() & 0xFFF;
        info->mControl->mRotation.y = Random() & 0xFFF;
        info->mControl->mRotation.z = Random() & 0xFFF;
        info->mControl->mTurn.x = (Random() & 0xFF) - 0x80;
        info->mControl->mTurn.y = (Random() & 0x40) - 0x20;
        info->mControl->mTurn.z = (Random() & 0x80) - 0x40;
        VecSubtract(&to, &info->mControl->mPosition, &way);
        VecSetLength(&way, &info->mControl->mStep, VecLength(&way), 20.0f);
        if (which == 0) {
            SoundPlaySpaced(0x6D9, &info->mControl->mPosition, 1, 10);
        }
        fn_7F1EDD18(info->mControl, &color, 3);
        fn_7F228CE4(info->mControl);
    }
    info->mControl->mPosition.y -= 6.0;
    if (time > 20) {
        info->mControl->mStep.y = -96.0f;
    }
    if (info->mControl->mPosition.y < 100.0f) {
        Angles flat;

        flat.x = -1024;
        flat.y = 0;
        flat.z = 0;
        info->mStart = info->mControl->mPosition;
        info->mStartRotation = flat;
        info->mControl->mStep = lbl_7F493220;
        return 1;
    }
    info->mStart = info->mControl->mPosition;
    info->mStartRotation = info->mControl->mRotation;
    return 0;
}

static void ThrowUpdate(MantisThrow* self) {
    ThrowFunc func;
    s32 done;
    s32 i;

    if (self->mIsOn != NULL && *self->mIsOn < 0) {
        ActorEnd(self);
        return;
    }
    done = 0;
    if (self->mWasHit != 1) {
        for (i = 0; i < self->mCount; i++) {
            if (self->mThings[i]->mWasHit) {
                self->mWasHit = 1;
                self->mHits++;
                break;
            }
        }
        if (self->mHits == 0) {
            for (i = 0; i < self->mCount; i++) {
                self->mTimes[i] = 0;
            }
        }
    }
    for (i = 0; i < self->mCount; i++) {
        s32 time = self->mTimes[i];
        ThingInfo* info;

        s32 state;

        self->mTimes[i] = time + 1;
        state = self->mStates[i];
        info = self->mThings[i];
        if ((self->mWasHit == 1 || self->mKind == kThrowAll) && self->mStates[i] != kThrowDone) {
            if (!ThrowFall(self, info, time, i)) {
                continue;
            }
            self->mStates[i] = kThrowDone;
            self->mTimes[i] = 0;
            if (self->mIsDone != NULL) {
                *self->mIsDone = 1;
                self->mThings[i]->mWasSmashed = 1;
            }
        } else if (self->mKind == 1 && self->mGroup == 2) {
            state = kThrowDone;
        } else {
            switch (state) {
            case kThrowTrembles:
                func = ThrowTremble;
                break;
            case kThrowRises:
                func = ThrowRise;
                break;
            case kThrowReturns:
                func = ThrowReturn;
                break;
            default:
                func = ThrowNothing;
                break;
            }
            if (func(self, info, time, i)) {
                self->mStates[i]++;
                self->mTimes[i] = 0;
            }
        }
        done += state;
        if (done == self->mCount * kThrowDone) {
            ActorEnd(self);
        }
    }
    self->mTime++;
}

static void ThrowEnd(MantisThrow* self) {
    ThingInfo* info;
    s32 i;

    for (i = 0; i < self->mCount; i++) {
        info = self->mThings[i];
        if (info != NULL && info->mControl != NULL) {
            info->mFlags &= ~(kThingKeepsLife | 8 | kThingFlies | kThingStands);
            info->mControl->mStep = lbl_7F493220;
            info->mControl->mPosition = info->mStart;
            info->mControl->mTurn = info->mStartRotation;
            if (self->mWasHit == 1 || info->mWasSmashed == 1) {
                if (self->mIsDone != NULL) {
                    *self->mIsDone = 1;
                    info->mFlags |= kThingBreaks;
                }
            }
        }
    }
    self->mWasHit = 0;
    self->mHits = -1;
    if (self->mIsOn != NULL) {
        *self->mIsOn = 0;
    }
}

static s32 ThrowInit(MantisThrow* self) {
    ThingInfo* info;
    s32 i;

    for (i = 0; i < self->mCount; i++) {
        switch (self->mGroup) {
        case 1:
            info = ThingFind(0xC04030 + i);
            break;
        case 2:
            info = ThingFind(0xC04430 + i);
            break;
        case 3:
            info = ThingFind(0xC04830 + i);
            break;
        case 4:
            info = ThingFind(0xC04C30 + i);
            break;
        case 5:
            info = ThingFind(0xC05030 + i);
            break;
        }
        if (info == NULL) {
            return -1;
        }
        info->mFlags &= ~kThingIsPushed;
        info->mFlags |= kThingKeepsLife | 8 | kThingFlies | kThingStands;
        self->mThings[i] = info;
        self->mStates[i] = kThrowTrembles;
        self->mTimes[i] = 0;
        info->mWasHit = 0;
    }
    self->mTime = 0;
    if (self->mIsOn != NULL && self->mIsDone != NULL) {
        *self->mIsOn = 1;
        *self->mIsDone = 0;
    }
    gRandom = gFrames;
    return 0;
}

void* NewMantisThrow(s32 group, s32 kind) {
    MantisThrow* self;

    switch (group) {
    case 1:
        if (gMantisThrow1 > 0) {
            return NULL;
        }
        break;
    case 2:
        if (gMantisThrow2 > 0) {
            return NULL;
        }
        break;
    case 3:
        if (gMantisThrow3 > 0) {
            return NULL;
        }
        break;
    }
    self = ActorNew(8, 0x2000, sizeof(MantisThrow), 0);
    if (self != NULL) {
        self->mKind = kind;
        self->mGroup = group;
        self->mWasHit = 0;
        self->mHits = -1;
        switch (group) {
        case 1:
            self->mIsOn = &gMantisThrow1;
            self->mIsDone = &gThrow1Done;
            self->mCount = 8;
            break;
        case 2:
            self->mIsOn = &gMantisThrow2;
            self->mIsDone = &gThrow2Done;
            self->mCount = 8;
            break;
        case 3:
            self->mIsOn = &gMantisThrow3;
            self->mIsDone = &gThrow3Done;
            self->mCount = 8;
            break;
        case 4:
            self->mIsOn = &sThrow4On;
            self->mIsDone = &gThrow4Done;
            self->mCount = 6;
            break;
        case 5:
            self->mIsOn = &sThrow5On;
            self->mIsDone = &gThrow5Done;
            self->mCount = 6;
            break;
        }
        ActorSetFuncs(self, (ActorFunc)ThrowUpdate, (ActorFunc)ThrowEnd);
        if (ThrowInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
