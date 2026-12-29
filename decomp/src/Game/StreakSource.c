#include "Engine/Matrix.h"
#include "Game/SceneActors.h"
#include "Game/SceneFx.h"
#include "Game/StreakBurst.h"
#include "Game/StreakSource.h"

typedef struct StreakSource {
    Actor mActor;                   /* 0x00 */
    s32 x30_;                       /* 0x30  the matrix is copied here first, and then over itself to its place */
    Matrix mMatrix;                 /* 0x34 */
} StreakSource;
CHECK_SIZEOF(StreakSource, 0x74);


static void StreakSourceUpdate(StreakSource* self) {
}

static void StreakSourceEnd(StreakSource* self) {
}

static s32 StreakSourceInit(StreakSource* self) {
    return 0;
}

/* 0: a burst along its y; with gas and a gust if the word after the number isn't 0. 0x8000 moves it. */
static s32 StreakSourceMessage(void* p, s32 message, s32 value) {
    StreakSource* self = p;
    Vec4 way = {0.0f, 1.0f, 0.0f, 0.0f};

    switch (message) {
    case 0:
        if (((s32*)value)[1] != 0) {
            MatrixApply(&self->mMatrix, &way, &way);
            NewLineBurst(&self->mMatrix.mRow[3], &way, 0x80, 0x80, 200.0f);
            NewBombGas(self->mMatrix, 0, 5, 255, 255, 3, 0.9f, 0.5f);
        }
        NewStreakBurst(&self->mMatrix);
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewStreakSource(const Matrix* at) {
    StreakSource* self = ActorNew(8, 0x2000, sizeof(StreakSource), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)StreakSourceUpdate, (ActorFunc)StreakSourceEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        *(Matrix*)&self->x30_ = *at;
        self->mMatrix = *at;
        if (StreakSourceInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, StreakSourceMessage);
    }
    return self;
}
