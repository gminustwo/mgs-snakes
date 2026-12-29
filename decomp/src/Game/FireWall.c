#include "Engine/Actor.h"
#include "Engine/Transform.h"
#include "Game/FireWall.h"

/* A wall of fire: two rows of ten flames (Game/FireSpout.c), one 1 m behind the other, and four smokes (Game/SmokeSpout.c). All their puffs
   are told about a place 3 m behind the matrix every frame. */

enum { kRows = 2, kFires = 10, kSmokes = 4 };

typedef struct FireWall {
    Actor mActor;                   /* 0x00 */
    Matrix mMatrix;                 /* 0x30 */
    u8 x70_[4];
    Vec4 mGoal;                     /* 0x74 */
    s32 x84_;                       /* 0x84  0 */
    void* mFires;                   /* 0x88  an ActorGroup */
    void* mSmokes;                  /* 0x8C */
} FireWall;
CHECK_SIZEOF(FireWall, 0x90);

static void FireWallUpdate(FireWall* self) {
    s32 words[5];                   /* the last one is never set */

    self->x84_ = 0;
    words[0] = 0;
    words[1] = self->mGoal.x;
    words[2] = self->mGoal.y;
    words[3] = self->mGoal.z;
    if (self->mFires != NULL) {
        ActorSendToChildren(self->mFires, kSpoutGoal, (s32)words);
    }
    if (self->mSmokes != NULL) {
        ActorSendToChildren(self->mSmokes, kSpoutGoal, (s32)words);
    }
}

static void FireWallEnd(FireWall* self) {
    self->x84_ = 0;
}

static void FireWallInit(FireWall* self, Matrix* at) {
    Matrix matrix;

    self->mMatrix = *at;
    self->mFires = NULL;
    self->mSmokes = NULL;
    matrix = self->mMatrix;
    self->mFires = NewActorGroup(&matrix);
    ActorLink(self, self->mFires);
    self->mSmokes = NewActorGroup(&matrix);
    ActorLink(self, self->mSmokes);
}

static void FireWallMake(FireWall* self) {
    Matrix matrix;
    Vec4 at;                        /* its w is never set */
    s32 words[2];
    s32 i, k;
    void* spout;

    at.x = 0.0f;
    at.y = 0.0f;
    at.z = -3000.0f;
    TransformSet(&self->mMatrix);
    TransformDirections(&at, &at, 1);
    self->mGoal.x = self->mMatrix.mRow[3].x + at.x;
    self->mGoal.y = self->mMatrix.mRow[3].y + at.y;
    self->mGoal.z = self->mMatrix.mRow[3].z + at.z;
    words[0] = 0;
    if (self->mFires != NULL) {
        for (i = 0; i < kRows; i++) {
            for (k = 0; k < kFires; k++) {
                matrix = self->mMatrix;
                at.x = 350.0f * k + -1750.0f;
                at.y = 0.0f;
                at.z = 1000.0f * i + -500.0f;
                TransformSet(&matrix);
                TransformDirections(&at, &at, 1);
                matrix.mRow[3].x = at.x + self->mMatrix.mRow[3].x;
                matrix.mRow[3].y = at.y + self->mMatrix.mRow[3].y;
                matrix.mRow[3].z = at.z + self->mMatrix.mRow[3].z;
                spout = NewFireSpout(&matrix);
                ActorLink(self->mFires, spout);
                words[1] = 300;
                ActorSend(spout, kSpoutSize, (s32)words);
                words[1] = 200;
                ActorSend(spout, kSpoutSpeed, (s32)words);
                words[1] = 200;
                ActorSend(spout, kSpoutFrames, (s32)words);
            }
        }
    }
    if (self->mSmokes != NULL) {
        for (i = 0; i < kSmokes; i++) {
            matrix = self->mMatrix;
            at.x = 750.0f * i + -1500.0f;
            at.y = 0.0f;
            at.z = 0.0f;
            TransformSet(&matrix);
            TransformDirections(&at, &at, 1);
            matrix.mRow[3].x = at.x + self->mMatrix.mRow[3].x;
            matrix.mRow[3].y = at.y + self->mMatrix.mRow[3].y;
            matrix.mRow[3].z = at.z + self->mMatrix.mRow[3].z;
            spout = NewSmokeSpout(&matrix);
            ActorLink(self->mSmokes, spout);
            words[1] = 300;
            ActorSend(spout, kSpoutSize, (s32)words);
            words[1] = 200;
            ActorSend(spout, kSpoutSpeed, (s32)words);
            words[1] = 200;
            ActorSend(spout, kSpoutFrames, (s32)words);
        }
    }
}

/* To the children of both groups. */
#define TELL_ALL(message)                                            \
    if (self->mFires != NULL) {                                      \
        ActorSendToChildren(self->mFires, message, (s32)nothing);    \
    }                                                                \
    if (self->mSmokes != NULL) {                                     \
        ActorSendToChildren(self->mSmokes, message, (s32)nothing);   \
    }

static s32 FireWallMessage(FireWall* self, s32 message, s32* words) {
    s32 nothing[16];                /* never set */

    switch (message) {
    case 0x8000:
        self->mMatrix = *(Matrix*)words;
        break;
    case 0:
        FireWallMake(self);
        break;
    case 1:
        TELL_ALL(kSpoutOn)
        break;
    case 2:
        TELL_ALL(kSpoutOff)
        break;
    case 3:
        TELL_ALL(kSpoutHold)
        break;
    case 4:
        TELL_ALL(kSpoutLetGo)
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewFireWall(Matrix* at) {
    FireWall* self;

    if (at == NULL) {
        return NULL;
    }
    self = ActorNew(8, kActorNoLowMemory, sizeof(FireWall), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FireWallUpdate, (ActorFunc)FireWallEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        FireWallInit(self, at);
        ActorSetMessage(self, (ActorMessageFunc)FireWallMessage);
    }
    return self;
}
