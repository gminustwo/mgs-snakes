#include "Engine/Actor.h"
#include "Engine/Transform.h"
#include "Game/CloudImpact.h"
#include "Game/SceneColor.h"
#include "Game/SceneImpact.h"

/* The cutscenes' actor that makes impacts (Game/CloudImpact.c). */

/* 4096 is a full turn, but these make it 4095 */
#define DEGREES(x) (11.375f * (x))

enum { kMostPuffs = 32 };

typedef struct SceneImpact {
    Actor mActor;                   /* 0x00 */
    Matrix mMatrix;                 /* 0x30  the impact's: z is y of the one given */
    s32 x70_;                       /* 0x70  0 */
    u32 mFlashColor;                /* 0x74 */
    u32 mMarkColor;                 /* 0x78 */
    u32 mSmokeColor;                /* 0x7C */
    u32 mFireColor;                 /* 0x80 */
    f32 mTime;                      /* 0x84 */
    s32 mKind;                      /* 0x88 */
    f32 mFlashSize;                 /* 0x8C */
    f32 mMarkSize;                  /* 0x90 */
    f32 mSmokeSize;                 /* 0x94 */
    f32 mFireSize;                  /* 0x98 */
    s32 mFlashCount;                /* 0x9C */
    s32 mSmokeCount;                /* 0xA0 */
    s32 mFireCount;                 /* 0xA4 */
    s32 mIsAsLong;                  /* 0xA8 */
} SceneImpact;
CHECK_SIZEOF(SceneImpact, 0xAC);

#define SET_MATRIX(at)                      \
    {                                       \
        Angles turn;                        \
                                            \
        self->mMatrix = *(at);              \
        TransformSet(&self->mMatrix);       \
        turn.y = turn.z = turn.x = 0;       \
        turn.x += DEGREES(90.0f);           \
        TransformTurnYXZ(&turn);            \
        TransformGet2(&self->mMatrix);      \
    }

#define SET_COUNT(count)                    \
    count = words[1];                       \
    if (count < 0) {                        \
        count = 0;                          \
    } else if (count > kMostPuffs) {        \
        count = kMostPuffs;                 \
    }

static void SceneImpactUpdate(SceneImpact* self) {
    self->x70_ = 0;
}

static void SceneImpactEnd(SceneImpact* self) {
    self->x70_ = 0;
}

static void SceneImpactSetUp(SceneImpact* self, Matrix* at) {
    SET_MATRIX(at)
    self->x70_ = 0;
    SCENE_COLOR_SET(self->mFlashColor, 128, 128, 128, 128);
    SCENE_COLOR_SET(self->mMarkColor, 255, 255, 255, 255);
    SCENE_COLOR_SET(self->mSmokeColor, 64, 64, 64, 128);
    SCENE_COLOR_SET(self->mFireColor, 128, 128, 128, 128);
    self->mTime = 300.0f;
    self->mKind = 0;
    self->mFlashSize = 0.5f;
    self->mMarkSize = 0.5f;
    self->mSmokeSize = 0.5f;
    self->mFireSize = 0.5f;
    self->mFlashCount = 12;
    self->mSmokeCount = 24;
    self->mFireCount = 24;
    self->mIsAsLong = 0;
}

static s32 SceneImpactInit(SceneImpact* self, Matrix* at) {
    SceneImpactSetUp(self, at);
    return 0;
}

static s32 SceneImpactMessage(SceneImpact* self, s32 message, s32* words) {
    switch (message) {
    case 0x8000:
        SET_MATRIX((Matrix*)words)
        break;
    case 0: {
        void* impact = NewCloudImpact(&self->mMatrix, self->mFlashColor, self->mMarkColor, self->mSmokeColor, self->mFireColor, self->mKind,
            self->mTime, self->mFlashSize, self->mMarkSize, self->mSmokeSize, self->mFireSize, self->mFlashCount, self->mSmokeCount,
            self->mFireCount, self->mIsAsLong);

        ActorLink(self, impact);
        break;
    }
    case 1:
        SCENE_COLOR_READ(self->mFlashColor, words)
        break;
    case 2:
        SCENE_COLOR_READ(self->mMarkColor, words)
        break;
    case 3:
        SCENE_COLOR_READ(self->mSmokeColor, words)
        break;
    case 4:
        SCENE_COLOR_READ(self->mFireColor, words)
        break;
    case 5:
        self->mFlashSize = 0.5f * ((f32)words[1] / 100.0f);
        self->mMarkSize = 0.5f * ((f32)words[2] / 100.0f);
        self->mSmokeSize = 0.5f * ((f32)words[3] / 100.0f);
        self->mFireSize = 0.5f * ((f32)words[4] / 100.0f);
        break;
    case 6:
        ActorSendToChildren(self, 0, (s32)words);
        break;
    case 7:
        SET_COUNT(self->mFlashCount)
        break;
    case 8:
        SET_COUNT(self->mSmokeCount)
        break;
    case 9:
        SET_COUNT(self->mFireCount)
        break;
    case 10:
        self->mIsAsLong = words[1];
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewSceneImpact(Matrix* at) {
    SceneImpact* self;

    if (at == NULL) {
        return NULL;
    }
    self = ActorNew(8, kActorNoLowMemory, sizeof(SceneImpact), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneImpactUpdate, (ActorFunc)SceneImpactEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SceneImpactInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneImpactMessage);
    }
    return self;
}
