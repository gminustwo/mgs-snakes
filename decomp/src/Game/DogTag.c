#include "Engine/Actor.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Effects.h"
#include "Game/Items.h"

/* The dog tag around somebody's neck: a model of its own on a part of him, drawn only while Snake looks with item 13. */

enum { kTagPart = 2, kItemGoggles = 13 };

typedef struct DogTag {
    Actor mActor;                   /* 0x00 */
    Body mBody;                     /* 0x30 */
    const Vec4* mOffset;            /* 0x5C  from the part */
    Body* mWearer;                  /* 0x60 */
    s32* mIsShown;                  /* 0x64  -1: ends this */
    u8 x68_[4];
} DogTag;
CHECK_SIZEOF(DogTag, 0x6C);

static void DogTagUpdate(DogTag* self) {
    if (*self->mIsShown == -1) {
        ActorEnd(self);
    }
    TransformSet(&self->mWearer->mObject->mParts[kTagPart].mMatrix);
    TransformMove((Vec4*)self->mOffset);
    TransformGet2(&self->mBody.mObject->mMatrix);
    TransformGet2(&self->mBody.mObject->mParts[0].mMatrix);
    self->mBody.mObject->mFlags &= ~0x3000;
    if (self->mWearer->mShadow != NULL) {
        self->mBody.mObject->mFlags |= (self->mWearer->mShadow->mFlags & 0x300) << 4;
    } else {
        self->mBody.mObject->mFlags |= self->mWearer->mObject->mFlags & 0x3000;
    }
    if (SnakeItemInUse() != kItemGoggles) {
        self->mBody.mObject->mFlags |= 0x3000;
    }
}

static void DogTagEnd(DogTag* self) {
    fn_7F042AAC(&self->mBody);
}

static s32 DogTagInit(DogTag* self, Body* wearer, s32 name, const Vec4* offset, s32* isShown) {
    fn_7F04272C(&self->mBody, name, 0x32);
    self->mWearer = wearer;
    self->mOffset = offset;
    self->mIsShown = isShown;
    return 1;
}

void* fn_7F2136D0(Body* body, s32 name, const Vec4* at, s32* isShown) {
    DogTag* self = ActorNew(6, 0x4000, sizeof(DogTag), 0x40);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DogTagUpdate, (ActorFunc)DogTagEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (DogTagInit(self, body, name, at, isShown) == 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
