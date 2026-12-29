#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Runtime/String.h"

/* 32 faint lights around a place that grow, get brighter for a second and then fade ("w00_sky_add"). */

enum { kGlitters = 32, kGrowTime = 60 };

typedef struct GlitterCloud {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    f32 mAngle[kGlitters];          /* 0x034  half turns */
    f32 mSize[kGlitters];           /* 0x0B4 */
    s32 mBrightest[kGlitters];      /* 0x134 */
    s32 mTime;                      /* 0x1B4  frames */
} GlitterCloud;
CHECK_SIZEOF(GlitterCloud, 0x1B8);

#define kPi 3.1415927f
#define kHalfPi 1.5707964f
#define kPi2 3.1415937f             /* the file has both */

static void GlitterCloudUpdate(GlitterCloud* self) {
    s32 i;
    PrimSprite* sprite;
    PrimSprite* before;
    s32 buffer;
    s32 gone = 0;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    sprite = self->mPrim->mVertices[buffer];
    before = self->mPrim->mVertices[1 - buffer];
    for (i = 0; i < kGlitters; i++) {
        if (self->mTime < kGrowTime) {
            sprite->mWidth = before->mWidth + 10;
            sprite->mHeight = before->mHeight + 10;
            sprite->a = self->mBrightest[i] * self->mTime / kGrowTime;
        } else if (before->a != 0) {
            sprite->mWidth = before->mWidth + 10;
            sprite->mHeight = before->mHeight + 10;
            if (i % 8 == self->mTime % 8) {
                sprite->a = before->a - 1;
            } else {
                sprite->a = before->a;
            }
        } else {
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            sprite->a = 0;
            gone++;
        }
        sprite++;
        before++;
    }
    self->mTime++;
    if (gone >= kGlitters) {
        ActorEnd(self);
    }
}

static void GlitterCloudEnd(GlitterCloud* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
}

static s32 GlitterCloudFill(GlitterCloud* self, Vec4* place, Prim* prim, Texture* texture) {
    s32 i;
    Vec4* point;
    PrimSprite* sprite;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x42;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < kGlitters; i++) {
        *point = *place;
        point->x += 1000.0f * RandomBothWays();
        point->y += 1000.0f * RandomBothWays();
        point->z += 1000.0f * RandomBothWays();
        point->w = 1.0f;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        sprite->r = 1;
        sprite->g = 12;
        sprite->b = 12;
        sprite->a = 0;
        self->mBrightest[i] = (Random() & 7) + 6;
        self->mAngle[i] = RandomBothWays();
        self->mSize[i] = 400.0f * RandomBothWays() + 800.0f;
        sprite->mWidth = self->mSize[i] * SinFolded(kPi2 * self->mAngle[i] + kHalfPi);
        sprite->mHeight = self->mSize[i] * SinFolded(kPi2 * self->mAngle[i]);
        point++;
        sprite++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kGlitters * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kGlitters * sizeof(PrimSprite));
    prim->mHidden |= 0xE000;
    return 1;
}

static s32 GlitterCloudInit(GlitterCloud* self, Vec4* place) {
    Prim* prim;
    Texture* texture;

    self->mTime = 0;
    prim = self->mPrim = PrimNew(0xA0005, 2, 16, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(NameHash("w00_sky_add_alp"));
    GlitterCloudFill(self, place, prim, texture);
    return 0;
}

void* NewGlitterCloud(Vec4* place) {
    GlitterCloud* self = ActorNew(9, kActorNoLowMemory, sizeof(GlitterCloud), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GlitterCloudUpdate, (ActorFunc)GlitterCloudEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GlitterCloudInit(self, place) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
