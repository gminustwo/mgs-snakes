#include "Engine/Actor.h"
#include "Engine/Math.h"
#include "Game/Effects.h"
#include "Game/SceneTasks.h"

/* Something blows up where the scene's matrix is, each time a message says so. */

typedef struct SceneExplosion {
    Actor mActor;                   /* 0x00 */
    Matrix mMatrix;                 /* 0x30 */
} SceneExplosion;
CHECK_SIZEOF(SceneExplosion, 0x70);

static void SceneExplosionUpdate(SceneExplosion* self) {
}

static void SceneExplosionEnd(SceneExplosion* self) {
}

/* 0 and 1: two kinds of explosions; the second one takes the message's value for its next matrix as well (the game's mistake: a missing
   break) */
static s32 SceneExplosionMessage(SceneExplosion* self, s32 message, s32 value) {
    Vec4 at;

    switch (message) {
    case 0:
        at.x = self->mMatrix.mRow[3].x;
        at.y = self->mMatrix.mRow[3].y;
        at.z = self->mMatrix.mRow[3].z;
        at.w = self->mMatrix.mRow[3].w;
        fn_7F205744(&at, 0);
        break;
    case 1:
        at.x = self->mMatrix.mRow[3].x;
        at.y = self->mMatrix.mRow[3].y;
        at.z = self->mMatrix.mRow[3].z;
        at.w = self->mMatrix.mRow[3].w;
        fn_7F205744(&at, 2);
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneExplosion(const Matrix* at) {
    SceneExplosion* self = ActorNew(8, 0x2000, sizeof(SceneExplosion), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneExplosionUpdate, (ActorFunc)SceneExplosionEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mMatrix = *at;
        ActorSetMessage(self, (ActorMessageFunc)SceneExplosionMessage);
    }
    return self;
}
