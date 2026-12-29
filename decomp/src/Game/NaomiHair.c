#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Game/Effects.h"
#include "Game/SceneActors.h"

/* For a scene: Naomi's hair ("nao_hair"), which moves by itself. */

typedef struct NaomiHair {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    Body* mBody;                    /* 0x34 */
} NaomiHair;
CHECK_SIZEOF(NaomiHair, 0x38);

void NaomiHairUpdate(NaomiHair* self) {
}

void NaomiHairEnd(NaomiHair* self) {
}

s32 NaomiHairInit(NaomiHair* self, s32 name, Body* body, s32 flags) {
    self->mName = name;
    self->mBody = body;
    if (flags & 1) {
        ActorLink(self, HairNew(0x735376, NameHash("nao_hair"), 8, body, &lbl_7F493220, &gNoAngles, 0, 0, 0x56176A, 1.4f));
    }
    return 0;
}

void* NewNaomiHair(s32 name, Body* body, s32 flags) {
    NaomiHair* self = ActorNew(6, 0x2000, sizeof(NaomiHair), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)NaomiHairUpdate, (ActorFunc)NaomiHairEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (NaomiHairInit(self, name, body, flags) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
