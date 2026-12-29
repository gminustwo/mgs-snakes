#include "Game/SceneGust.h"
#include "Engine/Actor.h"

typedef struct SceneGust {
    Actor mActor;                   /* 0x00 */
    Matrix mAt;                     /* 0x30 */
    s32 mColor;                     /* 0x70 */
    s32 mFadeColor;                 /* 0x74 */
    f32 mFrames;                    /* 0x78 */
    f32 mDistance;                  /* 0x7C  of the smoke */
    void* mFog;                     /* 0x80 */
    void* mSmoke;                   /* 0x84 */
    u8 x88_[4];
} SceneGust;
CHECK_SIZEOF(SceneGust, 0x8C);

static void SceneGustUpdate(SceneGust* self) {
}

static void SceneGustEnd(SceneGust* self) {
}

static s32 SceneGustMessage(void* data, s32 message, s32 value) {
    SceneGust* self = data;
    s32 frames;

    switch (message) {
    case 0:
        if (self->mFrames < 30.0f) {
            frames = self->mFrames;
        } else {
            frames = 30;
        }
        if (self->mFog != NULL) {
            ActorEndIfAlive(self->mFog);
        }
        self->mFog = NewGustFog(&self->mAt, 60, frames, self->mColor, self->mFadeColor);
        ActorLink(self, self->mFog);
        if (self->mSmoke != NULL) {
            GustSmokeRestart(self->mSmoke, &self->mAt);
        } else {
            self->mSmoke = NewGustSmoke(&self->mAt, 60, self->mFrames, self->mColor, self->mFadeColor, self->mDistance);
            ActorLink(self, self->mSmoke);
        }
        break;
    case 0x8000:
        self->mAt = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneGust(const Matrix* at, s32 color, s32 fadeColor, s32 frames, f32 distance, f32 unused) {
    SceneGust* self = ActorNew(9, kActorNoLowMemory, sizeof(SceneGust), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneGustUpdate, (ActorFunc)SceneGustEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mAt = *at;
        self->mColor = color;
        self->mFadeColor = fadeColor;
        self->mFrames = frames;
        self->mDistance = distance;
        ActorSetMessage(self, SceneGustMessage);
    }
    return self;
}
