#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/Control.h"
#include "Game/MantisThing.h"
#include "Game/SoundPlace.h"
#include "Sdk/MTX.h"
#include "Sound/Voice.h"

/* Three things of Psycho Mantis's room (Game/MantisThing.h) that tremble, rise, circle around him and go back to where they stood. */

enum { kCircle = 3 };

enum { kRises = 0, kCircles = 1, kReturns = 2 };       /* MantisCircle.mStates */

typedef struct MantisCircle {
    ActorListEnd mActor;            /* 0x00  an actor's first fields */
    ThingInfo* mThings[kCircle];    /* 0x20 */
    s32 mStates[kCircle];           /* 0x2C */
    s32 mSteps[kCircle];            /* 0x38  within the state */
    s32 mTimes[kCircle];            /* 0x44  frames; begin below 0: one after the other */
    s32 mAngles[kCircle];           /* 0x50 */
    Vec4 mPlaces[kCircle];          /* 0x5C  on the circle */
    s32 mRadius[kCircle];           /* 0x8C */
    s32 x98_;
    s32 mVoice;                     /* 0x9C  the trembling's sound */
    s32 mBackCount;                 /* 0xA0 */
} MantisCircle;
CHECK_OFFSETOF(MantisCircle, mPlaces, 0x5C);
CHECK_SIZEOF(MantisCircle, 0xA4);


s32 gMantisCircle;                  /* 1: they are up, 2: they circle; below 0: it shall end */


INLINE f32 Sin4096(f32 angle) {
    return 4096.0f * sinf(2.0f * (3.1415927f * angle) / 4096.0f);
}

/* It trembles where it stands. 1: long enough */
s32 CircleTremble(MantisCircle* self, ThingInfo* thing, s32 time) {
    thing->mControl->mPosition = thing->mStart;
    if (time >= 96) {
        thing->mControl->mStep = lbl_7F493220;
        if (fn_80051BB0(self->mVoice, 0, 0)) {
            fn_80050B54(self->mVoice, 0);
            self->mVoice = 0;
        }
        SoundPlayAt(0x844, &thing->mControl->mPosition, 1);
        return 1;
    }
    if (!fn_80051BB0(self->mVoice, 0, 0)) {
        self->mVoice = SoundStartWith(0x843, 63, NULL, 0x25, 0);
    }
    thing->mControl->mStep.x = RandomSigned(16);
    thing->mControl->mStep.y = RandomSigned(16);
    thing->mControl->mStep.z = RandomSigned(16);
    return 0;
}

/* up and down, about once a second */
static void CircleBob(Control* control) {
    s32 time = gFrames % 64;
    f32 before, step;

    before = Sin4096(32.0 * (time - 1));
    step = Sin4096(32.0 * time) - before;
    control->mPosition.y += (s32)(240.0 * step / 4096.0);
}

static s32 CircleRise(ThingInfo* thing) {
    thing->mControl->mPosition.y = EaseFBy8(thing->mControl->mPosition.y, 2800.0f);
    return fn_7F030A40(thing->mControl->mPosition.y - 2800.0) <= 96.0;
}

/* at the height it has */
static s32 CircleGoTo(ThingInfo* thing, Vec4* to) {
    f32 y = thing->mControl->mPosition.y;

    EaseFAllBy8(&thing->mControl->mPosition, to, 3);
    thing->mControl->mPosition.y = y;
    if (fn_7F030A40(thing->mControl->mPosition.x - to->x) <= 60.0 && fn_7F030A40(thing->mControl->mPosition.z - to->z) <= 60.0) {
        return 1;
    }
    return 0;
}

static s32 CircleGoToHeight(ThingInfo* thing, f32 y) {
    thing->mControl->mPosition.y = EaseFBy8(thing->mControl->mPosition.y, y);
    return fn_7F030A40(thing->mControl->mPosition.y - y) <= 60.0;
}

static void CirclePlace(MantisCircle* self, s32 i) {
    Matrix before;
    Vec4 middle;
    Vec4 way;
    Angles turn;

    TransformGet(&before);
    middle.x = lbl_805577FC.x;
    middle.z = lbl_805577FC.z;
    middle.y = 0.0f;
    turn.x = turn.z = 0;
    turn.y = self->mAngles[i];
    way.x = 0.0f;
    way.y = 0.0f;
    way.z = self->mRadius[i];
    TransformMake(&middle, &turn);
    TransformDirections(&way, &way, 1);
    PSVEC4Add(&middle, &way, &self->mPlaces[i]);
    TransformSet(&before);
}

static void CircleRises(MantisCircle* self, ThingInfo* thing, s32 time, s32 i) {
    if (thing->mWasHit) {
        self->mSteps[i] = 0;
        self->mStates[i] = kCircles;
        thing->mControl->mStep = lbl_7F493220;
        return;
    }
    switch (self->mSteps[i]) {
    case 0:
        if (CircleTremble(self, thing, time)) {
            self->mSteps[i]++;
        }
        break;
    case 1:
        if (CircleRise(thing)) {
            thing->mControl->mTurn.y = self->mAngles[i];
            SoundPlaySpaced(0x6C9, &thing->mControl->mPosition, 1, 15);
            self->mSteps[i]++;
        }
        break;
    case 2:
        CirclePlace(self, i);
        if (CircleGoTo(thing, &self->mPlaces[i])) {
            self->mSteps[i]++;
        }
        break;
    case 3:
        CirclePlace(self, i);
        if (CircleGoToHeight(thing, 1000.0f)) {
            self->mSteps[i] = 0;
            self->mStates[i] = kCircles;
        }
        thing->mControl->mPosition.x = EaseFBy4(thing->mControl->mPosition.x, self->mPlaces[i].x);
        thing->mControl->mPosition.z = EaseFBy4(thing->mControl->mPosition.z, self->mPlaces[i].z);
        CircleBob(thing->mControl);
        break;
    }
}

static s32 sShrinks[kCircle] = {0, 0, 0};       /* 1: the circle gets smaller */

static void CircleCircles(MantisCircle* self, ThingInfo* thing, s32 time, s32 i) {
    if (thing->mWasHit) {
        self->mSteps[i] = 0;
        self->mStates[i] = kReturns;
        return;
    }
    switch (sShrinks[i]) {
    case 0:
        self->mRadius[i] += 18;
        if (self->mRadius[i] > 3500) {
            sShrinks[i] = 1;
        }
        break;
    case 1:
        self->mRadius[i] -= 18;
        if (self->mRadius[i] < 1000) {
            sShrinks[i] = 0;
        }
        break;
    }
    CircleBob(thing->mControl);
    CirclePlace(self, i);
    thing->mControl->mPosition.x = self->mPlaces[i].x;
    thing->mControl->mPosition.z = self->mPlaces[i].z;
    if (self->mStates[0] == kRises || self->mStates[1] == kRises || self->mStates[2] == kRises) {
        return;
    }
    gMantisCircle = 2;
    if (gFrames % 32 == 0) {
        SoundPlaySpaced(0x6C9, &thing->mControl->mPosition, 1, 15);
    }
    self->mAngles[i] = (self->mAngles[i] + 0x20) & 0xFFF;
    thing->mControl->mTurn.y = self->mAngles[i];
    if (time >= 840) {
        self->mStates[0] = kReturns;
        self->mStates[1] = kReturns;
        self->mStates[2] = kReturns;
    }
}

static void CircleReturns(MantisCircle* self, ThingInfo* thing, s32 time, s32 i) {
    switch (self->mSteps[i]) {
    case 0:
        if (CircleRise(thing)) {
            thing->mControl->mTurn.y = thing->mStartRotation.y;
            self->mSteps[i]++;
            SoundPlaySpaced(0x6C9, &thing->mControl->mPosition, 1, 15);
        }
        break;
    case 1:
        if (CircleGoTo(thing, &thing->mStart)) {
            self->mSteps[i]++;
        }
        break;
    case 2:
        if (CircleGoToHeight(thing, 0.0f)) {
            thing->mControl->mPosition.y = thing->mStart.y;
            self->mBackCount++;
            self->mSteps[i]++;
            thing->mFlags &= ~kThingFlies;
            if (self->mBackCount == kCircle) {
                SoundPlayAt(0x842, &thing->mControl->mPosition, 1);
                self->mBackCount = 0;
                ActorEnd(self);
                sShrinks[0] = 0;
                sShrinks[1] = 0;
                sShrinks[2] = 0;
            }
        }
        break;
    }
}

static void CircleUpdate(MantisCircle* self) {
    s32 i;

    if (gMantisCircle < 0) {
        ActorEnd(self);
        return;
    }
    for (i = 0; i < kCircle; i++) {
        s32 time = self->mTimes[i]++;
        ThingInfo* thing = self->mThings[i];

        switch (self->mStates[i]) {
        case kRises:
            if (time >= 0) {
                CircleRises(self, thing, time, i);
            }
            break;
        case kCircles:
            CircleCircles(self, thing, time, i);
            break;
        case kReturns:
            CircleReturns(self, thing, time, i);
            break;
        }
    }
}

enum { kThingUp = kThingIsFree | kThingKeepsLife | kThingStands | kThingFlies | 8 };

static void CircleEnd(MantisCircle* self) {
    s32 i;

    for (i = 0; i < kCircle; i++) {
        ThingInfo* thing = self->mThings[i];

        if (thing->mControl != NULL) {
            thing->mFlags &= ~kThingUp;
            thing->mControl->mPosition = thing->mStart;
            thing->mControl->mTurn = thing->mStartRotation;
            thing->mControl->mStep = lbl_7F493220;
            thing->mWasHit = 0;
        }
    }
    gMantisCircle = 0;
    self->mBackCount = 0;
}

static s32 CircleInit(MantisCircle* self) {
    s32 i;

    for (i = 0; i < kCircle; i++) {
        ThingInfo* thing = ThingFind(0x4667C7 + i);

        if (thing == NULL) {
            return -1;
        }
        thing->mFlags &= ~(kThingTouched | kThingIsPushed);
        thing->mFlags |= kThingUp;
        self->mThings[i] = thing;
        self->mStates[i] = kRises;
        self->mSteps[i] = 0;
        self->mAngles[i] = i * (4096 / 3);
        self->mTimes[i] = -(i * 32);
        self->mRadius[i] = 1000;
    }
    gMantisCircle = 1;
    self->mBackCount = 0;
    return 0;
}

void* NewMantisCircle(void) {
    MantisCircle* self;

    if (gMantisCircle > 0) {
        return NULL;
    }
    self = ActorNew(8, 0x2000, sizeof(MantisCircle), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CircleUpdate, (ActorFunc)CircleEnd);
        if (CircleInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
