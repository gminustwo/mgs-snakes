#include "Engine/Actor.h"
#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Game/CodecPlay.h"
#include "Game/CodecTools.h"
#include "Runtime/String.h"

/* A matrix that sways, to the sides and up and down, and now and then trembles for a moment: what the codec's models hang on (a guess). */

typedef struct SwayPart {
    f32 mAngle;                     /* 0x0 */
    f32 mAway;                      /* 0x4  without the trembling */
    s32 mTime;                      /* 0x8  that it still trembles: 5 a frame */
} SwayPart;

typedef struct CodecSway {
    Actor mActor;                   /* 0x00 */
    Matrix mMatrix;                 /* 0x30 */
    Vec4 mPlace;                    /* 0x70 */
    Vec4 mTurn;                     /* 0x80  a quaternion */
    SwayPart mX, mY;                /* 0x90 */
} CodecSway;
CHECK_SIZEOF(CodecSway, 0xA8);

#define RAND() (rand() >> 16)

/* of an angle that grows by a constant */
#define TREMBLE(angle)                                                                                                 \
    (SinFolded(3.0f * (0.8f * (angle)) + 1.5707964f) * (SinFolded(10.0f * (0.8f * (angle))) + SinFolded(0.8f * (angle))) / 3.0f)

static void SwayMakeMatrix(CodecSway* self) {
    fn_7F113430(&self->mMatrix, &self->mTurn);
    self->mMatrix.mRow[3].x = self->mPlace.x;
    self->mMatrix.mRow[3].y = self->mPlace.y;
    self->mMatrix.mRow[3].z = self->mPlace.z;
}

static void SwayUpdate(CodecSway* self) {
    f32 x, y;

    x = 0.08f + (5.0f * SinFolded(self->mX.mAngle / 6.0f) + SinFolded(self->mX.mAngle / 2.0f) / 100.0f);
    y = 0.08f + (9.0f * SinFolded(self->mY.mAngle / 7.0f) + SinFolded(self->mY.mAngle / 2.0f) / 100.0f);
    self->mX.mAngle += 3.0f * 3.1415927f / 180.0f;
    self->mY.mAngle += 3.0f * 3.1415927f / 180.0f;
    self->mPlace.x = x;
    self->mPlace.y = y;
    if (self->mX.mTime <= 0 && (RAND() & 0x3F) == 0) {
        self->mX.mTime = RAND() % 20 + 100;
    }
    if (self->mY.mTime <= 0 && (RAND() & 0x3F) == 0) {
        self->mY.mTime = RAND() % 20 + 50;
    }
    if (self->mX.mTime > 0) {
        self->mPlace.x += 4.0f * TREMBLE(self->mX.mAngle);
        self->mX.mTime -= 5;
    }
    if (self->mY.mTime > 0) {
        self->mPlace.y += 2.5f * TREMBLE(self->mY.mAngle);
        self->mY.mTime -= 5;
    }
    self->mX.mAway = x;
    self->mY.mAway = y;
    SwayMakeMatrix(self);
}

static void SwayEnd(CodecSway* self) {
}

static s32 SwayInit(CodecSway* self) {
    self->mX.mAngle = 3.1415927f * (RAND() % 100 / 50.0f);
    self->mY.mAngle = 3.1415927f * (RAND() % 100 / 50.0f);
    self->mX.mTime = 0;
    self->mY.mTime = 0;
    return 0;
}

CodecSway* NewCodecSway(void) {
    CodecSway* self = CodecActorNew(1, sizeof(CodecSway), 0xF0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)SwayUpdate, (ActorFunc)SwayEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (SwayInit(self) != 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}
