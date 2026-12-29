#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Game/Feathers.h"
#include "Game/SceneFx.h"

/* Feathers in a cutscene: they shoot out along z of a matrix each time the scene says so. */
typedef struct SceneJet {
    Actor mActor;                   /* 0x00 */
    Matrix mStart;                  /* 0x30  where it began */
    Matrix mAt;                     /* 0x70  where it is */
    s32 mSeed;                      /* 0xB0 */
} SceneJet;
CHECK_SIZEOF(SceneJet, 0xB4);

static void SceneJetUpdate(SceneJet* self) {
}

static void SceneJetEnd(SceneJet* self) {
}

static s32 SceneJetInit(SceneJet* self) {
    return 0;
}

/* value: a list of numbers (0, the first isn't looked at) or a matrix (0x8000) */
static s32 SceneJetMessage(SceneJet* self, s32 message, s32 value) {
    Vec4 way = {0.0f, 0.0f, 1.0f, 0.0f};
    Vec4 at;

    switch (message) {
    case 0:
        MatrixApply(&self->mAt, &way, &way);
        VecNormalize(&way, &way);
        at = self->mAt.mRow[3];
        NewFeathers(&at, &way, ((s32*)value)[1], self->mSeed);
        break;
    case 0x8000:
        self->mAt = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneJet(Matrix* at, s32 xb0) {
    SceneJet* self = ActorNew(8, 0x2000, sizeof(SceneJet), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneJetUpdate, (ActorFunc)SceneJetEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mStart = *at;
        self->mAt = *at;
        self->mSeed = xb0;
        if (SceneJetInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneJetMessage);
    }
    return self;
}
