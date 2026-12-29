#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Transform.h"
#include "Game/SprayDots.h"
#include "Game/SpraySource.h"

/* Game/SceneEffects.c makes it for a cutscene. */

typedef struct SpraySource {
    Actor mActor;                   /* 0x00 */
    Matrix mAt;                     /* 0x30 */
    Vec4 mOffset;                   /* 0x70  always 0 */
    Vec4 mGoal;                     /* 0x80  100 mm before the place */
    s32 mCountdown;                 /* 0x90  frames; always 0 here */
    s32 mStep;                      /* 0x94  frames between two of them while it counts down; never set here */
    f32 mSpeed;                     /* 0x98 */
    u32 mColor;                     /* 0x9C */
} SpraySource;
CHECK_SIZEOF(SpraySource, 0xA0);

static void SpraySourceUpdate(SpraySource* self) {
    if (self->mCountdown > 0) {
        if (self->mCountdown % self->mStep == 0) {
            NewSprayDots(&self->mAt, &self->mOffset, &self->mGoal, self->mColor, self->mSpeed);
        }
        self->mCountdown--;
    } else {
        self->mCountdown = 0;
    }
}

static void SpraySourceEnd(SpraySource* self) {
    self->mCountdown = 0;
}

static void SpraySourceInit(SpraySource* self, const Matrix* at, u32 color) {
    Vec4 way;

    self->mAt = *at;
    self->mOffset.x = 0.0f;
    self->mOffset.y = 0.0f;
    self->mOffset.z = 0.0f;
    self->mGoal.x = 0.0f;
    self->mGoal.y = 0.0f;
    self->mGoal.z = 100.0f;
    TransformSet(&self->mAt);
    TransformDirections(&self->mGoal, &way, 1);
    self->mGoal.x = way.x + self->mAt.mRow[3].x;
    self->mGoal.y = way.y + self->mAt.mRow[3].y;
    self->mGoal.z = way.z + self->mAt.mRow[3].z;
    self->mSpeed = 1.0f;
    self->mCountdown = 0;
    self->mColor = color;
}

static s32 SpraySourceMessage(SpraySource* self, s32 message, s32* words) {
    Vec4 way;
    void* dots;

    switch (message) {
    case 0x8000:
        self->mAt = *(Matrix*)words;
        break;
    case 0:
        self->mGoal.x = 0.0f;
        self->mGoal.y = 0.0f;
        self->mGoal.z = 100.0f;
        TransformSet(&self->mAt);
        TransformDirections(&self->mGoal, &way, 1);
        self->mGoal.x = way.x + self->mAt.mRow[3].x;
        self->mGoal.y = way.y + self->mAt.mRow[3].y;
        self->mGoal.z = way.z + self->mAt.mRow[3].z;
        dots = NewSprayDots(&self->mAt, &self->mOffset, &self->mGoal, self->mColor, self->mSpeed);
        ActorLink(self, dots);
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewSpraySource(const Matrix* at, u32 color) {
    SpraySource* self;

    if (gState->mFlags & 8) {       /* no blood */
        return NULL;
    }
    if (at == NULL) {
        return NULL;
    }
    self = ActorNew(8, kActorNoLowMemory, sizeof(SpraySource), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SpraySourceUpdate, (ActorFunc)SpraySourceEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        SpraySourceInit(self, at, color);
        ActorSetMessage(self, (ActorMessageFunc)SpraySourceMessage);
    }
    return self;
}
