#include "Engine/Actor.h"
#include "Game/RisingPuffs.h"
#include "Game/SceneColor.h"
#include "Game/SmokeHaze.h"
#include "Game/SmokeMix.h"
#include "Game/WindPuffs.h"

/* Game/SceneEffects.c makes it for a cutscene. */

typedef struct SmokeMix {
    Actor mActor;                   /* 0x00 */
    Matrix mAt;                     /* 0x30 */
    s32 mCount;                     /* 0x70  always 0 */
    u32 mHazeColor;                 /* 0x74 */
    u32 mPuffColor;                 /* 0x78 */
    u32 mWindColor;                 /* 0x7C */
    u32 mDarkColor;                 /* 0x80 */
    f32 mSize;                      /* 0x84 */
    s32 mHeight;                    /* 0x88  how far above the haze the puffs begin, 200 mm at mSize 1 */
} SmokeMix;
CHECK_SIZEOF(SmokeMix, 0x8C);

static void SmokeMixUpdate(SmokeMix* self) {
    if (self->mCount < 0) {
        self->mCount = 0;
    }
}

static void SmokeMixEnd(SmokeMix* self) {
    self->mCount = 0;
}

static void SmokeMixInit(SmokeMix* self, const Matrix* at) {
    self->mAt = *at;
    self->mCount = 0;
    SCENE_COLOR_SET(self->mHazeColor, 0xDA, 0x53, 0x10, 0x40);
    SCENE_COLOR_SET(self->mPuffColor, 0x80, 0x80, 0x80, 0x80);
    SCENE_COLOR_SET(self->mWindColor, 0xFA, 0x73, 0x19, 0x80);
    SCENE_COLOR_SET(self->mDarkColor, 0x20, 0x20, 0x20, 0x40);
    self->mSize = 2.0f;
    self->mHeight = 2;
}

static s32 SmokeMixMessage(SmokeMix* self, s32 message, s32* words) {
    Matrix at;
    void* child;

    switch (message) {
    case 0x8000:
        self->mAt = *(Matrix*)words;
        break;
    case 0:
        at = self->mAt;
        child = NewSmokeHaze(&at, self->mHazeColor, self->mSize, 50.0f * self->mSize);
        ActorLink(self, child);
        at.mRow[3].y += 200.0f * self->mSize * (f32)self->mHeight;
        ActorLink(self, NewWindPuffs(&at, self->mWindColor, 1.0f, 100.0f * self->mSize));
        ActorLink(self, NewRisingPuffs(&at, self->mPuffColor, 0, self->mSize, 100.0f * self->mSize));
        ActorLink(self, NewRisingPuffs(&at, self->mDarkColor, 1, self->mSize, 100.0f * self->mSize));
        break;
    case 1:
        SCENE_COLOR_READ(self->mHazeColor, words)
        ActorSendToChildren(self, 1, (s32)words);
        break;
    case 2:
        SCENE_COLOR_READ(self->mWindColor, words)
        ActorSendToChildren(self, 2, (s32)words);
        break;
    case 3:
        SCENE_COLOR_READ(self->mPuffColor, words)
        ActorSendToChildren(self, 3, (s32)words);
        break;
    case 4:
        ActorSendToChildren(self, 4, (s32)words);
        break;
    case 5:
        ActorSendToChildren(self, 5, (s32)words);
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewSmokeMix(const Matrix* at) {
    SmokeMix* self;

    if (at == NULL) {
        return NULL;
    }
    self = ActorNew(8, kActorNoLowMemory, sizeof(SmokeMix), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokeMixUpdate, (ActorFunc)SmokeMixEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        SmokeMixInit(self, at);
        ActorSetMessage(self, (ActorMessageFunc)SmokeMixMessage);
    }
    return self;
}
