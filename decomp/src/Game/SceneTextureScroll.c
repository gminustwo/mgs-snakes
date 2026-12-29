#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Game/Body.h"
#include "Game/SceneThings.h"
#include "Game/Tank.h"
#include "Runtime/String.h"

/* The pictures on a body move all the time. For that its parts get texture coordinates of their own, which others with the same model
   don't share. */

typedef struct TextureScroll {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    Body* mBody;                    /* 0x34 */
    s16 mU, mV;                     /* 0x38  each frame; 4096 is the whole picture */
    void* mTexCoords;               /* 0x3C */
} TextureScroll;
CHECK_SIZEOF(TextureScroll, 0x40);

static void TextureScrollUpdate(void* actor) {
    TextureScroll* self = actor;

    ObjectScrollTexture(self->mBody->mObject, self->mU, self->mV);
}

static void TextureScrollEnd(void* actor) {
    TextureScroll* self = actor;

    if (self->mTexCoords != NULL) {
        GV_FreeMemory(self->mTexCoords);
    }
}

static s32 TextureScrollInit(TextureScroll* self, s32 name, Body* body, s16 u, s16 v) {
    s32 size;
    s32 i;

    self->mName = name;
    self->mBody = body;
    self->mU = u;
    self->mV = v;
    ObjectWrapTextures(&self->mBody->mObject);
    size = self->mBody->mObject->mModel->mTexCoordCount * 4;
    self->mTexCoords = HeapAlloc(2, NULL, size, 16);
    if (self->mTexCoords == NULL) {
        return 0;
    }
    for (i = 0; i < self->mBody->mObject->mPartCount; i++) {
        self->mBody->mObject->mParts[i].xdc_[2] = self->mTexCoords;
    }
    memcpy(self->mBody->mObject->mParts[0].xdc_[2], self->mBody->mObject->mModel->mTexCoords, size);
    return 0;
}

static s32 TextureScrollMessage(void* actor, s32 message, s32 value) {
    TextureScroll* self = actor;

    switch (message) {
    case 0:
        self->mU = ((s32*)value)[1];
        break;
    case 1:
        self->mV = ((s32*)value)[1];
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* fn_7F1B9358(s32 name, void* body, s16 u, s16 v) {
    TextureScroll* self = ActorNew(6, 0x2000, sizeof(TextureScroll), 0);

    if (self != NULL) {
        ActorSetFuncs(self, TextureScrollUpdate, TextureScrollEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (TextureScrollInit(self, name, body, u, v) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, TextureScrollMessage);
    }
    return self;
}
