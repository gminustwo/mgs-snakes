#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/Vector.h"
#include "Game/Control.h"
#include "Game/MantisThing.h"
#include "Sdk/MTX.h"

/* Two things of a pair that tremble, rise, fly around each other in half a circle and settle down, each where the other one was. Afterwards
 * they have the other's name, so that it can be done again. See Game/MantisThing.h. */

enum { kSwapTrembles, kSwapRises, kSwapCrosses, kSwapSettles, kSwapTrades };        /* MantisSwap.mStates */

enum { kSwapName = 0x7FCFFA, kSwapOtherName = 0x592934 };       /* the first one's, + 1: the second one's */

typedef struct MantisSwap {
    struct Actor* mNext;            /* 0x00  an Actor's first fields */
    u8 mActor[0x1C];
    ThingInfo* mThings[2];          /* 0x20 */
    s32 mStates[2];                 /* 0x28 */
    s32 mTimes[2];                  /* 0x30 */
    s32 mCounts[2];                 /* 0x38  crossing: the frames of a whole circle; settling: 1: it goes down */
    s32 mBobs[2];                   /* 0x40  frames */
    u8 x48_[0x20];
    s32 mTime;                      /* 0x68 */
} MantisSwap;
CHECK_SIZEOF(MantisSwap, 0x6C);

typedef s32 (*SwapFunc)(MantisSwap* self, ThingInfo* info, s32 time, s32 which);

s32 gMantisSwap;
s32 gMantisSwaps;                  /* how often it was done */
static s32 sStood;                  /* they had kThingStands before */

static s32 SwapNothing(MantisSwap* self, ThingInfo* info, s32 time, s32 which) {
    return 0;
}

static s32 SwapTremble(MantisSwap* self, ThingInfo* info, s32 time, s32 which) {
    info->mControl->mPosition = info->mStart;
    if (time == 72) {
        info->mControl->mStep = lbl_7F493220;
        return 1;
    }
    if (time == 0) {
        SoundPlaySpaced(0x6CB, &info->mControl->mPosition, 1, 15);
    }
    info->mControl->mStep.x = RandomSigned(16);
    info->mControl->mStep.y = RandomSigned(16);
    info->mControl->mStep.z = RandomSigned(16);
    return 0;
}

static s32 SwapRise(MantisSwap* self, ThingInfo* info, s32 time, s32 which) {
    s32 frame = time % 32;
    s32 before;
    s32 now;

    before = AngleCos((frame - 1) * 128);
    now = -AngleCos(frame * 128);
    info->mControl->mStep.y = (now + before) * 128 / 4096;
    info->mControl->mTurn.y = 0;
    if (time >= 16) {
        if (info->mControl->mTurn.x < 0x400) {
            info->mControl->mTurn.x += 48;
        } else {
            return 1;
        }
    }
    return 0;
}

static s32 SwapCross(MantisSwap* self, ThingInfo* info, s32 time, s32 which) {
    s32 frames;
    s32 radius;
    s32 angle;
    f32 speed;
    s32 half;
    s32 frame;

    if (time == 0) {
        SoundPlaySpaced(0x6C9, &info->mControl->mPosition, 1, 15);
        frames = which != 0 ? 64 : 96;
        half = frames / 2;
        self->mCounts[which] = frames;
        speed = 11522 / half;
        info->mControl->mStep.x = which != 0 ? -speed : speed;
        info->mControl->mStep.x *= 0.5;
    }
    radius = which != 0 ? 3500 : 5500;
    frames = self->mCounts[which];
    frame = time % frames;
    angle = 4096 / frames;
    info->mControl->mStep.z = (f32)radius * (f32)(AngleSin(angle * frame) - AngleSin(angle * (frame - 1))) / 4096.0f;
    info->mControl->mStep.z += which != 0 ? 775 / (frames / 2) : -775 / (frames / 2);
    info->mControl->mStep.z *= 0.5f;
    if (time == frames / 2) {
        info->mControl->mStep = lbl_7F493220;
        return 1;
    }
    info->mControl->mTurn.y = VecYaw(&info->mControl->mStep);
    return 0;
}

/* One turn of bobbing while it turns back. */
static s32 SwapBob(MantisSwap* self, ThingInfo* info, s32 time, s32 which) {
    s32 count;
    s32 frame;
    s32 before;
    s32 now;

    if (time == 0) {
        self->mBobs[which] = 0;
    }
    count = self->mBobs[which];
    frame = count % 32;
    self->mBobs[which] = count + 1;
    if (count + 1 >= 32) {
        info->mControl->mStep.y = 0.0f;
        info->mControl->mTurn = info->mStartRotation;
        return 1;
    }
    before = AngleCos((frame - 1) * 128);
    now = -AngleCos(frame * 128);
    info->mControl->mStep.y = (now + before) * 128 / 4096;
    if (info->mControl->mTurn.x > 0) {
        info->mControl->mTurn.x -= 64;
    }
    return 0;
}

static s32 SwapSettle(MantisSwap* self, ThingInfo* info, s32 time, s32 which) {
    Vec4 way;
    Vec4 goal;
    Vec4 to;
    Vec4 from;
    f32 distance;
    s32 isOver;

    goal = self->mThings[1 - which]->mStart;
    to = goal;
    to.y = 0.0f;
    from = info->mControl->mPosition;
    from.y = 0.0f;
    VecSubtract(&to, &from, &way);
    distance = VecLength(&way);
    if (time == 0) {
        VecSetLength(&way, &info->mControl->mStep, distance, 64.0f);
        self->mCounts[which] = 0;
    }
    switch (self->mCounts[which]) {
    case 0:
        if (distance < 64.0f) {
            info->mControl->mStep.z = 0.0f;
            info->mControl->mStep.x = 0.0f;
        }
        isOver = SwapBob(self, info, time, which);
        if (distance < 64.0f && isOver) {
            info->mControl->mTurn = info->mStartRotation;
            info->mControl->mStep = lbl_7F493220;
            self->mCounts[which] = 1;
        }
        break;
    case 1:
        EaseFAllBy4(&info->mControl->mPosition, &goal, 3);
        VecSubtract(&goal, &info->mControl->mPosition, &to);
        if (VecLength(&to) < 64.0f) {
            info->mControl->mPosition = goal;
            SoundPlaySpaced(0x6CB, &info->mControl->mPosition, 1, 15);
            return 1;
        }
        break;
    }
    return 0;
}

static s32 SwapTrade(MantisSwap* self, ThingInfo* info, s32 time, s32 which) {
    ThingInfo* first;

    if (self->mStates[0] != kSwapTrades || self->mStates[1] != kSwapTrades) {
        return 0;
    }
    first = self->mThings[0];
    self->mThings[0] = self->mThings[1];
    self->mThings[1] = first;
    self->mThings[0]->mStart = self->mThings[0]->mControl->mPosition;
    self->mThings[0]->mControl->mTurn.y += 0x800;
    if (self->mThings[0]->mControl->mTurn.y == 0x1000) {
        self->mThings[0]->mControl->mTurn.y = 0;
    }
    self->mThings[0]->mStartRotation = self->mThings[0]->mControl->mTurn;
    self->mThings[1]->mStart = self->mThings[1]->mControl->mPosition;
    self->mThings[1]->mControl->mTurn.y += 0x800;
    if (self->mThings[1]->mControl->mTurn.y == 0x1000) {
        self->mThings[1]->mControl->mTurn.y = 0;
    }
    self->mThings[1]->mStartRotation = self->mThings[1]->mControl->mTurn;
    self->mThings[0]->mName = kSwapName;
    self->mThings[1]->mName = kSwapName + 1;
    gMantisSwaps++;
    self->mStates[0]++;
    self->mTimes[0] = 0;
    return 1;
}

static void SwapUpdate(MantisSwap* self) {
    s32 i;
    s32 time;
    ThingInfo* info;
    s32 state;
    SwapFunc run;

    if (gMantisSwap < 0) {
        ActorEnd(self);
        return;
    }
    for (i = 0; i < 2; i++) {
        time = self->mTimes[i];
        state = self->mStates[i];
        info = self->mThings[i];
        self->mTimes[i] = time + 1;
        switch (state) {
        case kSwapTrembles:
            run = SwapTremble;
            break;
        case kSwapRises:
            run = SwapRise;
            break;
        case kSwapCrosses:
            run = SwapCross;
            break;
        case kSwapSettles:
            run = SwapSettle;
            break;
        case kSwapTrades:
            run = SwapTrade;
            break;
        default:
            run = SwapNothing;
            if (i == 1) {
                ActorEnd(self);
            }
            break;
        }
        if (run(self, info, time, i)) {
            self->mStates[i]++;
            self->mTimes[i] = 0;
        }
    }
    self->mTime++;
}

static void SwapEnd(MantisSwap* self) {
    s32 i;

    for (i = 0; i < 2; i++) {
        ThingInfo* info = self->mThings[i];

        if (info != NULL) {
            if (sStood == 0) {
                info->mFlags &= ~(kThingStands | kThingFlies | 8);
            } else {
                info->mFlags &= ~(kThingFlies | 8);
            }
            if (info->mControl != NULL) {
                info->mControl->mStep = lbl_7F493220;
                info->mControl->mPosition = info->mStart;
                info->mControl->mTurn = info->mStartRotation;
            }
        }
    }
    gMantisSwap = 0;
}

static s32 SwapInit(MantisSwap* self) {
    s32 i;
    ThingInfo* info;

    for (i = 0; i < 2; i++) {
        info = ThingFind(kSwapName + i);
        if (info == NULL) {
            if (i == 0) {
                info = ThingFind(kSwapOtherName);
            } else if (i == 1) {
                info = ThingFind(kSwapOtherName + 1);
            }
            if (info == NULL) {
                return -1;
            }
        }
        info->mFlags &= ~kThingIsPushed;
        if (info->mFlags & kThingStands) {
            sStood = 1;
        }
        info->mFlags |= kThingStands | kThingFlies | 8;
        self->mThings[i] = info;
        self->mStates[i] = kSwapTrembles;
        self->mTimes[i] = 0;
    }
    self->mTime = 0;
    gMantisSwap = 1;
    return 0;
}

void* NewMantisSwap(void) {
    MantisSwap* self;

    if (gMantisSwap > 0) {
        return NULL;
    }
    self = ActorNew(8, 0x2000, sizeof(MantisSwap), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SwapUpdate, (ActorFunc)SwapEnd);
        if (SwapInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
