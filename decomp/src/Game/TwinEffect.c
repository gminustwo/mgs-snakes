#include "Game/TwinEffect.h"
#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Game/SpreadEffects.h"
#include "Game/SpriteFountain.h"

/* Rays of light and puffs at one place, for the cutscenes. */

typedef struct TwinEffect {
    Actor mActor;                   /* 0x00 */
    Matrix mMatrix;                 /* 0x30 */
    s16 x70_;                       /* 0x70  -1, never read here */
    s16 mCount;                     /* 0x72 */
    u32 mColor;                     /* 0x74  0xAABBGGRR */
    s32 mRed, mGreen, mBlue;        /* 0x78  the same, paler */
    s32 mAlpha;                     /* 0x84 */
    void* mRays;                    /* 0x88 */
    void* mPuffs;                   /* 0x8C */
} TwinEffect;
CHECK_SIZEOF(TwinEffect, 0x90);

static s32 sPuffSpeed = 60;
static f32 sPuffAlphas[21] = {
    0.2f, 0.4f, 0.6f, 0.8f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
    0.9f, 0.8f, 0.7f, 0.6f, 0.5f, 0.4f, 0.3f, 0.2f, 0.1f, 0.0f
};
static f32 sPuffSpeeds[21] = {
    1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
    1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f
};

static void TwinEffectUpdate(TwinEffect* self) {
}

static void TwinEffectEnd(TwinEffect* self) {
    if (self->mRays != NULL) {
        ActorEnd(self->mRays);
    }
    if (self->mPuffs != NULL) {
        ActorEnd(self->mPuffs);
    }
}

static s32 TwinEffectInit(TwinEffect* self) {
    self->mRays = NewLightRays(&self->mMatrix, self->mCount * 4,
        (self->mAlpha & 0xFF) << 24 | (self->mBlue & 0xFF) << 16 | (self->mGreen & 0xFF) << 8 | (self->mRed & 0xFF), 0x23D5C6, 2);
    self->mPuffs = NewSpriteFountain(&self->mMatrix, self->mCount, 16,
        ((s32)(self->mColor >> 24) / 4 & 0xFF) << 24 | (self->mBlue & 0xFF) << 16 | (self->mGreen & 0xFF) << 8 | (self->mRed & 0xFF),
        -1, 0x33D5C6, 2);
    if (self->mRays == NULL || self->mPuffs == NULL) {
        return -1;
    }
    return 0;
}

static s32 TwinEffectMessage(TwinEffect* self, s32 message, s32* words) {
    s32 out[24];

    switch (message) {
    case 0:
        out[0] = words[0];
        out[1] = words[2];
        out[2] = words[1] * 6;
        out[3] = words[3];
        out[4] = 20;
        out[5] = 100.0f * sPuffSpeed;
        out[6] = 0;
        out[7] = 90;
        out[8] = 0;
        out[9] = 360;
        out[10] = 10;
        out[11] = 40;
        out[12] = 8000;
        out[13] = 500;
        ActorSend(self->mRays, 0, (s32)out);
        out[0] = words[0];
        out[1] = words[1];
        out[2] = 10;
        out[3] = 360;
        out[4] = words[3];
        out[5] = words[3];
        out[6] = 3000;
        out[7] = 6000;
        out[8] = 0;
        out[9] = 90;
        out[10] = 0;
        out[11] = 360;
        out[12] = 5;
        out[13] = 30;
        out[14] = 3000;
        out[15] = words[2];
        out[16] = 125.0f * words[2];
        out[17] = 125;
        out[18] = 125;
        out[19] = -15000;
        out[20] = (s32)sPuffAlphas;
        out[21] = (s32)sPuffSpeeds;
        ActorSend(self->mPuffs, 0, (s32)out);
        break;
    case 1:
        ActorSend(self->mRays, 1, (s32)words);
        ActorSend(self->mPuffs, 1, (s32)words);
        break;
    case 0x8000:
        ActorSend(self->mRays, 0x8000, (s32)words);
        ActorSend(self->mPuffs, 0x8000, (s32)words);
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewTwinEffect(const Matrix* at, s32 count, u32 color) {
    TwinEffect* self;
    f32 more, most;

    if (gState->mFlags & 8) {
        return NULL;
    }
    self = ActorNew(9, kActorNoLowMemory, sizeof(TwinEffect), 0);
    if (self != NULL) {
        self->x70_ = -1;
        self->mCount = count;
        self->mMatrix = *at;
        self->mColor = color;
        self->mRed = self->mColor & 0xFF;
        most = self->mRed;
        self->mGreen = (self->mColor >> 8) & 0xFF;
        if (most <= (f32)self->mGreen) {
            most = self->mGreen;
        }
        self->mBlue = (self->mColor >> 16) & 0xFF;
        if (most <= (f32)self->mBlue) {
            most = self->mBlue;
        }
        self->mAlpha = self->mColor >> 24;
        more = 0.3f * most;
        self->mRed = more + (most - (f32)self->mRed);
        self->mGreen = more + (most - (f32)self->mGreen);
        self->mBlue = more + (most - (f32)self->mBlue);
        if ((f32)self->mRed > 255.0f) {
            self->mRed = 255;
        }
        if ((f32)self->mGreen > 255.0f) {
            self->mGreen = 255;
        }
        if ((f32)self->mBlue > 255.0f) {
            self->mBlue = 255;
        }
        ActorSetFuncs(self, (ActorFunc)TwinEffectUpdate, (ActorFunc)TwinEffectEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (TwinEffectInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)TwinEffectMessage);
    }
    return self;
}
