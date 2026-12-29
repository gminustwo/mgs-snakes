#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/JeepSnake.h"
#include "Runtime/String.h"

/* Blood in the air ("chi" is blood): a few dark sprites around a place that grow and fade. On the jeep's road they go by. */

typedef struct BloodMist {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    s32 mTime;                      /* 0x34  frames */
    s32 mLife;                      /* 0x38 */
    s32 mFade;                      /* 0x3C  what its alpha loses in a frame */
    s32 mAlpha;                     /* 0x40  at the start */
    s32 mPause;                     /* 0x44  the frame in which it doesn't grow, -1: none */
    s32 mCount;                     /* 0x48 */
    f32 mSize;                      /* 0x4C */
} BloodMist;
CHECK_SIZEOF(BloodMist, 0x50);

static void BloodMistGoBy(BloodMist* self, s32 buffer) {
    Angles* step;
    Vec4* point;
    s32 i;

    if (JeepSnakeIsThere()) {
        step = JeepRoadStep();
        point = self->mPrim->mPoints[buffer];
        for (i = 0; i < self->mCount; i++) {
            point->x += step->x;
            point->y += step->y;
            point->z += step->z;
            point++;
        }
    }
}

static void BloodMistUpdate(BloodMist* self) {
    Prim* prim = self->mPrim;
    PrimSprite* sprite;
    PrimSprite* before;
    s32 i;

    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    sprite = prim->mVertices[prim->mBuffer];
    before = prim->mVertices[1 - prim->mBuffer];
    BloodMistGoBy(self, prim->mBuffer);
    self->mTime++;
    if (self->mTime > self->mLife) {
        ActorEnd(self);
        prim->mHidden |= 0x3000;
    } else if (self->mTime > self->mLife / 6) {
        for (i = 0; i < self->mCount; i++) {
            if (self->mPause != -1 && self->mPause == self->mTime) {
                sprite->mWidth = before->mWidth;
                sprite->mHeight = before->mHeight;
            } else {
                sprite->mWidth = before->mWidth + 10.0f * self->mSize;
                sprite->mHeight = before->mHeight + 10.0f * self->mSize;
            }
            if (before->a > self->mFade) {
                sprite->a = before->a - self->mFade;
            } else {
                sprite->a = 0;
            }
            sprite++;
            before++;
        }
    } else {
        for (i = 0; i < self->mCount; i++) {
            sprite->mWidth = before->mWidth + 50.0f * self->mSize;
            sprite->mHeight = before->mHeight + 50.0f * self->mSize;
            sprite++;
            before++;
        }
    }
}

static void BloodMistEnd(BloodMist* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static void BloodMistFill(BloodMist* self, const Vec4* at, Texture* texture) {
    s32 i;
    Vec4* point = self->mPrim->mPoints[0];
    PrimSprite* sprite = self->mPrim->mVertices[0];

    for (i = 0; i < self->mCount; i++) {
        point->x = at->x + self->mSize * (300.0f * RandomBothWays());
        point->y = at->y + self->mSize * (300.0f * RandomBothWays());
        point->z = at->z + self->mSize * (300.0f * RandomBothWays());
        point->w = 1.0f;
        point++;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        sprite->mWidth = sprite->mHeight = self->mSize * ((u32)Random() % 100 + 100);
        sprite->r = 0x10;
        sprite->g = 0;
        sprite->b = 0;
        sprite->a = self->mAlpha;
        sprite++;
    }
}

static s32 BloodMistInit(BloodMist* self, const Vec4* at, s32 life, s32 fade, s32 alpha, s32 pause, s32 count, f32 size) {
    Texture* texture;
    Prim* prim;

    self->mLife = life;
    self->mSize = size;
    self->mFade = fade;
    self->mAlpha = alpha;
    self->mPause = pause;
    self->mCount = count;
    prim = self->mPrim = PrimNew(0xE0004, 1, self->mCount, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0xA76C93);           /* "chi01_alp" */
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    BloodMistFill(self, at, texture);
    memcpy(prim->mPoints[1], prim->mPoints[0], self->mCount * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], self->mCount * sizeof(PrimSprite));
    self->mTime = 0;
    self->mPrim->mHidden &= ~0x3000;
    return 0;
}

void* fn_7F1D2598(const Vec4* at, s32 life, s32 fade, s32 alpha, s32 pause, s32 count, f32 size) {
    BloodMist* self;

    if (gState->mFlags & 8) {
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(BloodMist), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BloodMistUpdate, (ActorFunc)BloodMistEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BloodMistInit(self, at, life, fade, alpha, pause, count, size) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void fn_7F1D2694(const Vec4* at) {
    fn_7F1D2598(at, 20, 3, 0x20, -1, 5, 1.0f);
}
