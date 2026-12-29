#include "Engine/Actor.h"
#include "Game/SceneBullet.h"

/* The flash of a gun in a cutscene, at a part of somebody's body. It does nothing by itself. */

typedef struct ScenePartGun {
    Actor mActor;                   /* 0x00 */
    Matrix* mPart;                  /* 0x30 */
    u8 x34_[0x40];                  /* 0x34  a matrix as in SceneGun (a guess) */
    s32 mKind;                      /* 0x74 */
    s32 x78_;                       /* 0x78 */
    s32 x7c_;                       /* 0x7C */
} ScenePartGun;
CHECK_SIZEOF(ScenePartGun, 0x80);


static void ScenePartGunUpdate(ScenePartGun* self) {
}

static void ScenePartGunEnd(ScenePartGun* self) {
}

static s32 ScenePartGunInit(ScenePartGun* self) {
    return 0;
}

static s32 ScenePartGunMessage(ScenePartGun* self, s32 message, s32 value) {
    switch (message) {
    case 2:
        fn_7F2666C8(self->mKind, self->mPart, self->x78_, self->x7c_);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewScenePartGun(Matrix* part, s32 kind, s32 r5, s32 r6) {
    ScenePartGun* self = ActorNew(8, 0x2000, sizeof(ScenePartGun), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScenePartGunUpdate, (ActorFunc)ScenePartGunEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPart = part;
        self->mKind = kind;
        self->x78_ = r5;
        self->x7c_ = r6;
        if (ScenePartGunInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)ScenePartGunMessage);
    }
    return self;
}
