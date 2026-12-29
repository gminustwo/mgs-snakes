#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Game/Particles.h"
#include "Game/SceneFx.h"
#include "Game/SparkFountain.h"

/* Starts a fountain of sparks (Game/SparkFountain.c) at its place each time a cutscene says so. */

#define PI 3.1415927f

typedef struct SceneFountain {
    Actor mActor;                   /* 0x00 */
    Matrix mAt;                     /* 0x30 */
    u8 x70_[0x40];
    u32 mColor;                     /* 0xB0 */
    u8 xb4_[8];
} SceneFountain;
CHECK_SIZEOF(SceneFountain, 0xBC);

static u8 FountainRun(SceneFountain* self);

static void FountainUpdate(SceneFountain* self) {
    if (!FountainRun(self)) {
        ActorEnd(self);
    }
}

static void FountainEnd(SceneFountain* self) {
}

static u8 FountainRun(SceneFountain* self) {
    return 1;
}

/* time: 300 a second, size: in percent, spread: in degrees */
static void FountainStart(SceneFountain* self, const Matrix* at, s32 time, s32 size, s32 spread, s32 count, s32 speed) {
    NewSparkFountain(at, self->mColor, time * 60 / 300, size / 100.0f, PI * spread / 180.0f, count, speed);
}

static s32 FountainInit(SceneFountain* self, const Matrix* at, u32 color) {
    self->mAt = *at;
    self->mColor = color;
    return 0;
}

/* value: a list of numbers, the first isn't looked at, or a matrix (0x8000) */
static s32 FountainMessage(SceneFountain* self, s32 message, s32 value) {
    s32* values = (s32*)value;

    switch (message) {
    case 0:
        FountainStart(self, &self->mAt, values[1], values[2], values[3], values[4], values[5]);
        break;
    case 0x8000:
        self->mAt = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneFountain(const Matrix* at, u32 color) {
    SceneFountain* self;

    if (!EffectsAreFull()) {
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(SceneFountain), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FountainUpdate, (ActorFunc)FountainEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (FountainInit(self, at, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)FountainMessage);
    }
    return self;
}
