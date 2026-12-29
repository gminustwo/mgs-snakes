#include "Engine/Actor.h"
#include "Game/Effects.h"
#include "Game/SceneParts.h"

/* The same as Game/SceneTail.c for somebody else, with hair to go with the model. */

typedef struct SceneHair {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    Body* mBody;                    /* 0x34 */
    void* mSwing;                   /* 0x38 */
} SceneHair;
CHECK_SIZEOF(SceneHair, 0x3C);

static void SceneHairUpdate(void* actor) {
    SceneHair* self = actor;

    if (self->mSwing != NULL) {
        fn_7F306938(self->mSwing);
    }
}

static void SceneHairEnd(void* actor) {
    SceneHair* self = actor;

    if (self->mSwing != NULL) {
        fn_7F306768(self->mSwing);
    }
}

static s32 SceneHairInit(SceneHair* self, s32 name, Body* body, s32 flags) {
    self->mName = name;
    self->mBody = body;
    if (flags & kScenePartsFirst) {
        if (body->mObject->mModel->mResource == 0x313BB2) {
            ActorLink(self, HairNew(0xD67916, 0x2945F8, 15, body, &lbl_7F493220, &gNoAngles, 0, 0, 0x761A1E, 1.3f));
        } else {
            ActorLink(self, HairNew(0xD67916, 0x738E2C, 15, body, &lbl_7F493220, &gNoAngles, 0, 0, 0xBABEA1, 1.1f));
        }
    } else if (flags & kScenePartsSecond) {
        ActorLink(self, HairNew(0xD67916, 0x4B2CF2, 18, body, &lbl_7F493220, &gNoAngles, 0, 0, 0xBABEA1, 1.3f));
    }
    self->mSwing = fn_7F306788(body->mObject, 0x15, 13, 17, 2);
    return 0;
}

void* NewSceneHair(s32 name, Body* body, s32 flags) {
    SceneHair* self = ActorNew(6, 0x2000, sizeof(SceneHair), 0);

    if (self != NULL) {
        ActorSetFuncs(self, SceneHairUpdate, SceneHairEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SceneHairInit(self, name, body, flags) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
