#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Game/Effects.h"
#include "Game/Ripples.h"
#include "Game/Situation.h"
#include "Game/WaterBlast.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Bubbles along the way of something fast: they tremble upwards, and some leave a ring on the surface. */

enum { kBubbles = 32, kFadeFrames = 64 };

typedef struct WaterStreak {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30  each point's w is its size, 0: gone */
    s32 mCount;                     /* 0x34 */
    s32 mTime;                      /* 0x38  frames that are left */
} WaterStreak;
CHECK_SIZEOF(WaterStreak, 0x3C);

#define kRise (-kGravity / 4.0f)

static void WaterStreakUpdate(WaterStreak* self) {
    s32 i, alpha;
    f32* next;
    Vec4* point;
    Vec4* before;
    PrimSprite* sprite;
    s32 buffer;
    f32* random;
    Prim* prim;
    f32 fade;
    s32 left;

    prim = self->mPrim;
    random = (f32*)&gScratchpad[0x3000];
    prim->mFlags &= ~0x3000;
    fn_7F1C77B0(random, 1024);
    next = random;
    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    buffer = prim->mBuffer;
    if (self->mTime < kFadeFrames) {
        fade = self->mTime;
    } else {
        fade = kFadeFrames;
    }
    if (fade < 0.0f) {
        fade = 0.0f;
    }
    alpha = fade;
    sprite = prim->mVertices[buffer];
    point = prim->mPoints[buffer];
    before = prim->mPoints[1 - buffer];
    left = self->mCount;
    for (i = 0; i < self->mCount; i++) {
        if (point->w != 0.0f) {
            point->x = before->x + point->w * next[0];
            point->y = before->y + kRise * point->w;
            point->z = before->z + point->w * next[1];
            next += 2;
            sprite->a = alpha;
            if (point->y + point->w > lbl_80556DEC) {
                sprite->a = 0;
                left--;
                sprite->mWidth = sprite->mHeight = 0;
                point->w = 0.0f;
                if ((i & 7) == 0) {
                    f32* height = &lbl_80556DEC;

                    if (point->y - 20.0f < *height) {
                        Vec4 at = *point;

                        at.y = *height;
                        RippleAdd(&at);
                    }
                }
            }
        } else {
            sprite->a = 0;
            left--;
            sprite->mWidth = sprite->mHeight = 0;
            point = before;         /* the game's mistake: from here on it writes into the other buffer */
        }
        point++;
        before++;
        sprite++;
    }
    if (self->mTime-- < 0 || left <= 0) {
        ActorEnd(self);
    }
}

static void WaterStreakEnd(WaterStreak* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 WaterStreakMakePrim(WaterStreak* self, Prim* prim, Texture* texture, Vec4* from, Vec4* to, f32 much) {
    Vec4* point;
    PrimSprite* sprite;
    s32 i;
    f32 size, part;
    Vec4 way;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    PSVEC4Subtract(to, from, &way);
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < self->mCount; i++) {
        size = Random01();
        size = size * (size * size);
        part = Random01();
        point->w = 10.0f * size + 10.0f;
        point->x = from->x + way.x * part;
        point->y = from->y + way.y * part + kRise * point->w * (1.0f - part);
        point->z = from->z + way.z * part;
        sprite->mHeight = sprite->mWidth = (s32)point->w;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        sprite->r = 0x60;
        sprite->g = 0x66;
        sprite->b = 0x80;
        sprite->a = 0x40;
        point++;
        sprite++;
    }
    for (; i < kBubbles; i++) {
        sprite->mWidth = 0;
        sprite->mHeight = 0;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        sprite->r = 0;
        sprite->g = 0;
        sprite->b = 0;
        sprite->a = 0;
        sprite++;
        *point++ = lbl_7F493220;
    }
    memcpy(prim->mVertices[1], prim->mVertices[0], kBubbles * sizeof(PrimSprite));
    memcpy(prim->mPoints[1], prim->mPoints[0], kBubbles * sizeof(Vec4));
    return 1;
}

static s32 WaterStreakInit(WaterStreak* self, Vec4* from, Vec4* to, f32 much) {
    Prim* prim;
    Texture* texture;

    self->mCount = 32.0f * much;
    if (self->mCount > kBubbles) {
        self->mCount = kBubbles;
    } else if (self->mCount < 0) {
        self->mCount = 0;
    }
    self->mTime = 72;
    texture = TextureFind(0x36D73B);
    prim = self->mPrim = PrimNew(0xE0804, 1, kBubbles, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    WaterStreakMakePrim(self, prim, texture, from, to, much);
    prim->mAlpha = 0x48;
    return 0;
}

void* NewWaterStreak(Vec4* from, Vec4* to, f32 much) {
    WaterStreak* self = ActorNew(9, kActorNoLowMemory, sizeof(WaterStreak), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WaterStreakUpdate, (ActorFunc)WaterStreakEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (WaterStreakInit(self, from, to, much) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
