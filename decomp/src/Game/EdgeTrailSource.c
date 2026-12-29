#include "Engine/Actor.h"
#include "Game/EdgeTrail.h"
#include "Game/EdgeTrailSource.h"

/* Game/SceneEffects.c makes it for a cutscene. */

typedef struct EdgeTrailSource {
    Actor mActor;                   /* 0x00 */
    Matrix mAt;                     /* 0x30 */
    Vec4 x70_;                      /* 0x70  0, not read here */
    s32 mCount;                     /* 0x80  always 0 */
    u8 x84_[4];
    void* mTrail;                   /* 0x88 */
} EdgeTrailSource;
CHECK_SIZEOF(EdgeTrailSource, 0x8C);

static void EdgeTrailSourceUpdate(EdgeTrailSource* self) {
    if (self->mCount < 0) {
        self->mCount = 0;
    }
}

static void EdgeTrailSourceEnd(EdgeTrailSource* self) {
    self->mCount = 0;
}

static void EdgeTrailSourceInit(EdgeTrailSource* self, const Matrix* at) {
    self->mAt = *at;
    self->x70_.x = 0.0f;
    self->x70_.y = 0.0f;
    self->x70_.z = 0.0f;
    self->mCount = 0;
    self->mTrail = NewEdgeTrail(&self->mAt);
    ActorLink(self, self->mTrail);
}

static s32 EdgeTrailSourceBegin(EdgeTrailSource* self, const Matrix* at) {
    EdgeTrailSourceInit(self, at);
    return 0;
}

static s32 EdgeTrailSourceMessage(EdgeTrailSource* self, s32 message, s32* words) {
    switch (message) {
    case 0x8000:
        self->mAt = *(Matrix*)words;
        break;
    case 0:
    case 1:
    case 2:
    case 3:
    case 4:
        if (self->mTrail != NULL) {
            ActorSend(self->mTrail, message, (s32)words);
        }
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewEdgeTrailSource(const Matrix* at) {
    EdgeTrailSource* self;

    if (at == NULL) {
        return NULL;
    }
    self = ActorNew(8, kActorNoLowMemory, sizeof(EdgeTrailSource), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)EdgeTrailSourceUpdate, (ActorFunc)EdgeTrailSourceEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (EdgeTrailSourceBegin(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)EdgeTrailSourceMessage);
    }
    return self;
}
