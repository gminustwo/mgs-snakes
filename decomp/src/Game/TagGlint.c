#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/Effects.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The dog tag of somebody who is held up glitters every now and then ("kirari", a glitter), for three frames. Its picture has a drawing for
   each in a quarter of it. */

enum { kGlintFrames = 3, kTagBone = 2 };

typedef struct TagGlint {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Body* mBody;                    /* 0x34 */
    Texture* mTexture;              /* 0x38 */
    s32 mFrame;                     /* 0x3C */
    s32 mWait;                      /* 0x40  frames from one to the next */
    s32* mIsShown;                  /* 0x44  1: the tag is seen, 0: it isn't, -1: ends this */
} TagGlint;
CHECK_SIZEOF(TagGlint, 0x48);

static void TagGlintUpdate(TagGlint* self) {
    Vec4* point;
    PrimSprite* sprite;
    s32 buffer;
    Vec4 away;

    PrimUseTexture(self->mPrim, self->mBody->mTextureSet);
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    switch (*self->mIsShown) {
    case 0:
        self->mPrim->mHidden |= 0x3000;
        self->mFrame = self->mWait - 1;
        break;
    case 1:
        point = self->mPrim->mPoints[buffer];
        sprite = self->mPrim->mVertices[buffer];
        *point = self->mBody->mObject->mParts[kTagBone].mMatrix.mRow[3];
        PSVEC4Scale(&self->mBody->mObject->mParts[kTagBone].mMatrix.mRow[1], &away, 175.0f);
        PSVEC4Add(point, &away, point);
        PSVEC4Scale(&self->mBody->mObject->mParts[kTagBone].mMatrix.mRow[2], &away, 180.0f);
        PSVEC4Add(point, &away, point);
        if (self->mFrame < kGlintFrames) {
            self->mPrim->mHidden &= ~0x3000;
        } else {
            self->mPrim->mHidden |= 0x3000;
        }
        switch (self->mFrame) {
        case 0:
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x800;
            sprite->v1 = 0x800;
            break;
        case 1:
            sprite->u0 = 0x800;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x800;
            break;
        case 2:
            sprite->u0 = 0;
            sprite->v0 = 0x800;
            sprite->u1 = 0x800;
            sprite->v1 = 0x1000;
            break;
        }
        if (++self->mFrame == self->mWait) {
            self->mWait = (u32)Random() % 70 + 20;
            self->mFrame = 0;
        }
        break;
    case -1:
        ActorEnd(self);
        break;
    }
}

static void TagGlintEnd(TagGlint* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
}

static s32 TagGlintMakePrim(TagGlint* self, Prim* prim, Texture* texture) {
    Vec4* point;
    PrimSprite* sprite;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    PrimUseTexture(prim, self->mBody->mTextureSet);
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    *point = lbl_7F493220;
    sprite->u0 = 0;
    sprite->v0 = 0;
    sprite->u1 = 0x800;
    sprite->v1 = 0x800;
    sprite->r = 0x80;
    sprite->g = 0x80;
    sprite->b = 0x80;
    sprite->a = 0x30;
    sprite->mWidth = 70;
    sprite->mHeight = 70;
    memcpy(prim->mPoints[1], prim->mPoints[0], sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], sizeof(PrimSprite));
    prim->mFlags |= 0xE000;
    return 1;
}

static s32 TagGlintInit(TagGlint* self, Body* body, s32* isShown) {
    Prim* prim;

    self->mBody = body;
    self->mIsShown = isShown;
    self->mFrame = 0;
    self->mWait = (u32)Random() % 70 + 20;
    prim = self->mPrim = PrimNew(0xA0004, 1, 1, 0);
    if (prim == NULL) {
        return -1;
    }
    self->mTexture = TextureFind(NameHash("kirari_alp_ovl"));
    TagGlintMakePrim(self, prim, self->mTexture);
    return 0;
}

void* fn_7F17D79C(Body* body, s32* isShown) {
    TagGlint* self = ActorNew(9, kActorNoLowMemory, sizeof(TagGlint), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)TagGlintUpdate, (ActorFunc)TagGlintEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (TagGlintInit(self, body, isShown) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
