#include "Engine/Actor.h"
#include "Game/Effects.h"

/* Somebody's breath in the cold, in a scene: once when a message says so, or again and again. */

typedef struct SceneBreath {
    Actor mActor;                   /* 0x00 */
    s32 x30_;                       /* 0x30  as it was given; not used here */
    s32 mIsDue;                     /* 0x34 */
    s32 mTime;                      /* 0x38  frames until the next one */
    s32 mWait;                      /* 0x3C  between two of them, 0: only when a message comes */
    Matrix* mPart;                  /* 0x40 */
    Vec4 mOffset;                   /* 0x44 */
} SceneBreath;
CHECK_SIZEOF(SceneBreath, 0x54);

void* fn_7F1C9478(s32 r3, Matrix* part, const f32* offset);

static s32 sPart = 1;               /* 7F47ED60 */

static s32 SceneBreathMessage(SceneBreath* self, s32 message, s32* words) {
    switch (message) {
    case 0:
        self->mIsDue = 1;
        break;
    case 1:
        self->mTime = 0;
        self->mWait = words[1];
        break;
    case 2:
        ActorEnd(self);
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

static void SceneBreathUpdate(SceneBreath* self) {
    if (self->mWait > 0) {
        self->mTime--;
        if (self->mTime < 0) {
            self->mTime = self->mWait;
            self->mIsDue = 1;
        }
    }
    if (self->mIsDue) {
        fn_7F20C798(self->mPart, &self->mOffset, &sPart);
    }
    self->mIsDue = 0;
}

static void SceneBreathEnd(SceneBreath* self) {
}

static s32 SceneBreathInit(SceneBreath* self) {
    self->mIsDue = 0;
    self->mWait = 0;
    return 0;
}

void* fn_7F1C9478(s32 r3, Matrix* part, const f32* offset) {
    SceneBreath* self = ActorNew(6, kActorNoLowMemory, sizeof(SceneBreath), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneBreathUpdate, (ActorFunc)SceneBreathEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->x30_ = r3;
        self->mPart = part;
        self->mOffset = *(Vec4*)offset;
        if (SceneBreathInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneBreathMessage);
    }
    return self;
}
