#include "Engine/Actor.h"
#include "Game/ClothMemory.h"

/* An actor for scripts that does nothing until its end, when it ends nine others that nobody gave it: what is left of an older cloth
   (a guess, from the memory it frees). */

typedef struct IdleCloth {
    Actor mActor;                   /* 0x00000 */
    u8 x30_[0x2A08];
    Actor* mParts[9];               /* 0x02A38 */
    u8 x2a5c_[0x1906C];
} IdleCloth;
CHECK_SIZEOF(IdleCloth, 0x1BAC8);

static void IdleClothDraw(IdleCloth* self) {
}

static void IdleClothUpdate(IdleCloth* self) {
    IdleClothDraw(self);
}

static void IdleClothEnd(IdleCloth* self) {
    if (self->mParts[3] != NULL) {
        ActorEnd(self->mParts[3]);
    }
    if (self->mParts[4] != NULL) {
        ActorEnd(self->mParts[4]);
    }
    if (self->mParts[5] != NULL) {
        ActorEnd(self->mParts[4]);      /* the one before again: the game's mistake */
    }
    if (self->mParts[0] != NULL) {
        ActorEnd(self->mParts[0]);
    }
    if (self->mParts[1] != NULL) {
        ActorEnd(self->mParts[1]);
    }
    if (self->mParts[2] != NULL) {
        ActorEnd(self->mParts[2]);
    }
    if (self->mParts[6] != NULL) {
        ActorEnd(self->mParts[6]);
    }
    if (self->mParts[7] != NULL) {
        ActorEnd(self->mParts[7]);
    }
    if (self->mParts[8] != NULL) {
        ActorEnd(self->mParts[8]);
    }
    ClothDeletePrim();
    ClothFreeMemory();
}

void* NewIdleCloth(void) {
    IdleCloth* self = ActorNew(4, 0x2000, sizeof(IdleCloth), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)IdleClothUpdate, (ActorFunc)IdleClothEnd);
    }
    return self;
}
