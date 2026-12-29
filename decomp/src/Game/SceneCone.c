#include "Engine/Actor.h"
#include "Engine/Math.h"
#include "Game/EffectMath.h"
#include "Game/ScenePuffs.h"

/* Game/ConePuffs.c with its usual numbers: an effect of the cutscenes. */

typedef struct SceneCone {
    Actor mActor;                   /* 0x00 */
    Matrix mAt;                     /* 0x30 */
    s16 x70_;                       /* 0x70  -1 */
    s16 mCount;                     /* 0x72 */
    s32 mColor;                     /* 0x74 */
    Vec4 mPlace;                    /* 0x78 */
    Vec4 mPlaceBefore;              /* 0x88 */
    u8 x98_[8];
    void* mPuffs;                   /* 0xA0 */
    u8 mIsOn;                       /* 0xA4 */
} SceneCone;
CHECK_SIZEOF(SceneCone, 0xA8);

/* how clearly a puff is seen in the course of its life */
static f32 sFade[21] = {0.5f, 0.75f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.9f, 0.9f, 0.8f, 0.7f, 0.6f,
                        0.5f, 0.4f, 0.3f, 0.2f, 0.1f, 0.1f, 0.1f, 0.1f, 0.0f};

static void SceneConeUpdate(SceneCone* self) {
}

static void SceneConeEnd(SceneCone* self) {
    if (self->mPuffs != NULL) {
        ActorEnd(self->mPuffs);
    }
}

static s32 SceneConeInit(SceneCone* self) {
    self->mPuffs = NewConePuffs(&self->mAt, self->mCount, 4, self->mColor, 0x8F8F8F, 0x9695E3, 0);
    if (self->mPuffs == NULL) {
        return -1;
    }
    return 0;
}

static s32 SceneConeMessage(SceneCone* self, s32 message, s32 value) {
    s32* words = (s32*)value;
    s32 out[21];

    switch (message) {
    case 0:
        out[0] = words[0];
        out[1] = words[1] < 16 ? 16 : words[1];
        out[2] = 2;
        out[3] = 360;
        out[4] = words[3];
        out[5] = words[3];
        out[6] = 300;
        out[7] = 600;
        out[8] = 0;
        out[9] = 180;
        out[10] = 0;
        out[11] = 0;
        out[12] = 0;
        out[13] = 60;
        out[14] = 750;
        out[15] = 50.0f * words[2];
        out[16] = 100.0f * words[2];
        out[17] = 300;
        out[18] = 600;
        out[19] = 2000;
        out[20] = (s32)sFade;
        self->mIsOn = 1;
        ActorSend(self->mPuffs, 0, (s32)out);
        break;
    case 1:
        self->mIsOn = 0;
        ActorSend(self->mPuffs, 1, value);
        break;
    case 2:
        ActorSend(self->mPuffs, 2, value);
        break;
    case 0x8000:
        self->mAt = *(Matrix*)value;
        self->mPlaceBefore = self->mPlace;
        self->mPlace = self->mAt.mRow[3];
        if ((s32)EffectDistance(&self->mPlaceBefore, &self->mPlace) < 1000.0f) {
            Vec4 down;

            down.x = 0.0f;
            down.y = -1.0f;
            down.z = 0.0f;
            down.w = 1.0f;
            self->mAt.mRow[2] = down;
        }
        ActorSend(self->mPuffs, 0x8000, (s32)&self->mAt);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneCone(Matrix* at, s32 count, s32 color) {
    SceneCone* self = ActorNew(9, kActorNoLowMemory, sizeof(SceneCone), 0);

    if (self != NULL) {
        self->x70_ = -1;
        self->mCount = count;
        self->mAt = *at;
        self->mColor = color;
        self->mIsOn = 0;
        self->mPlace = lbl_7F493220;
        self->mPlaceBefore = lbl_7F493220;
        ActorSetFuncs(self, (ActorFunc)SceneConeUpdate, (ActorFunc)SceneConeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SceneConeInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneConeMessage);
    }
    return self;
}
