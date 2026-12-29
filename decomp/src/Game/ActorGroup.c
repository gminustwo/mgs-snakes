#include "Engine/Actor.h"
#include "Game/FireWall.h"

/* An actor that keeps others together: they are its children and get its messages. */

typedef struct ActorGroup {
    Actor mActor;                   /* 0x00 */
    Matrix mMatrix;                 /* 0x30 */
    s32 x70_;                       /* 0x70  0 */
} ActorGroup;
CHECK_SIZEOF(ActorGroup, 0x74);

static void ActorGroupUpdate(ActorGroup* self) {
    self->x70_ = 0;
}

static void ActorGroupEnd(ActorGroup* self) {
    self->x70_ = 0;
}

static void ActorGroupInit(ActorGroup* self, Matrix* at) {
    self->mMatrix = *at;
    self->x70_ = 0;
}

static s32 ActorGroupMessage(ActorGroup* self, s32 message, s32* words) {
    switch (message) {
    case 0x8000:
        self->mMatrix = *(Matrix*)words;
        ActorSendToChildren(self, message, (s32)words);
        break;
    default:
        ActorSendToChildren(self, message, (s32)words);
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewActorGroup(Matrix* at) {
    ActorGroup* self;

    if (at == NULL) {
        return NULL;
    }
    self = ActorNew(8, kActorNoLowMemory, sizeof(ActorGroup), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ActorGroupUpdate, (ActorFunc)ActorGroupEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        ActorGroupInit(self, at);
        ActorSetMessage(self, (ActorMessageFunc)ActorGroupMessage);
    }
    return self;
}
