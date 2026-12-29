#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Control.h"
#include "Game/Ground.h"
#include "Game/MantisThing.h"
#include "Game/Walls.h"
#include "Sdk/MTX.h"

/* Three heavy things tremble, rise, stand in a ring around Snake and go round him, then fly outwards and back to where they were. */

enum { kStompers = 3, kStomperName = 0x87D3CE };

enum { kStompRises, kStompTurns, kStompReturns };       /* MantisStomp.mStates */

enum {                              /* gMantisStomp: the slowest of what they do together */
    kStompOff = 0, kStompOn = 1, kStompFacing = 2, kStompSpreading = 3
};

typedef struct MantisStomp {
    struct Actor* mNext;            /* 0x00  an Actor's first fields */
    u8 mActor[0x1C];
    ThingInfo* mThings[kStompers];  /* 0x20 */
    s32 mStates[kStompers];         /* 0x2C */
    s32 mSteps[kStompers];          /* 0x38  of the state */
    s32 mTimes[kStompers];          /* 0x44  below 0: it isn't its turn yet */
    s16 mAngles[4];                 /* 0x50 */
    Vec4 mPlaces[kStompers];        /* 0x58  in the ring */
    s32 mRadius[kStompers];         /* 0x88 */
    s32 mTurn;                      /* 0x94 */
    s32 mTurnTo;                    /* 0x98 */
    s32 mWait;                      /* 0x9C */
} MantisStomp;
CHECK_OFFSETOF(MantisStomp, mPlaces, 0x58);
CHECK_SIZEOF(MantisStomp, 0xA0);



s32 gMantisStomp;
static s32 sBack;                   /* how many are back */
static Vec4 sMiddle;

static s32 sMinX = -4000, sMaxX = 2500, sMinZ = -1000, sMaxZ = 2000;
static s32 sIsFar[kStompers] = {0, 0, 0};

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))

/* How far a thing can go that way, at most 6000. */
static s32 StompRoom(ThingInfo* info, Vec4* way) {
    Vec4 end;
    Vec4 at;
    Vec4 to;
    Vec4* hit;
    s32 distance;

    at = info->mControl->mPosition;
    VecSetLength(way, &to, VecLength(way), 6000.0f);
    PSVEC4Add(&to, &at, hit = &end);
    distance = 6000;
    if (fn_7F10B744(info->mControl->mMap, &at, hit, 0x4F, 0, 0)) {
        fn_7F10B7C4(hit);
        VecSubtract(hit, &info->mControl->mPosition, &to);
        distance = VecLength(&to);
    }
    return distance;
}

static s32 StompTremble(ThingInfo* info, s32 time) {
    info->mControl->mPosition = info->mStart;
    if (time == 128) {
        info->mControl->mStep = lbl_7F493220;
        return 1;
    }
    if (time == 0) {
        SoundPlaySpaced(0x6C8, &info->mControl->mPosition, 1, 15);
    }
    info->mControl->mStep.x = RandomSigned(16);
    info->mControl->mStep.y = RandomSigned(16);
    info->mControl->mStep.z = RandomSigned(16);
    return 0;
}

static void StompSway(Control* control) {
    s32 time = gFrames % 64;

    control->mPosition.y += (f32)(240.0 * (AngleSin(32.0 * time) - AngleSin(32.0 * (time - 1.0))) / 4096.0);
}

static s32 StompGoTo(ThingInfo* info, Vec4* to) {
    f32 y = info->mControl->mPosition.y;

    EaseFAllBy(&info->mControl->mPosition, to, 3, 32.0f);
    info->mControl->mPosition.y = y;
    if (fn_7F030A40(info->mControl->mPosition.x - to->x) <= 60.0 && fn_7F030A40(info->mControl->mPosition.z - to->z) <= 60.0) {
        return 1;
    }
    return 0;
}

static s32 StompRiseTo(ThingInfo* info, f32 y) {
    info->mControl->mPosition.y = EaseFBy(info->mControl->mPosition.y, y, 32.0f);
    return fn_7F030A40(info->mControl->mPosition.y - y) <= 60.0;
}

static void StompFace(MantisStomp* self) {
    Vec4 way;

    VecSubtract(&gSnakePosition, &lbl_805577FC, &way);
    self->mTurn = VecYaw(&way);
}

static void StompPlace(MantisStomp* self, s32 which) {
    Matrix before;
    Vec4 middle;
    Vec4 way;
    Angles angles;

    TransformGet(&before);
    middle.x = sMiddle.x;
    middle.z = sMiddle.z;
    middle.y = 0.0f;
    angles.x = angles.z = 0;
    angles.y = self->mAngles[which] + self->mTurn;
    way.x = way.y = 0.0f;
    way.z = self->mRadius[which];
    TransformMake(&middle, &angles);
    TransformDirections(&way, &way, 1);
    PSVEC4Add(&middle, &way, &self->mPlaces[which]);
    TransformSet(&before);
}

/* The ring is where Snake is now, but not too near the walls. */
static void StompAim(void) {
    sMiddle.y = gState->mPlace[1];
    sMiddle.x = MAX(sMinX, gState->mPlace[0]);
    sMiddle.x = MIN(sMaxX, sMiddle.x);
    sMiddle.z = MAX(sMinZ, gState->mPlace[2]);
    sMiddle.z = MIN(sMaxZ, sMiddle.z);
}

static void StompRise(MantisStomp* self, ThingInfo* info, s32 time, s32 which) {
    switch (self->mSteps[which]) {
    case 0:
        if (time == 0 && which == 0) {
            StompAim();
        }
        if (info->mWasHit) {
            self->mSteps[which]++;
            info->mControl->mPosition = info->mStart;
        } else if (StompTremble(info, time)) {
            self->mSteps[which]++;
        }
        break;
    case 1:
        if (info->mWasHit) {
            self->mSteps[which]++;
            info->mControl->mPosition = info->mStart;
        } else if (StompRiseTo(info, 2000.0f)) {
            info->mControl->mTurn.y = self->mAngles[which] + self->mTurn;
            self->mSteps[which]++;
            SoundPlaySpaced(0x6C9, &info->mControl->mPosition, 1, 15);
        }
        break;
    case 2:
        if (info->mWasHit) {
            self->mSteps[which]++;
            info->mControl->mPosition = info->mStart;
        } else {
            StompPlace(self, which);
            if (StompGoTo(info, &self->mPlaces[which])) {
                self->mSteps[which]++;
            }
        }
        break;
    case 3:
        if (info->mWasHit) {
            self->mSteps[which] = 0;
            info->mControl->mPosition = info->mStart;
            self->mStates[which] = kStompTurns;
        } else {
            StompPlace(self, which);
            if (StompRiseTo(info, 1600.0f)) {
                if (--self->mWait <= 0) {
                    self->mSteps[which] = 0;
                    self->mStates[which] = kStompTurns;
                }
            }
            info->mControl->mPosition.x = EaseFBy16(info->mControl->mPosition.x, self->mPlaces[which].x);
            info->mControl->mPosition.z = EaseFBy16(info->mControl->mPosition.z, self->mPlaces[which].z);
        }
        break;
    }
}

static void StompTurn(MantisStomp* self, ThingInfo* info, s32 time, s32 which) {
    s32 way;

    info->mFlags &= ~kThingIsFree;
    if (gMantisStomp == kStompSpreading) {
        if (!info->mWasHit) {
            self->mRadius[which] += 100;
        }
        if (self->mRadius[which] > 4000) {
            sIsFar[which] = 1;
        }
    }
    if (!info->mWasHit) {
        Vec4 way;
        Vec4 copy;

        StompSway(info->mControl);
        StompPlace(self, which);
        self->mPlaces[which].y = info->mControl->mPosition.y;
        VecSubtract(&self->mPlaces[which], &info->mControl->mPosition, &way);
        copy = way;
        if (StompRoom(info, &copy) > 600) {
            info->mControl->mPosition.x = self->mPlaces[which].x;
            info->mControl->mPosition.z = self->mPlaces[which].z;
        }
    } else {
        sIsFar[which] = 1;
    }
    if (!self->mStates[0] || !self->mStates[1] || !self->mStates[2]) {
        return;
    }
    if (gMantisStomp < kStompFacing) {
        gMantisStomp = kStompFacing;
        StompFace(self);
        self->mTurnTo = self->mTurn;
        self->mTurn = 0;
        SoundPlaySpaced(0x6C9, &info->mControl->mPosition, 1, 15);
    }
    way = AngleWay(self->mTurn, self->mTurnTo);
    if (way > 0) {
        if (way > 48) {
            way = 48;
        }
    } else {
        if (way < -48) {
            way = -48;
        }
    }
    self->mTurn += way;
    if ((self->mTurn & 0xFFF) == (self->mTurnTo & 0xFFF)) {
        gMantisStomp = kStompSpreading;
    }
    if (sIsFar[0] == 1 && sIsFar[1] == 1 && sIsFar[2] == 1) {
        self->mStates[0] = kStompReturns;
        self->mStates[1] = kStompReturns;
        self->mStates[2] = kStompReturns;
    }
}

static void StompReturn(MantisStomp* self, ThingInfo* info, s32 time, s32 which) {
    info->mFlags |= kThingIsFree;
    if (!info->mWasHit || (self->mThings[0]->mWasHit && self->mThings[1]->mWasHit && self->mThings[2]->mWasHit)) {
        gMantisStomp = kStompOn;
    }
    switch (self->mSteps[which]) {
    case 0:
        if (info->mWasHit) {
            info->mControl->mPosition = info->mStart;
            self->mSteps[which]++;
        } else if (StompRiseTo(info, 2200.0f)) {
            self->mSteps[which]++;
            SoundPlaySpaced(0x6C9, &info->mControl->mPosition, 1, 15);
        }
        break;
    case 1:
        if (info->mWasHit) {
            info->mControl->mPosition = info->mStart;
            self->mSteps[which]++;
        } else if (StompGoTo(info, &info->mStart)) {
            info->mControl->mTurn.y = info->mStartRotation.y;
            self->mSteps[which]++;
        }
        break;
    case 2:
        if (StompRiseTo(info, info->mStart.y)) {
            SoundPlaySpaced(0x6C8, &info->mControl->mPosition, 1, 15);
            info->mControl->mPosition.y = info->mStart.y;
            sBack++;
            self->mSteps[which]++;
            if (sBack == kStompers) {
                sBack = 0;
                ActorEnd(self);
                sIsFar[0] = 0;
                sIsFar[1] = 0;
                sIsFar[2] = 0;
            }
        }
        break;
    }
}

static void StompUpdate(MantisStomp* self) {
    s32 i;

    if (gMantisStomp < 0) {
        ActorEnd(self);
        return;
    }
    for (i = 0; i < kStompers; i++) {
        s32 time = self->mTimes[i]++;
        ThingInfo* info = self->mThings[i];

        switch (self->mStates[i]) {
        case kStompRises:
            if (time >= 0) {
                StompRise(self, info, time, i);
            }
            break;
        case kStompTurns:
            StompTurn(self, info, time, i);
            break;
        case kStompReturns:
            StompReturn(self, info, time, i);
            break;
        }
    }
}

static void StompEnd(MantisStomp* self) {
    s32 i;

    for (i = 0; i < kStompers; i++) {
        ThingInfo* info = self->mThings[i];

        if (info->mControl != NULL) {
            info->mFlags &= ~(kThingIsFree | kThingKeepsLife | 8 | kThingFlies | kThingStands);
            info->mFlags &= ~kThingIsPushed;
            info->mControl->mStep = lbl_7F493220;
            info->mControl->mPosition = info->mStart;
            info->mControl->mTurn = info->mStartRotation;
            info->mWasHit = 0;
        }
    }
    gMantisStomp = kStompOff;
}

static s32 StompInit(MantisStomp* self) {
    s32 i;

    for (i = 0; i < kStompers; i++) {
        ThingInfo* info = ThingFind(kStomperName + i);

        if (info == NULL) {
            return -1;
        }
        info->mFlags &= ~(kThingIsPushed | kThingTouched);
        info->mFlags |= kThingIsFree | kThingKeepsLife | 8 | kThingFlies | kThingStands;
        self->mThings[i] = info;
        self->mStates[i] = kStompRises;
        self->mSteps[i] = 0;
        self->mAngles[i] = i * 256 - 256;
        self->mTimes[i] = -i * 32;
        self->mRadius[i] = 960;
    }
    self->mWait = 70;
    self->mTurn = 0;
    gMantisStomp = kStompOn;
    return 0;
}

void* NewMantisStomp(void) {
    MantisStomp* self;

    if (gMantisStomp > 0) {
        return NULL;
    }
    self = ActorNew(8, 0x2000, sizeof(MantisStomp), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)StompUpdate, (ActorFunc)StompEnd);
        if (StompInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
