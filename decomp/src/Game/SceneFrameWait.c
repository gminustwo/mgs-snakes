#include "Engine/Actor.h"
#include "Engine/gcn_dgd.h"
#include "Game/SceneTasks.h"

/* While it is there a cutscene can switch between 30 pictures a second and what the game had before. */

typedef struct SceneFrameWait {
    Actor mActor;                   /* 0x00 */
    s32 mBefore;                    /* 0x30  gFrameWait when it was made */
} SceneFrameWait;
CHECK_SIZEOF(SceneFrameWait, 0x34);

static void SceneFrameWaitUpdate(SceneFrameWait* self) {
}

static void SceneFrameWaitEnd(SceneFrameWait* self) {
    gFrameWait = self->mBefore;
}

static s32 SceneFrameWaitMessage(SceneFrameWait* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        gFrameWait = 2;
        break;
    case 1:
        gFrameWait = self->mBefore;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneFrameWait(void) {
    SceneFrameWait* self = ActorNew(8, 0x2000, sizeof(SceneFrameWait), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneFrameWaitUpdate, (ActorFunc)SceneFrameWaitEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mBefore = gFrameWait;
        gFrameWait = 2;
        ActorSetMessage(self, (ActorMessageFunc)SceneFrameWaitMessage);
    }
    return self;
}
