#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Texture.h"
#include "Game/Effects.h"
#include "Game/RisingBubbles.h"
#include "Game/Situation.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

enum { kBubbles = 32 };

typedef struct RisingBubbles {
    Actor mActor;                   /* 0x000 */
    u8 x30_[8];
    s32 mLeft;                      /* 0x038  frames */
    s32 mFrames;                    /* 0x03C  all of them */
    s32 x40_;                       /* 0x040  0 */
    u8 x44_[0x10];
    Vec4 mPosition;                 /* 0x054 */
    Vec4 mWay;                      /* 0x064 */
    Vec4 mSteps[kBubbles];          /* 0x074 */
    Prim* mPrim;                    /* 0x274 */
    void** mSlot;                   /* 0x278 */
} RisingBubbles;
CHECK_SIZEOF(RisingBubbles, 0x27C);

static void RisingBubblesUpdate(RisingBubbles* self) {
    f32* noise;
    s32 buffer;
    s32 i;
    s32 alpha;
    s32 above;
    PrimSprite* sprite;
    Vec4* point;
    Vec4* step;

    fn_7F1C77B0((f32*)&gScratchpad[0x3000], 0x400);
    noise = (f32*)&gScratchpad[0x3000];
    self->mPrim->mHidden &= ~0x3000;
    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    memcpy(self->mPrim->mPoints[buffer], self->mPrim->mPoints[1 - buffer], sizeof(Vec4) * kBubbles);
    alpha = self->mLeft * 128 / self->mFrames;
    point = self->mPrim->mPoints[buffer];
    sprite = self->mPrim->mVertices[buffer];
    step = self->mSteps;
    above = 0;
    for (i = 0; i < kBubbles; i++) {
        point->x += 1.5f * point->w * noise[0] + step->x;
        point->y += -kGravity / 4.0f * point->w + step->y;
        point->z += 1.5f * point->w * noise[1] + step->z;
        noise += 2;
        if (point->y >= lbl_80556DEC) {
            point->y = lbl_80556DEC;
            above++;
            sprite->a = 0;
        } else {
            PSVEC4Scale(step, step, 0.8f);
        }
        sprite->a = alpha;
        point++;
        step++;
        sprite++;
    }
    self->mLeft--;
    if (self->mLeft <= 0 || above >= kBubbles) {
        ActorEnd(self);
    }
}

static void RisingBubblesEnd(RisingBubbles* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
    if (self->mSlot != NULL) {
        *self->mSlot = NULL;
    }
}

static s32 RisingBubblesMakePrim(RisingBubbles* self, Prim* prim, Texture* texture, s32 kind) {
    Vec4* points0;
    Vec4* points1;
    Vec4* step;
    PrimSprite* sprites0;
    PrimSprite* sprites1;
    s32 i;
    u32 color;
    s32 size;
    f32 part, spread;

    switch (kind) {
    case 1:
        color = 0x60668000;
        break;
    case 0:
    default:
        color = 0x80808000;
        break;
    }
    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    points0 = prim->mPoints[0];
    points1 = prim->mPoints[1];
    sprites0 = prim->mVertices[0];
    sprites1 = prim->mVertices[1];
    step = self->mSteps;
    for (i = 0; i < kBubbles; i++) {
        part = Random01();
        part = part * (part * part);
        points0->w = 8.0f * part + 5.0f;
        size = points0->w;
        spread = Random01();
        points0->x = self->mPosition.x - self->mWay.x * spread;
        points0->y = self->mPosition.y - spread * (-kGravity / 4.0f * points0->w + self->mWay.y);
        points0->z = self->mPosition.z - self->mWay.z * spread;
        if (points0->y > lbl_80556DEC) {
            points0->y = lbl_80556DEC;
        }
        spread = 1.5f * points0->w;
        points0->x += spread * RandomBothWays();
        points0->y += spread * RandomBothWays();
        points0->z += spread * RandomBothWays();
        *points1 = *points0;
        PSVEC4Scale(&self->mWay, step, 1.0f - part);
        sprites0->mWidth = size;
        sprites1->mWidth = size;
        sprites0->mHeight = size;
        sprites1->mHeight = size;
        sprites0->u0 = 0;
        sprites1->u0 = 0;
        sprites0->v0 = 0;
        sprites1->v0 = 0;
        sprites0->u1 = 0x1000;
        sprites1->u1 = 0x1000;
        sprites0->v1 = 0x1000;
        sprites1->v1 = 0x1000;
        sprites0->mColor = color;
        sprites1->mColor = color;
        step++;
        points0++;
        points1++;
        sprites0++;
        sprites1++;
    }
    return 1;
}

static s32 RisingBubblesInit(RisingBubbles* self, s32 kind) {
    Prim* prim;
    Texture* texture;

    self->x40_ = 0;
    switch (kind) {
    case 1:
        texture = TextureFind(0x56D73B);
        break;
    case 0:
    default:
        texture = TextureFind(0x36D73B);
        break;
    }
    prim = self->mPrim = PrimNew(0xA0004, 1, kBubbles, 0);
    if (prim == NULL) {
        return -1;
    }
    if (!RisingBubblesMakePrim(self, prim, texture, kind)) {
        return -1;
    }
    prim->mHidden |= 0xE000;
    return 0;
}

void* NewRisingBubbles(Vec4* at, Vec4* way, s32 frames, s32 kind, void** slot) {
    RisingBubbles* self = ActorNew(6, kActorNoLowMemory, sizeof(RisingBubbles), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RisingBubblesUpdate, (ActorFunc)RisingBubblesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPosition = *at;
        self->mWay = *way;
        if (frames <= 0) {
            frames = 1;
        }
        self->mFrames = frames;
        self->mLeft = frames;
        self->mSlot = slot;
        if (RisingBubblesInit(self, kind) < 0) {
            ActorEnd(self);
            self = NULL;
        }
    }
    if (slot != NULL) {
        *slot = self;
    }
    return self;
}
