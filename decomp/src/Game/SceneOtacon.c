#include "Engine/Actor.h"
#include "Game/Effects.h"
#include "Game/SceneActors.h"

/* For a scene: Otacon's hair (as in Game/Walker.c) and one part of him that swings, his coat (a guess). */

typedef struct SceneOtacon {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    Body* mBody;                    /* 0x34 */
    void* mSwing;                   /* 0x38 */
} SceneOtacon;
CHECK_SIZEOF(SceneOtacon, 0x3C);

void SceneOtaconUpdate(SceneOtacon* self) {
    if (self->mSwing != NULL) {
        fn_7F306938(self->mSwing);
    }
}

void SceneOtaconEnd(SceneOtacon* self) {
    if (self->mSwing != NULL) {
        fn_7F306768(self->mSwing);
    }
}

s32 SceneOtaconInit(SceneOtacon* self, s32 name, Body* body, s32 flags) {
    self->mName = name;
    self->mBody = body;
    if (flags & 2) {
        ActorLink(self, HairNew(0xFBF96F, 0x29275E, 10, body, &lbl_7F493220, &gNoAngles, 0, 0, 0xD61834, 1.6f));
    }
    if (flags & 3) {
        self->mSwing = fn_7F306788(body->mObject, 21, 21, 21, 12);
    }
    return 0;
}

void* NewSceneOtacon(s32 name, Body* body, s32 flags) {
    SceneOtacon* self = ActorNew(6, 0x2000, sizeof(SceneOtacon), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneOtaconUpdate, (ActorFunc)SceneOtaconEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SceneOtaconInit(self, name, body, flags) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
