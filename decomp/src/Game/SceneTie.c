#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Game/Effects.h"
#include "Game/SceneParts.h"

/* A tie for somebody in a cutscene. The tie moves by itself (HairNew); this actor only owns it. */

typedef struct SceneTie {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    Body* mBody;                    /* 0x34 */
} SceneTie;
CHECK_SIZEOF(SceneTie, 0x38);

static void SceneTieEnd(void* self) {
}

static void SceneTieUpdate(void* self) {
}

static s32 SceneTieInit(SceneTie* self, s32 name, Body* body, s32 flags) {
    self->mName = name;
    self->mBody = body;
    if (flags & kScenePartsFirst) {
        ActorLink(self, HairNew(0xC6FC73, NameHash("dpa_tie"), 13, body, &lbl_7F493220, &gNoAngles, 0, 0, 0x9612A4, 1.2f));
    }
    return 0;
}

void* NewSceneTie(s32 name, Body* body, s32 flags) {
    SceneTie* self = ActorNew(6, 0x2000, sizeof(SceneTie), 0);

    if (self != NULL) {
        ActorSetFuncs(self, SceneTieUpdate, SceneTieEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SceneTieInit(self, name, body, flags) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
