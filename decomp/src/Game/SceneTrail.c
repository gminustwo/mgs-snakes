#include "Engine/Actor.h"
#include "Engine/Math.h"
#include "Game/FlareJet.h"
#include "Game/ScenePuffs.h"

/* An effect of the cutscenes made of two others: puffs that stay behind on a matrix' way (Game/DriftTrail.c) and those of Game/FlareJet.c. */

typedef struct SceneTrail {
    Actor mActor;                   /* 0x00 */
    Matrix mAt;                     /* 0x30 */
    s16 x70_;                       /* 0x70  -1 */
    s16 mCount;                     /* 0x72 */
    s32 mColor;                     /* 0x74 */
    Vec4 mPlace;                    /* 0x78 */
    Vec4 mPlaceBefore;              /* 0x88 */
    void* mTrail;                   /* 0x98 */
    u8 x9c_[8];
    void* mFlare;                   /* 0xA4 */
    s8 mFlareState;                 /* 0xA8 */
    u8 mIsOff;                      /* 0xA9  only set to 0 */
} SceneTrail;
CHECK_SIZEOF(SceneTrail, 0xAC);

static void SceneTrailUpdate(SceneTrail* self) {
}

static void SceneTrailEnd(SceneTrail* self) {
    if (self->mFlare != NULL) {
        ActorEnd(self->mFlare);
    }
    if (self->mTrail != NULL) {
        ActorSend(self->mTrail, 3, 0);
    }
}

static s32 SceneTrailInit(SceneTrail* self) {
    s32 color = self->mColor;
    s32 r = 255 - (color & 0xFF);
    s32 g = 255 - (color >> 8 & 0xFF);
    s32 b = 255 - (color >> 16 & 0xFF);

    self->mTrail = NewDriftTrail(&self->mAt, self->mCount, color, r | (b << 16 | g << 8), 0x98909E, 0);
    self->mFlareState = 0;
    self->mFlare = NewFlareJet(&self->mAt, &self->mFlareState, 0x7F5F94FB, 0x7F4D6DA0);
    if (self->mTrail == NULL) {
        return -1;
    }
    return 0;
}

static s32 SceneTrailMessage(SceneTrail* self, s32 message, void* value) {
    switch (message) {
    case 0:
        ActorSend(self->mFlare, 0, (s32)value);
        ActorSend(self->mTrail, 0, (s32)value);
        break;
    case 1:
        self->mIsOff = 0;
        ActorSend(self->mFlare, 1, (s32)value);
        ActorSend(self->mTrail, 1, (s32)value);
        break;
    case 2:
        ActorSend(self->mFlare, 2, (s32)value);
        ActorSend(self->mTrail, 2, (s32)value);
        break;
    case 0x8000:
        self->mAt = *(Matrix*)value;
        self->mPlaceBefore = self->mPlace;
        self->mPlace = self->mAt.mRow[3];
        ActorSend(self->mTrail, 0x8000, (s32)&self->mAt);
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)value);
    }
    return 0;
}

void* NewSceneTrail(Matrix* at, s32 count, s32 color) {
    SceneTrail* self = ActorNew(9, kActorNoLowMemory, sizeof(SceneTrail), 0);

    if (self != NULL) {
        self->x70_ = -1;
        self->mCount = count;
        self->mAt = *at;
        self->mColor = color;
        self->mIsOff = 0;
        self->mPlace = lbl_7F493220;
        self->mPlaceBefore = lbl_7F493220;
        ActorSetFuncs(self, (ActorFunc)SceneTrailUpdate, (ActorFunc)SceneTrailEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SceneTrailInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneTrailMessage);
    }
    return self;
}
