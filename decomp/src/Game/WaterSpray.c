#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Game/Effects.h"
#include "Game/Situation.h"
#include "Game/WaterBlast.h"
#include "Runtime/String.h"

/* Drops or bubbles that tremble upwards until they are at the surface of the water. */

enum { kGroups = 8, kGroupSize = 32, kDrops = kGroups * kGroupSize, kFadeFrames = 16 };

typedef struct WaterSpray {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30  each point's w is its size, 0: gone */
    Vec4 mPlace;                    /* 0x34 */
    f32 mSize;                      /* 0x44 */
    s32 mTime;                      /* 0x48  frames that are left */
} WaterSpray;
CHECK_SIZEOF(WaterSpray, 0x4C);

static void WaterSprayUpdate(WaterSpray* self) {
    f32 surface, alpha;
    f32* random;
    Vec4* point;
    PrimSprite* sprite;
    s32 buffer, i, left;

    surface = fn_7F0224C0(self->mPlace.x);      /* the game's mistake: it takes a height */
    random = (f32*)&gScratchpad[0x3000];
    fn_7F1C77B0(random, 1024);
    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    if (self->mTime < kFadeFrames) {
        alpha = self->mTime;
    } else {
        alpha = kFadeFrames;
    }
    if (alpha < 0.0f) {
        alpha = 0.0f;
    }
    memcpy(self->mPrim->mPoints[buffer], self->mPrim->mPoints[1 - buffer], kDrops * sizeof(Vec4));
    left = kDrops;
    sprite = self->mPrim->mVertices[buffer];
    point = self->mPrim->mPoints[buffer];
    left = kDrops;
    for (i = 0; i < kDrops; i++) {
        if (point->w != 0.0f) {
            point->x += point->w * random[0];
            point->y += -kGravity / 4.0f * point->w;
            point->z += point->w * random[1];
            random += 2;
            sprite->a = alpha;
            if (point->y + point->w > surface) {
                sprite->a = 0;
                left--;
                sprite->mWidth = sprite->mHeight = 0;
                point->w = 0.0f;
            }
        } else {
            sprite->a = 0;
            left--;
            sprite->mWidth = sprite->mHeight = 0;
        }
        point++;
        sprite++;
    }
    if (self->mTime-- < 0 || left <= 0) {
        ActorEnd(self);
    }
}

static void WaterSprayEnd(WaterSpray* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 WaterSprayMakePrim(WaterSpray* self, Prim* prim, Texture* texture) {
    Vec4* point;
    Vec4* point2;
    PrimSprite* sprite;
    PrimSprite* sprite2;
    s32 i;
    f32 size;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    point2 = prim->mPoints[1];
    sprite = prim->mVertices[0];
    sprite2 = prim->mVertices[1];
    for (i = 0; i < kDrops; i++) {
        size = Random01();
        size = size * (size * size);
        point2->x = point->x = self->mPlace.x + self->mSize * RandomBothWays();
        point2->y = point->y = self->mPlace.y + self->mSize * RandomBothWays();
        point2->z = point->z = self->mPlace.z + self->mSize * RandomBothWays();
        point2->w = point->w = 4.0f * (10.0f * size + 10.0f);
        sprite2->mHeight = sprite->mHeight = sprite2->mWidth = sprite->mWidth = (s32)point->w;
        sprite2->u0 = sprite->u0 = 0;
        sprite2->v0 = sprite->v0 = 0;
        sprite2->u1 = sprite->u1 = 0x1000;
        sprite2->v1 = sprite->v1 = 0x1000;
        sprite2->r = sprite->r = 0x60;
        sprite2->g = sprite->g = 0x66;
        sprite2->b = sprite->b = 0x80;
        sprite2->a = sprite->a = 0;
        point++;
        point2++;
        sprite++;
        sprite2++;
    }
    return 1;
}

static s32 WaterSprayInit(WaterSpray* self) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0xE0004, kGroups, kGroupSize, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0x36D73B);
    WaterSprayMakePrim(self, prim, texture);
    prim->mFlags |= 0xE000;
    return 0;
}

void* NewWaterSpray(const Vec4* place, s32 frames, f32 size) {
    WaterSpray* self = ActorNew(6, kActorNoLowMemory, sizeof(WaterSpray), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WaterSprayUpdate, (ActorFunc)WaterSprayEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPlace = *place;
        self->mSize = size;
        self->mTime = frames + kFadeFrames;
        if (WaterSprayInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
