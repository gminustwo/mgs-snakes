#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Game/BlastCloud.h"
#include "Game/SceneFx.h"

/* Starts an effect at its place each time a cutscene says so. Game/SceneStarterB.c is nearly the same with another one. */

typedef struct SceneStarter {
    Actor mActor;                   /* 0x00 */
    Matrix mAt;                     /* 0x30 */
} SceneStarter;
CHECK_SIZEOF(SceneStarter, 0x70);

static u8 StarterRun(SceneStarter* self);

static void StarterUpdate(SceneStarter* self) {
    if (!StarterRun(self)) {
        ActorEnd(self);
    }
}

static void StarterEnd(SceneStarter* self) {
}

static u8 StarterRun(SceneStarter* self) {
    return 1;
}

/* size: in percent */
static void StarterStart(SceneStarter* self, const Matrix* at, s32 size) {
    NewBlastCloud(at, size / 100.0f);
}

static void StarterStop(SceneStarter* self) {
}

static void StarterPlaced(SceneStarter* self) {
}

static s32 StarterInit(SceneStarter* self, const Matrix* at) {
    self->mAt = *at;
    StarterPlaced(self);
    return 0;
}

/* value: a list of numbers, the first isn't looked at, or a matrix (0x8000) */
static s32 StarterMessage(SceneStarter* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        StarterStart(self, &self->mAt, ((s32*)value)[1]);
        break;
    case 1:
        StarterStop(self);
        break;
    case 0x8000:
        self->mAt = *(Matrix*)value;
        StarterPlaced(self);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneStarter(const Matrix* at) {
    SceneStarter* self = ActorNew(6, kActorNoLowMemory, sizeof(SceneStarter), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)StarterUpdate, (ActorFunc)StarterEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (StarterInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)StarterMessage);
    }
    return self;
}
