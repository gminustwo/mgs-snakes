#include "Engine/System.h"
#include "Game/SceneFx.h"
#include "Game/SceneThings.h"

/* While it lives the cutscene says how fast its effects run: by the x of a matrix. */
typedef struct SceneSpeed {
    Actor mActor;                   /* 0x00 */
    Matrix* mFrom;                  /* 0x30  not looked at again */
    Matrix mAt;                     /* 0x34 */
} SceneSpeed;
CHECK_SIZEOF(SceneSpeed, 0x74);

static void SceneSpeedUpdate(SceneSpeed* self) {
}

static void SceneSpeedEnd(SceneSpeed* self) {
    lbl_7F47E5D0 = 1.0f;
}

static s32 SceneSpeedInit(SceneSpeed* self) {
    return 0;
}

/* 0x8000: value is where a matrix is */
static s32 SceneSpeedMessage(SceneSpeed* self, s32 message, s32 value) {
    switch (message) {
    case 0x8000:
        self->mAt = *(Matrix*)value;
        lbl_7F47E5D0 = self->mAt.mRow[3].x;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneSpeed(Matrix* at) {
    SceneSpeed* self = ActorNew(8, 0x2000, sizeof(SceneSpeed), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneSpeedUpdate, (ActorFunc)SceneSpeedEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mFrom = at;
        self->mAt = *at;
        lbl_7F47E5D0 = self->mAt.mRow[3].x;
        if (SceneSpeedInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneSpeedMessage);
    }
    return self;
}

void* SceneSpeedStart(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    fn_7F114B40(&at, &at, (const Vec4*)&values[1]);
    return NewSceneSpeed(&at);
}
