#include "Game/BubbleTrail.h"
#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"
#include "Game/Effects.h"
#include "Game/Ripples.h"
#include "Game/Situation.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Bubbles that something leaves behind while it moves under water: 16 a frame, 64 in all. They tremble and rise, and at the surface
 * (lbl_80556DEC) they go out, some with a ring on the water. */

enum { kBubbles = 64, kAFrame = 16, kFadeFrames = 32 };

#define kGone (-10.0f)                  /* the w of a point that has no bubble any more; else it is its size */

typedef struct BubbleTrail {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Vec4* mSource;                  /* 0x34  what leaves them */
    Vec4 mLast;                     /* 0x38  where it was in the last frame */
    s32 mCount;                     /* 0x48 */
    s32 mLeft;                      /* 0x4C  frames, the last 32 to fade */
} BubbleTrail;
CHECK_SIZEOF(BubbleTrail, 0x50);

static s32 sColor;                  /* 0: as the caller says */

static void BubbleTrailUpdate(BubbleTrail* self) {
    Vec4 now;
    s32 first;
    Vec4* point;
    s32 i, buffer, more, k, alpha;
    f32* noise;
    PrimSprite* sprite;
    Prim* prim;
    Vec4* next;
    f32 water, left;
    Vec4 before, way;

    if (self->mSource == NULL) {
        ActorEnd(self);
        return;
    }
    prim = self->mPrim;
    prim->mFlags &= ~0x3000;
    water = lbl_80556DEC;
    noise = (f32*)&gScratchpad[0x3000];
    fn_7F1C77B0(noise, 0x400);
    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    buffer = prim->mBuffer;
    now = *self->mSource;
    before = self->mLast;
    PSVEC4Subtract(&now, &before, &way);
    if (now.y < water && before.y < water) {
        first = self->mCount;
        self->mCount += kAFrame;
        if (self->mCount > kBubbles) {
            self->mCount = kBubbles;
            more = kBubbles - first;
        } else {
            more = kAFrame;
        }
        memcpy(prim->mPoints[buffer], prim->mPoints[1 - buffer], self->mCount * sizeof(Vec4));
        if (first < kBubbles) {
            next = prim->mPoints[buffer];
            next += first;
            for (k = 0; k < more; k++) {
                f32 size = Random01();
                f32 part = Random01();

                size = size * (size * size);
                next->x = way.x * part + before.x;
                next->y = way.y * part + before.y;
                next->z = way.z * part + before.z;
                next->w = 10.0f * size + 10.0f;
                next++;
            }
        }
    } else if (self->mCount != 0) {
        memcpy(prim->mPoints[buffer], prim->mPoints[1 - buffer], self->mCount * sizeof(Vec4));
    }
    left = self->mLeft < kFadeFrames ? (f32)self->mLeft : 32.0f;
    if (left < 0.0f) {
        left = 0.0f;
    }
    alpha = left;
    sprite = prim->mVertices[buffer];
    point = prim->mPoints[buffer];
    for (i = 0; i < self->mCount; i++) {
        if (point->w > 0.0f) {
            point->x += point->w * noise[0];
            point->y += -kGravity / 4.0f * point->w;
            point->z += point->w * noise[1];
            noise += 2;
            sprite->a = alpha;
            if (point->y + point->w > water) {
                sprite->a = 0;
                sprite->mWidth = sprite->mHeight = 0;
                point->w = kGone;
                if (Random01() < 0.02f && point->y - 20.0f < water) {
                    Vec4 at = *point;

                    at.y = water;
                    RippleAdd(&at);
                }
            }
        } else {
            sprite->a = 0;
            sprite->mWidth = sprite->mHeight = 0;
        }
        point++;
        sprite++;
    }
    if (self->mLeft-- < 0) {
        ActorEnd(self);
    }
    self->mLast = now;
}

static void BubbleTrailEnd(BubbleTrail* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 BubbleTrailMake(BubbleTrail* self, Prim* prim, Texture* texture, u32 color) {
    Vec4* point;
    PrimSprite* sprite;
    s32 i;
    s32 size;
    s32 r;
    s32 g;
    s32 b;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    point = prim->mPoints[0];
    for (i = 0; i < kBubbles; i++) {
        f32 part = Random01();

        part = part * (part * part);
        point->w = 10.0f * part + 10.0f;
        point++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kBubbles * sizeof(Vec4));
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    r = color >> 24;
    g = color >> 16 & 0xFF;
    b = color >> 8 & 0xFF;
    for (i = 0; i < kBubbles; i++) {
        size = point->w;

        point->w = kGone;
        sprite->mWidth = size;
        sprite->mHeight = size;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        sprite->r = r;
        sprite->g = g;
        sprite->b = b;
        sprite->a = 0;
        point++;
        sprite++;
    }
    memcpy(prim->mVertices[1], prim->mVertices[0], kBubbles * sizeof(PrimSprite));
    return 1;
}

static s32 BubbleTrailInit(BubbleTrail* self, s32 color) {
    Prim* prim;
    Texture* texture;
    s32 used = color;

    if (sColor != 0) {
        used = sColor;
    } else if (color == 0) {
        used = 0x60668000;
    }
    texture = TextureFind(0x36D73B);
    prim = self->mPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimNoCull | kPrimSprites, 2, kBubbles / 2, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    BubbleTrailMake(self, prim, texture, used);
    prim->mAlpha = 0x48;
    self->mCount = 0;
    return 0;
}

void* NewBubbleTrail(Vec4* source, s32 frames, u32 color) {
    BubbleTrail* self = ActorNew(6, kActorNoLowMemory, sizeof(BubbleTrail), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BubbleTrailUpdate, (ActorFunc)BubbleTrailEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mSource = source;
        self->mLast = *self->mSource;
        self->mLeft = frames + kFadeFrames;
        if (BubbleTrailInit(self, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void BubbleTrailColorCommand(char* at) {
    if (ScriptMore() != NULL) {
        sColor = ScriptNextNumber();
    }
}
