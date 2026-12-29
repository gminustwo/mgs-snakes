#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/Situation.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* What Snake's steps in the water throw up: 32 drops that jump out of the water around a place and fall back. */

#define PI 3.1415937f

enum { kDrops = 32, kRings = 1, kTime = 20, kMostSplashes = 4 };

typedef struct WadingSplash {
    Actor mActor;                   /* 0x000 */
    Vec4 mPlace;                    /* 0x030 */
    Vec4 mSpeed[kRings * kDrops];   /* 0x040 */
    f32 mDropSize;                  /* 0x240 */
    f32 mWidth;                     /* 0x244 */
    f32 mRise;                      /* 0x248  how fast they jump */
    u32 mColor;                     /* 0x24C  red is the highest byte, alpha the lowest */
    s32 mStep;                      /* 0x250  frames */
    Prim* mPrim;                    /* 0x254 */
} WadingSplash;
CHECK_SIZEOF(WadingSplash, 0x258);

extern s32 gWadingSplashes;          /* 8057EF38  how many there are */

static void WadingSplashUpdate(WadingSplash* self) {
    f32 water = fn_7F0224C0(self->mPlace.x);
    Prim* prim = self->mPrim;
    PrimSprite* sprite;
    Vec4* points;
    Vec4* before;
    s32 ring, alpha, rings, other, buffer;
    Vec4* speeds;
    s32 left;
    Vec4* point;
    s32 i;
    Vec4* speed;

    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    buffer = prim->mBuffer;
    prim->mHidden &= ~0x3000;
    other = 1 - buffer;
    speeds = self->mSpeed;
    alpha = (s32)(self->mColor & 0xFF) * (kTime - self->mStep) / kTime;
    sprite = prim->mVertices[buffer];
    points = prim->mPoints[buffer];
    before = prim->mPoints[other];
    rings = self->mStep < kRings ? self->mStep : kRings;
    left = kDrops;
    for (ring = 0; ring < rings; ring++) {
        memcpy(points, before, kDrops * sizeof(Vec4));
        point = points;
        speed = speeds;
        for (i = 0; i < kDrops; i++) {
            if (point->y < water) {
                left--;
                sprite->a = 0;
                sprite->mHeight = 0;
                sprite->mWidth = 0;
            } else {
                point->x += speed->x;
                point->y += speed->y;
                point->z += speed->z;
                speed->y += kGravity;
                sprite->a = alpha;
            }
            speed++;
            point++;
            sprite++;
        }
        before += kDrops;
        points += kDrops;
        speeds += kDrops;
    }
    if (self->mStep < kRings) {
        Vec4 middle;
        f32 way[4];                 /* not used */

        middle = self->mPlace;
        middle.y = water;
        *(Vec4*)way = self->mPlace;
        way[0] = 0.0f;
        way[2] = 0.0f;
        point = prim->mPoints[buffer];
        point += self->mStep * kDrops;
        speed = self->mSpeed;
        speed += self->mStep * kDrops;
        for (i = 0; i < kDrops; i++) {
            f32 angle = 2.0f * PI * Random01();
            f32 radius = (1.0f + 2.0f * self->mStep / 20.0f) * (self->mWidth * Random01());
            f32 x = sinf(angle);
            f32 z = cosf(angle);

            point->x = x * radius;
            point->y = 0.0f;
            point->z = z * radius;
            speed->x = 0.01f * point->x;
            speed->y = self->mRise * (0.1f + 0.9f * Random01());
            speed->z = 0.01f * point->z;
            PSVEC4Add(&middle, point, point);
            speed++;
            point++;
        }
    }
    if (self->mStep++ >= kTime || left <= 0) {
        ActorEnd(self);
    }
}

static void WadingSplashEnd(WadingSplash* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
    gWadingSplashes--;
}

static void WadingSplashFill(WadingSplash* self, Prim* prim, Texture* texture) {
    PrimSprite* sprite0;
    PrimSprite* sprite1;
    s32 i;
    s32 r = self->mColor >> 24;
    s32 g = self->mColor >> 16 & 0xFF;
    s32 b = self->mColor >> 8 & 0xFF;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    sprite0 = prim->mVertices[0];
    sprite1 = prim->mVertices[1];
    for (i = 0; i < kRings * kDrops; i++) {
        f32 angle = 2.0f * PI * Random01();
        f32 size = self->mDropSize * (0.8f + 0.2f * Random01());
        f32 height = size * sinf(angle);
        f32 width = size * cosf(angle);

        sprite1->mWidth = sprite0->mWidth = width;
        sprite1->mHeight = sprite0->mHeight = height;
        sprite1->u0 = sprite0->u0 = 0;
        sprite1->v0 = sprite0->v0 = 0;
        sprite1->u1 = sprite0->u1 = 0x1000;
        sprite1->v1 = sprite0->v1 = 0x1000;
        sprite1->r = sprite0->r = r;
        sprite1->g = sprite0->g = g;
        sprite1->b = sprite0->b = b;
        sprite1->a = sprite0->a = 0;
        sprite0++;
        sprite1++;
    }
}

static s32 WadingSplashInit(WadingSplash* self) {
    Prim* prim;
    Texture* texture;

    self->mStep = 0;
    self->mDropSize = 1.5f * self->mWidth;
    texture = TextureFind(0x85FFA1);
    prim = self->mPrim = PrimNew(0xA0005, 2, 16, 0);
    if (prim == NULL) {
        return -1;
    }
    WadingSplashFill(self, prim, texture);
    prim->mHidden |= 0x3000;
    prim->mHidden |= 0xE000;
    return 0;
}

void* fn_7F1D1614(const Vec4* at, f32 width, f32 rise, s32 color) {
    WadingSplash* self;

    if (gWadingSplashes > kMostSplashes) {
        return NULL;
    }
    self = ActorNew(9, kActorNoLowMemory, sizeof(WadingSplash), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WadingSplashUpdate, (ActorFunc)WadingSplashEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPlace = *at;
        self->mWidth = width;
        self->mRise = rise;
        self->mColor = color;
        gWadingSplashes++;
        if (WadingSplashInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
