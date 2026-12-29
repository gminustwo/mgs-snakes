#include "Engine/Actor.h"
#include "Game/SceneFx.h"
#include "Game/Gear.h"

/* The sling of somebody's gun in a cutscene: an actor that only owns it. */
typedef struct SceneGunSling {
    Actor mActor;                   /* 0x00 */
    Body* mBody;                    /* 0x30 */
    Body* mGun;                     /* 0x34 */
} SceneGunSling;
CHECK_SIZEOF(SceneGunSling, 0x38);

static s32 SceneGunSlingInit(SceneGunSling* self) {
    s32 model = self->mBody->mObject->mModel->mResource;

    switch (model) {
    case 0x1030A2:
    case 0x112BEC:
    case 0x23E574:
    case 0x26E012:
    case 0x914575:
    case 0xDC0276:
        fn_7F13089C(self, self->mBody, self->mGun, self->mBody->mObject->mLight, model);
        break;
    default:
        fn_7F13062C(self, self->mBody, self->mGun, self->mBody->mObject->mLight);
        break;
    }
    return 0;
}

void* NewSceneGunSling(Body* body, Body* gun) {
    SceneGunSling* self = ActorNew(6, 0x2000, sizeof(SceneGunSling), 0);

    if (self != NULL) {
        ActorSetFuncs(self, NULL, NULL);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mBody = body;
        self->mGun = gun;
        if (SceneGunSlingInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
