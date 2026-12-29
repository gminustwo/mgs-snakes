#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/NameHash.h"
#include "Game/ClothStrip.h"
#include "Game/Control.h"
#include "Game/Effects.h"

/* The bandana as an item: its two ends are strips of cloth that hang from Snake's head. */

enum { kStrips = 2, kHead = 12 };

typedef struct Bandana {
    Actor mActor;                   /* 0x00 */
    Vec4 mPlaces[kStrips];          /* 0x30  where they begin; w isn't set */
    void* mStrips[kStrips];         /* 0x50 */
} Bandana;
CHECK_SIZEOF(Bandana, 0x58);

void SnakeSendMessage(s32 to, s32* words, s32 count);        /* MessageSend */

static void BandanaTell(s32 what) {
    s32 words[2];

    words[0] = 0;
    words[1] = what;
    SnakeSendMessage(NameHash("sna_mugen_bdn1"), words, 2);
    SnakeSendMessage(NameHash("sna_mugen_bdn2"), words, 2);
}

static void BandanaUpdate(Bandana* self) {
    BandanaTell(0);
}

static void BandanaEnd(Bandana* self) {
    BandanaTell(1);
}

static s32 BandanaItem(Bandana* self) {
    self->mPlaces[0].x = 0.0f;
    self->mPlaces[0].y = 60.0f;
    self->mPlaces[0].z = -90.0f;
    self->mPlaces[1].x = 0.0f;
    self->mPlaces[1].y = 50.0f;
    self->mPlaces[1].z = -90.0f;
    self->mStrips[0] = NewClothStrip(NameHash("sna_mugen_bdn1"), 1, SnakeActorPtr, kHead, &self->mPlaces[0], NULL, 1, 0, 0, 0, 1.0f);
    if (self->mStrips[0] == NULL) {
        return -1;
    }
    ActorLink(self, self->mStrips[0]);
    self->mStrips[1] = NewClothStrip(NameHash("sna_mugen_bdn2"), 1, SnakeActorPtr, kHead, &self->mPlaces[1], NULL, 1, 0, 0, 0, 1.0f);
    if (self->mStrips[1] == NULL) {
        return -1;
    }
    ActorLink(self, self->mStrips[1]);
    gState->x15b8_[3] |= 0x120;
    return 0;
}

void* NewBandana(void) {
    Bandana* self = ActorNew(5, 0x2000, sizeof(Bandana), 0x20);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)BandanaUpdate, (ActorFunc)BandanaEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (BandanaItem(self) < 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}
