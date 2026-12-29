#include "Engine/Actor.h"
#include "Game/CurveTools.h"
#include "Game/SmokeThread.h"
#include "Game/SmokeThreads.h"

/* Game/SceneEffects.c makes it for a cutscene. */

typedef struct SmokeThreads {
    Actor mActor;                   /* 0x00 */
    Matrix mAt;                     /* 0x30 */
    Vec4 x70_;                      /* 0x70  0, not read here */
    s32 mIsOn;                      /* 0x80 */
    s32 mTime;                      /* 0x84  frames since the last one */
    u8 x88_[4];
    u32 mColor;                     /* 0x8C */
    s32 mWait;                      /* 0x90  frames until the next one, also the points it bends at */
    s32 mLeft;                      /* 0x94  frames */
} SmokeThreads;
CHECK_SIZEOF(SmokeThreads, 0x98);

static void SmokeThreadsUpdate(SmokeThreads* self) {
    if (self->mIsOn) {
        self->mLeft--;
        self->mTime++;
        if (self->mTime >= self->mWait && self->mLeft >= 0) {
            void* thread;

            self->mTime = 0;
            self->mWait = RandomBelow(2) + 16;
            thread = NewSmokeThread(&self->mAt, 64, self->mWait, self->mColor);
            ActorLink(self, thread);
        }
    }
}

static void SmokeThreadsEnd(SmokeThreads* self) {
    self->mTime = 0;
}

static void SmokeThreadsInit(SmokeThreads* self, const Matrix* at, u32 color) {
    self->mAt = *at;
    self->x70_.x = 0.0f;
    self->x70_.y = 0.0f;
    self->x70_.z = 0.0f;
    self->mTime = 0;
    self->mColor = color;
    self->mIsOn = 1;
    self->mLeft = 180;
    self->mWait = 0;
}

static s32 SmokeThreadsMessage(SmokeThreads* self, s32 message, s32* words) {
    switch (message) {
    case 0x8000:
        self->mAt = *(Matrix*)words;
        break;
    case 0:
        self->mIsOn = 1;
        self->mLeft = words[1] / 5.0f;
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewSmokeThreads(const Matrix* at, u32 color) {
    SmokeThreads* self;

    if (at == NULL) {
        return NULL;
    }
    self = ActorNew(8, kActorNoLowMemory, sizeof(SmokeThreads), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokeThreadsUpdate, (ActorFunc)SmokeThreadsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        SmokeThreadsInit(self, at, color);
        ActorSetMessage(self, (ActorMessageFunc)SmokeThreadsMessage);
    }
    return self;
}
