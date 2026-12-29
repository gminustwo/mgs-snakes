#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Game/Dome.h"
#include "Game/Status.h"
#include "Sdk/MTX.h"

/* Sends out domes of light around a part of somebody, a few at a time, for two seconds or as its messages say. */

#define PI 3.1415937f

enum { kFrames = 120 };

typedef struct DomeSource {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    s32 mCount;                     /* 0x34  how many at once */
    s32 mTimer;                     /* 0x38  until the next ones; 0 or less in a scene: none before a message */
    s32 mInterval;                  /* 0x3C */
    s32 mFramesLeft;                /* 0x40 */
    s32 mFrames;                    /* 0x44 */
    s32 mBright;                    /* 0x48  0-255 */
    f32 mSize;                      /* 0x4C */
    u8 x50_[0x10];
    Vec4* mPlace;                   /* 0x60  the part's */
} DomeSource;
CHECK_SIZEOF(DomeSource, 0x64);

s32 gDomeRandom = 1;
s32 gDomesEnd;
static DomeSource* sSource;
Vec4 gDomePoints[kDomeStrips][kDomeColumns][2];


static void DomeSourceUpdate(DomeSource* self) {
    Vec4 way, at, speed;
    f32 part, scale;
    s32 i;

    gDomesEnd = 0;
    if (GameStatus(0x10000000)) {
        if (self->mTimer <= 0) {
            return;
        }
        part = RandomNext01(&gDomeRandom);
    } else {
        part = (f32)self->mFramesLeft / (f32)self->mFrames;
        self->mFramesLeft--;
        if (self->mFramesLeft <= 0) {
            ActorEnd(self);
            return;
        }
    }
    self->mTimer--;
    if (self->mTimer > 0) {
        return;
    }
    self->mTimer = self->mInterval;
    scale = 0.25f * part + 0.75f;
    for (i = 0; i < self->mCount; i++) {
        f32 pitch, yaw, radius, across;

        pitch = PI / 2.0f * RandomNextBothWays(&gDomeRandom);
        yaw = 2.0f * PI * RandomNext01(&gDomeRandom);
        radius = self->mSize * (0.5f * RandomNext01(&gDomeRandom) + 0.5f);
        across = radius * cosf(pitch);
        way.x = across * sinf(yaw);
        way.y = radius * sinf(pitch);
        way.z = across * cosf(yaw);
        PSVEC4Add(self->mPlace, &way, &at);
        PSVEC4Scale(&way, &speed, 0.005f * RandomNext01(&gDomeRandom));
        NewDome(&at, &speed, self->mSize * scale, 0.1f * RandomNext01(&gDomeRandom) + 0.05f, 0.98f, (u32)((u32)(self->mBright & 0xFF) | ~0xFFLL), 2);
    }
}

static void DomeSourceEnd(DomeSource* self) {
    sSource = NULL;
}

static void DomePoint(Vec4* to, s32 column, f32 y, f32 radius) {
    f32 angle = 2.0f * PI * column / 15.0f;

    to->x = radius * sinf(angle);
    to->y = y;
    to->z = radius * cosf(angle);
}

/* The points: a ball without its ends, open at the top, one strip between every two rings. */
static s32 DomeSourceInit(DomeSource* self) {
    Vec4* low;
    Vec4* high;
    s32 i, k;
    f32 angle, y, radius;

    self->mFrames = kFrames;
    self->mFramesLeft = kFrames;
    self->mTimer = 0;
    self->mInterval = 6;
    self->mCount = 2;
    low = &gDomePoints[0][0][0];
    high = &gDomePoints[0][0][1];
    for (i = 0; i < kDomeRings; i++) {
        angle = PI * (0.05f + 0.55f * i / 7.0f);
        radius = sinf(angle);
        y = -cosf(angle);
        if (i == 0) {
            for (k = 0; k < kDomeColumns; k++) {
                DomePoint(low, k, y, radius);
                low += 2;
            }
        } else if (i == kDomeRings - 1) {
            for (k = 0; k < kDomeColumns; k++) {
                DomePoint(high, k, y, radius);
                high += 2;
            }
        } else {
            for (k = 0; k < kDomeColumns; k++) {
                DomePoint(low, k, y, radius);
                *high = *low;
                low += 2;
                high += 2;
            }
        }
    }
    return 0;
}

/* 0: again, every so many frames, how many, how large (in halves), how bright; 1: all domes go; 2: another random number */
static s32 DomeSourceMessage(DomeSource* self, s32 message, s32 value) {
    s32* words = (s32*)value;

    switch (message) {
    case 0:
        self->mTimer = 1;
        self->mInterval = words[1];
        self->mCount = words[2];
        self->mSize = words[3] / 2.0f;
        self->mBright = words[4];
        break;
    case 1:
        gDomesEnd = 1;
        break;
    case 2:
        gDomeRandom = words[1];
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewDomeSource(s32 name, Matrix* part) {
    DomeSource* self;

    if (GameStatus(0x10000000) && sSource != NULL) {
        return NULL;
    }
    self = ActorNew(9, 0x2000, sizeof(DomeSource), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DomeSourceUpdate, (ActorFunc)DomeSourceEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        self->mPlace = &part->mRow[3];
        self->mSize = 0.0f;
        self->mBright = 0xFF;
        if (DomeSourceInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sSource = self;
        ActorSetMessage(self, (ActorMessageFunc)DomeSourceMessage);
    }
    return self;
}
