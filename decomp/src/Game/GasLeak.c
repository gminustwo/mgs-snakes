#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Game/Effects.h"
#include "Game/SceneActors.h"
#include "Game/SceneFx.h"

/* For a scene: gas that hisses out of a hole. A message starts it; then there is a new jet every few frames. */

typedef struct GasLeak {
    Actor mActor;                   /* 0x00 */
    s32 x30_;                       /* 0x30 */
    Matrix mMatrix;                 /* 0x34 */
    u8 x74_[0x10];
    f32 mSize, mStrength;           /* 0x84  for NewBombGas */
    f32 mJet;                       /* 0x8C  how strong a jet is */
    s32 mPeriod;                    /* 0x90 */
    s32 mCount;                     /* 0x94 */
    s32 mLeft;                      /* 0x98 */
} GasLeak;
CHECK_SIZEOF(GasLeak, 0x9C);

void GasLeakUpdate(GasLeak* self) {
    Vec4 way = {0.0f, 0.0f, 1.0f, 0.0f};

    if (self->mLeft > 0) {
        self->mLeft--;
        self->mCount++;
        if (self->mCount >= self->mPeriod) {
            MatrixApply(&self->mMatrix, &way, &way);
            NewLineBurst(&self->mMatrix.mRow[3], &way, 96, 96, 50.0f * self->mJet);
            self->mCount = 0;
        }
    }
}

void GasLeakEnd(GasLeak* self) {
}

s32 GasLeakInit(GasLeak* self) {
    self->mPeriod = 0;
    self->mCount = 0;
    return 0;
}

s32 GasLeakMessage(GasLeak* self, s32 message, s32* words) {
    Vec4 way = {0.0f, 0.0f, 1.0f, 0.0f};
    Vec4 color = {255.0f, 128.0f, 128.0f, 80.0f};

    switch (message) {
    case 0:
        self->mPeriod = words[4];
        self->mCount = 0;
        self->mLeft = words[6] / 10;
        MatrixApply(&self->mMatrix, &way, &way);
        NewLineBurst(&self->mMatrix.mRow[3], &way, 96, 96, 50.0f * self->mJet);
        fn_7F1A5ECC(&self->mMatrix, color);
        NewBombGas(self->mMatrix, words[6] / 10, words[5], words[1], words[2], words[3], self->mSize, self->mStrength);
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)words;
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewGasLeak(const Matrix* at, f32 size, f32 strength, f32 jet) {
    GasLeak* self = ActorNew(8, 0x2000, sizeof(GasLeak), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GasLeakUpdate, (ActorFunc)GasLeakEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        ((PlacedActor*)self)->mMatrix = *at;
        self->mMatrix = *at;
        self->mSize = size;
        self->mStrength = strength;
        self->mJet = jet;
        self->mPeriod = 0;
        if (GasLeakInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)GasLeakMessage);
    }
    return self;
}
