#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/SparkTrail.h"
#include "Runtime/String.h"

/* What a thing leaves behind that flies (Game/Effects.h, fn_7F384AF4): 256 sprites that start behind it and drift apart. */

enum { kRows = 16, kRowSparks = 16, kSparks = kRows * kRowSparks, kSparkFrames = 128 };

typedef struct SparkTrail {
    Actor mActor;                   /* 0x0000 */
    Prim* mPrim;                    /* 0x0030 */
    Matrix* mOwner;                 /* 0x0034 */
    Vec4 mPlace;                    /* 0x0038  where the sparks start now, */
    Vec4 mBefore;                   /* 0x0048  and in the frame before */
    Vec4 mSpeeds[kSparks];          /* 0x0058  w: an angle that its size goes by */
    s32 mAges[kSparks];             /* 0x1058  below 0: it waits for its start */
    s32 mFrames;                    /* 0x1458  left */
    s32 mLength;                    /* 0x145C */
} SparkTrail;
CHECK_SIZEOF(SparkTrail, 0x1460);

#define PI 3.1415937f

static Vec4 sBehind = {17.5f, -322.0f, 67.7f, 0.0f};

static void SparkTrailUpdate(SparkTrail* self) {
    Matrix matrix;
    Vec4 way;
    Angles turn;
    s32 i, j;
    s32 alpha;
    PrimSprite* sprite;
    Vec4* point;
    Vec4* speed;
    Vec4* before;
    s32* age;
    s32 buffer;
    f32 part, size;

    TransformSet(self->mOwner);
    TransformMove(&sBehind);
    TransformGet2(&matrix);
    self->mPlace = matrix.mRow[3];
    self->mPrim->mBuffer ^= 1;
    alpha = self->mFrames * 64 / self->mLength;
    buffer = self->mPrim->mBuffer;
    if (alpha < 0) {
        alpha = 0;
    }
    sprite = self->mPrim->mVertices[buffer];
    point = self->mPrim->mPoints[buffer];
    before = self->mPrim->mPoints[1 - buffer];
    speed = self->mSpeeds;
    age = self->mAges;
    for (i = 0; i < kRows; i++) {
        for (j = 0; j < kRowSparks; j++) {
            if (*age > 0) {
                point->x = before->x + speed->x;
                point->y = before->y + speed->y;
                point->z = before->z + speed->z;
                speed->x *= 0.999f + 0.001f * Random01();
                speed->y *= 0.999f + 0.001f * Random01();
                speed->z *= 0.999f + 0.001f * Random01();
                speed->w += 0.01f;
                size = 10.0f + *age;
                sprite->mWidth = size * cosf(speed->w);
                sprite->mHeight = size * sinf(speed->w);
                if (*age > kSparkFrames / 2) {
                    sprite->a = alpha * (kSparkFrames - *age) / (kSparkFrames / 2);
                } else {
                    sprite->a = alpha;
                }
                if (*age > kSparkFrames) {
                    *age = 0;
                }
                if (alpha == 0) {
                    sprite->mWidth = 0;
                    sprite->mHeight = 0;
                }
            }
            if (*age == 0) {
                part = Random01();
                point->x = self->mPlace.x * part + self->mBefore.x * (1.0f - part) + 10.0f * RandomBothWays();
                point->y = self->mPlace.y * part + self->mBefore.y * (1.0f - part) + 10.0f * RandomBothWays();
                point->z = self->mPlace.z * part + self->mBefore.z * (1.0f - part) + 10.0f * RandomBothWays();
                way.x = 0.0f;
                way.y = 5.0f + 5.0f * Random01();
                way.z = 0.0f;
                turn.x = (Random() & 0x1F) + 128;
                turn.y = self->mFrames * (gFrames * 64 + (u32)Random() % 16) / self->mLength;
                turn.z = 0;
                TransformMake(&lbl_7F493220, &turn);
                TransformPoints(&way, speed, 1);
                speed->w = 2.0f * PI * Random01();
                sprite->a = 0;
                sprite->mWidth = 0;
                sprite->mHeight = 0;
            }
            (*age)++;
            age++;
            point++;
            before++;
            speed++;
            sprite++;
        }
    }
    self->mFrames--;
    if (self->mFrames < 0) {
        ActorEnd(self);
    }
    self->mBefore = self->mPlace;
}

static void SparkTrailEnd(SparkTrail* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 SparkTrailSetPrim(SparkTrail* self, Prim* prim, Texture* texture) {
    Matrix matrix;
    Vec4 place;
    Vec4* point;
    s32* age;
    PrimSprite* sprite;
    s32 i, j;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    TransformSet(self->mOwner);
    TransformMove(&sBehind);
    TransformGet2(&matrix);
    place = matrix.mRow[3];
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    age = self->mAges;
    for (i = 0; i < kRows; i++) {
        for (j = 0; j < kRowSparks; j++) {
            *point = place;
            *age = -(Random() & 0x7F);
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x1000;
            sprite->r = 12;
            sprite->g = 12;
            sprite->b = 12;
            sprite->a = 0;
            point++;
            age++;
            sprite++;
        }
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kSparks * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kSparks * sizeof(PrimSprite));
    return 1;
}

static s32 SparkTrailInit(SparkTrail* self) {
    Matrix matrix;
    Prim* prim;
    Texture* texture;

    TransformSet(self->mOwner);
    TransformMove(&sBehind);
    TransformGet2(&matrix);
    self->mBefore = matrix.mRow[3];
    prim = self->mPrim = PrimNew(kPrimSpritesTurned | kPrimTextured | kPrimBlended, kRows, kRowSparks, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0x98909E);
    SparkTrailSetPrim(self, prim, texture);
    prim->mFlags |= 0xE000;
    return 0;
}

void* NewSparkTrail(Matrix* owner, s32 frames) {
    SparkTrail* self = ActorNew(6, kActorNoLowMemory, sizeof(SparkTrail), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SparkTrailUpdate, (ActorFunc)SparkTrailEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mOwner = owner;
        self->mFrames = frames;
        self->mLength = frames;
        if (SparkTrailInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
