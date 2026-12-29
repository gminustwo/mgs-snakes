#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/OneUp.h"

/* A small sign that rises over a thing that was shot (Game/DeskFigure.c), grows, blinks and is gone after a second and a half. */

typedef struct OneUp {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30  one sprite */
    Matrix* mAt;                    /* 0x34 */
    s16 mAddR, mAddG, mAddB;        /* 0x38  to its color in each of the first frames */
    s32* mMap;                      /* 0x40  where it is drawn */
    s16 mTime;                      /* 0x44 */
    s16 mIsYellow;                  /* 0x46 */
} OneUp;
CHECK_SIZEOF(OneUp, 0x48);

static void OneUpUpdate(OneUp* self) {
    Prim* prim = self->mPrim;
    Vec4* point;
    PrimSprite* sprite;

    PrimUseTexture(prim, *self->mMap);
    prim->mBuffer ^= 1;
    point = prim->mPoints[prim->mBuffer];
    sprite = prim->mVertices[prim->mBuffer];
    *sprite = *(PrimSprite*)prim->mVertices[1 - prim->mBuffer];
    if (self->mTime > 85) {
        ActorEnd(self);
    } else if (self->mTime > 83) {
        point->y += 7.0f;
        self->mTime++;
        sprite->a = 64;
    } else if (self->mTime > 81) {
        point->y += 7.0f;
        self->mTime++;
        sprite->a = 0;
    } else if (self->mTime > 79) {
        point->y += 7.0f;
        self->mTime++;
        if (self->mIsYellow == 0) {
            self->mIsYellow = 1;
            sprite->r = 255;
            sprite->g = 243;
            sprite->b = 64;
        }
    } else if (self->mTime > 30) {
        point->y += 7.0f;
        self->mTime++;
    } else if (self->mTime >= 0) {
        point->y += 1.5f;
        sprite->r += self->mAddR;
        sprite->g += self->mAddG;
        sprite->b += self->mAddB;
        sprite->mWidth = sprite->mHeight = self->mTime * 2;
        self->mTime++;
    }
}

static void OneUpEnd(OneUp* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static s32 OneUpMakeSprite(OneUp* self, Prim* prim, f32 height, u8 red, u8 alpha) {
    Vec4* point = prim->mPoints[0];
    Vec4* point2 = prim->mPoints[1];
    PrimSprite* sprite = prim->mVertices[0];
    PrimSprite* sprite2 = prim->mVertices[1];

    self->mTime = 0;
    *point = self->mAt->mRow[3];
    point->y += height;
    *point2 = *point;
    sprite->u0 = 0;
    sprite->v0 = 0;
    sprite->u1 = 0x1000;
    sprite->v1 = 0x1000;
    sprite->mWidth = 0;
    sprite->mHeight = 0;
    sprite->r = red;
    sprite->g = 0;
    sprite->b = 0;
    sprite->a = alpha;
    *sprite2 = *sprite;
    return 0;
}

static s32 OneUpInit(OneUp* self, s32* map) {
    Prim* prim;
    Texture* texture;

    if (self->mAt == NULL) {
        return -1;
    }
    prim = self->mPrim = PrimNew(0xA0004, 1, 1, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0x140BF5);
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    OneUpMakeSprite(self, prim, 225.0f, 100, 128);
    self->mAddR = 2;
    self->mAddG = 1;
    self->mAddB = 1;
    self->mMap = map;
    return 0;
}

void* NewOneUp(Matrix* at, s32* map) {
    OneUp* self = ActorNew(6, kActorNoLowMemory, sizeof(OneUp), 0);

    if (self != NULL) {
        self->mAt = at;
        ActorSetFuncs(self, (ActorFunc)OneUpUpdate, (ActorFunc)OneUpEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (OneUpInit(self, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
