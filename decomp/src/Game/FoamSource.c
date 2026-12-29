#include "Engine/Actor.h"
#include "Game/FoamBubbles.h"
#include "Game/FoamSource.h"

/* Game/SceneEffects.c makes it for a cutscene. */

typedef struct FoamSource {
    Actor mActor;                   /* 0x00 */
    Matrix mAt;                     /* 0x30 */
    Vec4 mOffset;                   /* 0x70  always 0 */
    s32 mCount;                     /* 0x80  always 0 */
    u32 mColor;                     /* 0x84 */
    u8 x88_[12];
    void* mBubbles;                 /* 0x94  made by the first message */
} FoamSource;
CHECK_SIZEOF(FoamSource, 0x98);

static void FoamSourceUpdate(FoamSource* self) {
    if (self->mCount < 0) {
        self->mCount = 0;
    }
}

static void FoamSourceEnd(FoamSource* self) {
    self->mCount = 0;
}

static void FoamSourceInit(FoamSource* self, const Matrix* at, u32 color) {
    self->mAt = *at;
    self->mOffset.x = 0.0f;
    self->mOffset.y = 0.0f;
    self->mOffset.z = 0.0f;
    self->mColor = color;
    self->mCount = 0;
    self->mBubbles = NULL;
}

static s32 FoamSourceBegin(FoamSource* self, const Matrix* at, u32 color) {
    FoamSourceInit(self, at, color);
    return 0;
}

static s32 FoamSourceMessage(FoamSource* self, s32 message, s32* words) {
    s32 none[1];                    /* never set, and not looked at by the bubbles */

    switch (message) {
    case 0x8000:
        self->mAt = *(Matrix*)words;
        break;
    case 0:
        if (self->mBubbles == NULL) {
            self->mBubbles = NewFoamBubbles(&self->mAt, &self->mOffset, self->mColor, 1.0f);
            ActorLink(self, self->mBubbles);
        }
        ActorSend(self->mBubbles, 0, (s32)none);
        break;
    case 1:
        if (self->mBubbles == NULL) {
            self->mBubbles = NewFoamBubbles(&self->mAt, &self->mOffset, self->mColor, 1.0f);
            ActorLink(self, self->mBubbles);
        }
        if (self->mBubbles != NULL) {
            ActorSend(self->mBubbles, 1, (s32)none);
        }
        break;
    case 2:
        if (self->mBubbles == NULL) {
            self->mBubbles = NewFoamBubbles(&self->mAt, &self->mOffset, self->mColor, 1.0f);
            ActorLink(self, self->mBubbles);
        }
        if (self->mBubbles != NULL) {
            ActorSend(self->mBubbles, 2, (s32)words);
        }
        break;
    case 3:
        if (self->mBubbles == NULL) {
            self->mBubbles = NewFoamBubbles(&self->mAt, &self->mOffset, self->mColor, 1.0f);
            ActorLink(self, self->mBubbles);
        }
        if (self->mBubbles != NULL) {
            ActorSend(self->mBubbles, 3, (s32)words);
        }
        break;
    case 4:
        if (self->mBubbles == NULL) {
            self->mBubbles = NewFoamBubbles(&self->mAt, &self->mOffset, self->mColor, 1.0f);
            ActorLink(self, self->mBubbles);
        }
        if (self->mBubbles != NULL) {
            ActorSend(self->mBubbles, 4, (s32)words);
        }
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewFoamSource(const Matrix* at, u32 color, f32 force) {
    FoamSource* self;

    if (at == NULL) {
        return NULL;
    }
    self = ActorNew(8, kActorNoLowMemory, sizeof(FoamSource), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FoamSourceUpdate, (ActorFunc)FoamSourceEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (FoamSourceBegin(self, at, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)FoamSourceMessage);
    }
    return self;
}
