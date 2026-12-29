#include "Game/SparksAndSmoke.h"
#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/SoundPlace.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* What comes out of a thing that was shot to pieces (made by LampHit): sparks for half a second, then a second of smoke, ten puffs of
 * it. Both come from anywhere on its slanted front. */

enum { kPuffs = 10, kPictures = 30 };

struct SparksAndSmoke;
struct SmokeFilm;
typedef s32 (*SparkFunc)(struct SparksAndSmoke* self);
typedef void (*SmokeFunc)(struct SparksAndSmoke* self, struct SmokeFilm* smoke);

typedef struct SmokeFilm {
    Prim* mPrim;                    /* 0x00 */
    Texture* mTexture;              /* 0x04  a film of 30 pictures, 8 to a row */
    s32 x08_;
    SmokeFunc mUpdate;              /* 0x0C */
    s32 mPictures[kPuffs];          /* 0x10 */
    f32 mPixelU, mPixelV;           /* 0x38 */
    f32 mWidth, mHeight;            /* 0x40  of a picture, 32 x 64 without the last pixel */
} SmokeFilm;
CHECK_SIZEOF(SmokeFilm, 0x48);

typedef struct SparksAndSmoke {
    Actor mActor;                   /* 0x00 */
    SparkFunc mSpark;               /* 0x30 */
    s32 mWait;                      /* 0x34  frames until the next sparks */
    SmokeFilm mSmoke;               /* 0x38 */
    s32 mAge;                       /* 0x80 */
    Vec4 mPlace;                    /* 0x84 */
    Angles mTurn;                   /* 0x94 */
} SparksAndSmoke;
CHECK_SIZEOF(SparksAndSmoke, 0x9C);

/* The front: its lower edge is at z 75, the upper one at 115 or the other way round. */
static Vec4 sFront[2] = {{-110.0f, 20.0f, 75.0f, 0.0f}, {110.0f, 180.0f, 115.0f, 0.0f}};

static s32 SparkNot(SparksAndSmoke* self) {
    return 0;
}

static s32 Spark(SparksAndSmoke* self) {
    Vec4 color;
    Vec4 at;
    Angles from;
    Angles range;

    if (self->mAge > 30) {
        self->mSpark = SparkNot;
        return 0;
    }
    if (self->mWait-- < 0) {
        f32 width = sFront[1].x - sFront[0].x;
        f32 height, slope;
        s32 aside, count;

        at.x = width * Random01() + sFront[0].x;
        height = sFront[1].y - sFront[0].y;
        at.y = height * Random01() + sFront[0].y;
        slope = height / (sFront[0].z - sFront[1].z);
        at.z = sFront[1].z + (at.y - sFront[0].y) / slope;
        at.w = 1.0f;
        TransformMake(&self->mPlace, &self->mTurn);
        TransformPoints(&at, &at, 1);
        from.x = (Random() & 0xFF) - 0x80;
        aside = self->mTurn.y + (Random() & 0xFF);
        from.y = aside - 0x80;
        from.z = 0;
        range.x = 0x200;
        range.y = 0x200;
        range.z = 0;
        color.x = 255.0f;
        color.y = 128.0f;
        color.z = 128.0f;
        color.w = 50.0f;
        count = (Random() & 7) + 16;
        fn_7F1D49C8(count, &at, &from, &range, 36.0f, 36.0f, 3.0f * Random01(), 0.5f, &color, 10);
        SoundPlayAt(0x4E, &at, 0);
        LightAddPoint(&at, 300.0f, 600.0f, 0x282850, 0x300);
        self->mWait = (u32)Random() % 10 + 5;
    }
    return 0;
}

static void SmokeUpdate(SparksAndSmoke* self, SmokeFilm* smoke) {
    Prim* prim = smoke->mPrim;
    Vec4* point;
    PrimSprite* sprite;
    s32 i;

    prim->mBuffer ^= 1;
    memcpy(prim->mPoints[prim->mBuffer], prim->mPoints[1 - prim->mBuffer], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[prim->mBuffer], prim->mVertices[1 - prim->mBuffer], kPuffs * sizeof(PrimSprite));
    point = prim->mPoints[prim->mBuffer];
    sprite = prim->mVertices[prim->mBuffer];
    if (self->mAge > 52) {
        for (i = 0; i < kPuffs; i++) {
            if (sprite->a < 1) {
                sprite->a = 0;
            } else {
                sprite->a--;
            }
            sprite->mHeight += 5;
            sprite->mWidth += 5;
            sprite++;
            point->y += 3.5f;
            point++;
        }
    } else {
        TransformMake(&self->mPlace, &self->mTurn);
        for (i = 0; i < kPuffs; i++) {
            Vec4 way;

            sprite->mWidth += 20;
            sprite->mHeight += 20;
            way.x = 0.0f;
            way.y = 4.0f;
            way.z = 4.0f - 0.3f * (self->mAge - 40);
            way.w = 1.0f;
            TransformDirections(&way, &way, 1);
            PSVEC4Add(point, &way, point);
            point++;
            sprite++;
        }
    }
    if (self->mAge % 3 == 0) {
        s32* picture = smoke->mPictures;
        Texture* texture = smoke->mTexture;

        sprite = prim->mVertices[prim->mBuffer];
        for (i = 0; i < kPuffs; i++) {
            f32 u, v;

            smoke->mPictures[0] = (smoke->mPictures[0] + 1) % kPictures;
            u = smoke->mPictures[0] % 8 * (32.0f * smoke->mPixelU) + texture->mU;
            v = smoke->mPictures[0] / 8 * (64.0f * smoke->mPixelV) + texture->mV;
            sprite->u0 = (s32)(4096.0f * u);
            sprite->v0 = (s32)(4096.0f * v);
            sprite->u1 = (s32)(4096.0f * (smoke->mWidth + u));
            sprite->v1 = (s32)(4096.0f * (smoke->mHeight + v));
            sprite++;
        }
    }
}

/* Waits for the smoke's turn and shows it. */
static s32 SmokeWait(SparksAndSmoke* self, SmokeFilm* smoke) {
    PrimSprite* sprite;
    s32 i;

    if (self->mAge == 40) {
        Prim* prim = smoke->mPrim;

        prim->mBuffer ^= 1;
        sprite = prim->mVertices[prim->mBuffer];
        smoke->mUpdate = SmokeUpdate;
        for (i = 0; i < kPuffs; i++) {
            sprite->r = (Random() & 3) + 24;
            sprite->g = (Random() & 3) + 24;
            sprite->b = (Random() & 3) + 24;
            sprite->a = 24;
            sprite->mWidth = (u32)Random() % 50 + 50;
            sprite->mHeight = sprite->mWidth;
            sprite++;
        }
        smoke->mUpdate = SmokeUpdate;
    }
    return 0;
}

static void SparksAndSmokeUpdate(SparksAndSmoke* self) {
    SmokeFilm* smoke;

    if (self->mAge > 90) {
        ActorEnd(self);
        return;
    }
    self->mSpark(self);
    smoke = &self->mSmoke;
    smoke->mUpdate(self, smoke);
    self->mAge++;
}

static void SparksAndSmokeEnd(SparksAndSmoke* self) {
    self->mSmoke.mPrim = fn_7F1C6BB4(self->mSmoke.mPrim);
}

static void SmokePlace(SparksAndSmoke* self, SmokeFilm* smoke, Texture* texture) {
    Vec4* point = smoke->mPrim->mPoints[0];
    PrimSprite* sprite = smoke->mPrim->mVertices[0];
    s32* picture = smoke->mPictures;
    f32 width = sFront[1].x - sFront[0].x;
    f32 height = 20.0f + (sFront[1].y - sFront[0].y);
    f32 slope = height / (sFront[0].z - sFront[1].z);
    s32 i;

    for (i = 0; i < kPuffs; i++) {
        f32 u, v;

        point->x = width * Random01() + sFront[0].x;
        point->y = height * Random01() + sFront[0].y;
        point->z = sFront[1].z + (point->y - sFront[0].y) / slope;
        point->y += 40.0f;
        point->z += 40.0f;
        point->w = 1.0f;
        *picture = (u32)Random() % kPictures;
        u = *picture % 8 * (32.0f * smoke->mPixelU) + texture->mU;
        v = *picture / 8 * (64.0f * smoke->mPixelV) + texture->mV;
        sprite->u0 = (s32)(4096.0f * u);
        sprite->v0 = (s32)(4096.0f * v);
        sprite->u1 = (s32)(4096.0f * (smoke->mWidth + u));
        sprite->v1 = (s32)(4096.0f * (smoke->mHeight + v));
        sprite->mWidth = 0;
        sprite->mHeight = 0;
        sprite->r = 0;
        sprite->g = 0;
        sprite->b = 0;
        sprite->a = 0;
        point++;
        sprite++;
        picture++;
    }
    TransformMake(&self->mPlace, &self->mTurn);
    TransformPoints(smoke->mPrim->mPoints[0], smoke->mPrim->mPoints[0], kPuffs);
}

static s32 SmokeInit(SparksAndSmoke* self) {
    SmokeFilm* smoke = &self->mSmoke;
    Prim* prim;
    Texture* texture;

    prim = smoke->mPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimSprites, 1, kPuffs, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = smoke->mTexture = TextureFind(0xF7C767);
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    smoke->mPixelU = texture->mScaleU / 255.0f;
    smoke->mPixelV = texture->mScaleV / 255.0f;
    smoke->mWidth = 31.0f * smoke->mPixelU;
    smoke->mHeight = 63.0f * smoke->mPixelV;
    SmokePlace(self, smoke, texture);
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    smoke->mUpdate = (SmokeFunc)SmokeWait;
    return 0;
}

static s32 SparksAndSmokeInit(SparksAndSmoke* self) {
    self->mAge = 0;
    self->mWait = (u32)Random() % 10 + 1;
    self->mSpark = Spark;
    return SmokeInit(self);
}

void* NewSparksAndSmoke(Vec4* place, Angles* turn) {
    SparksAndSmoke* self = ActorNew(6, kActorNoLowMemory, sizeof(SparksAndSmoke), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SparksAndSmokeUpdate, (ActorFunc)SparksAndSmokeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPlace = *place;
        self->mTurn = *turn;
        if (SparksAndSmokeInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
