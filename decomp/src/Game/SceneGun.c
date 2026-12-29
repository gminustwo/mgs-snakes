#include "Engine/Actor.h"
#include "Game/SceneBullet.h"

/* A gun of a cutscene: the scene moves it and tells it to shoot. It does nothing by itself. */

typedef struct SceneGun {
    Actor mActor;                   /* 0x00 */
    s32 x30_;                       /* 0x30 */
    Matrix mMatrix;                 /* 0x34 */
    s32 x74_;                       /* 0x74 */
} SceneGun;
CHECK_SIZEOF(SceneGun, 0x78);

static void SceneGunUpdate(SceneGun* self) {
}

static void SceneGunEnd(SceneGun* self) {
}

static s32 SceneGunInit(SceneGun* self) {
    return 0;
}

/* The scene's messages. value: the message's values */
static s32 SceneGunMessage(SceneGun* self, s32 message, s32 value) {
    switch (message) {
    case 2:
        SceneBulletFire(&self->mMatrix, ((s32*)value)[1]);
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneGun(const Matrix* at) {
    SceneGun* self = ActorNew(8, 0x2000, sizeof(SceneGun), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneGunUpdate, (ActorFunc)SceneGunEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        *(Matrix*)&self->x30_ = *at;            /* four bytes too early, and once more at the right place */
        self->mMatrix = *at;
        if (SceneGunInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneGunMessage);
    }
    return self;
}
