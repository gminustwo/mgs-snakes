#include "Engine/Actor.h"
#include "Game/FlashAndSmoke.h"
#include "Game/SceneColor.h"
#include "Game/SmokeWisps.h"
#include "Game/StarFlash.h"

/* Game/SceneEffects.c makes it for a cutscene. */

typedef struct FlashAndSmoke {
    Actor mActor;                   /* 0x00 */
    Matrix mAt;                     /* 0x30 */
    Vec4 x70_;                      /* 0x70  0, not read here */
    s32 mCount;                     /* 0x80  always 0 */
    u32 mFlashColor;                /* 0x84 */
    u32 mSmokeColor;                /* 0x88 */
} FlashAndSmoke;
CHECK_SIZEOF(FlashAndSmoke, 0x8C);

static void FlashAndSmokeUpdate(FlashAndSmoke* self) {
    if (self->mCount < 0) {
        self->mCount = 0;
    }
}

static void FlashAndSmokeEnd(FlashAndSmoke* self) {
    self->mCount = 0;
}

static void FlashAndSmokeInit(FlashAndSmoke* self, const Matrix* at) {
    self->mAt = *at;
    self->x70_.x = 0.0f;
    self->x70_.y = 0.0f;
    self->x70_.z = 0.0f;
    self->mCount = 0;
    SCENE_COLOR_SET(self->mFlashColor, 0x80, 0x80, 0x80, 0x20);
    SCENE_COLOR_SET(self->mSmokeColor, 0x80, 0x80, 0x80, 0x10);
}

static s32 FlashAndSmokeBegin(FlashAndSmoke* self, const Matrix* at) {
    FlashAndSmokeInit(self, at);
    return 0;
}

static s32 FlashAndSmokeMessage(FlashAndSmoke* self, s32 message, s32* words) {
    void* flash;
    s32 r, g, b, a;

    switch (message) {
    case 0x8000:
        self->mAt = *(Matrix*)words;
        break;
    case 0:
        flash = NewStarFlash(&self->mAt, self->mFlashColor, 1.0f);
        ActorLink(self, flash);
        ActorLink(self, NewSmokeWisps(&self->mAt, self->mSmokeColor, 1.0f));
        break;
    case 1:
        r = words[1];
        g = words[2];
        b = words[3];
        a = words[4];
        SCENE_COLOR_CLAMP(r)
        SCENE_COLOR_CLAMP(g)
        SCENE_COLOR_CLAMP(b)
        SCENE_COLOR_CLAMP(a)
        SCENE_COLOR_SET(self->mFlashColor, r, g, b, a);
        break;
    case 2:
        r = words[1];
        g = words[2];
        b = words[3];
        a = words[4];
        SCENE_COLOR_CLAMP(r)
        SCENE_COLOR_CLAMP(g)
        SCENE_COLOR_CLAMP(b)
        SCENE_COLOR_CLAMP(a)
        SCENE_COLOR_SET(self->mSmokeColor, r, g, b, a);
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewFlashAndSmoke(const Matrix* at) {
    FlashAndSmoke* self;

    if (at == NULL) {
        return NULL;
    }
    self = ActorNew(8, kActorNoLowMemory, sizeof(FlashAndSmoke), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FlashAndSmokeUpdate, (ActorFunc)FlashAndSmokeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (FlashAndSmokeBegin(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)FlashAndSmokeMessage);
    }
    return self;
}
