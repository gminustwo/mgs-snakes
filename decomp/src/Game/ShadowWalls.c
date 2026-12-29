#include "Engine/Actor.h"
#include "Game/ShadowWalls.h"
#include "Sdk/MTX.h"

/* Game/ShadowWalls.h */

typedef struct ShadowWallActor {
    Actor mActor;                   /* 0x00 */
    ShadowWall mWall;               /* 0x30 */
    s32 mNumber;                    /* 0x84  in sWalls */
} ShadowWallActor;
CHECK_SIZEOF(ShadowWallActor, 0x88);

static ShadowWall* sWalls[kShadowWalls] = {NULL, NULL, NULL, NULL};             /* those that are shown */
static ShadowWallActor* sActors[kShadowWalls] = {NULL, NULL, NULL, NULL};
static s32 sCount;

static void ShadowWallUpdate(ShadowWallActor* self) {
}

static void ShadowWallEnd(ShadowWallActor* self) {
    s32 i;

    for (i = 0; i < kShadowWalls; i++) {
        if (sActors[i] == self) {
            sActors[i] = NULL;
            sWalls[i] = NULL;
        }
    }
    sCount--;
}

static s32 ShadowWallMessage(ShadowWallActor* self, s32 message, s32 value) {
    ShadowWall* wall = &self->mWall;

    switch (message) {
    case kShadowWallHide:
        sWalls[self->mNumber] = NULL;
        break;
    case kShadowWallShow:
        sWalls[self->mNumber] = wall;
        break;
    case kShadowWallPlace:
        wall->mMatrix = *(Matrix*)value;
        self->mWall.mPlane.mNormal = wall->mMatrix.mRow[2];
        self->mWall.mPlane.mDistance = -PSVECDotProduct(&wall->mMatrix.mRow[3], &wall->mMatrix.mRow[2]);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewShadowWall(const Matrix* at) {
    ShadowWallActor* self = ActorNew(6, kActorNoLowMemory, sizeof(ShadowWallActor), 0);
    s32 i;

    if (self != NULL) {
        self->mWall.mMatrix = *at;
        self->mWall.mPlane.mNormal = self->mWall.mMatrix.mRow[2];
        self->mWall.mPlane.mDistance = -PSVECDotProduct(&self->mWall.mMatrix.mRow[3], &self->mWall.mMatrix.mRow[2]);
        for (i = 0; i < kShadowWalls; i++) {
            if (sActors[i] == NULL) {
                sActors[i] = self;
                self->mNumber = i;
                sWalls[i] = &self->mWall;
                sCount++;
                break;
            }
        }
        ActorSetFuncs(self, (ActorFunc)ShadowWallUpdate, (ActorFunc)ShadowWallEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        ActorSetMessage(self, (ActorMessageFunc)ShadowWallMessage);
    }
    return self;
}

ShadowWall** ShadowWalls(void) {
    return sWalls;
}
