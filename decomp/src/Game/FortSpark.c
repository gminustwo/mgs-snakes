#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Game/BoxGround.h"
#include "Game/FortSpark.h"
#include "Game/PrimMake.h"
#include "Game/PutTools.h"
#include "Sdk/MTX.h"

/* Sparks that fall, bounce and light the floor (Game/FortSpark.h). */

enum { kCorners = 4 };

typedef struct FortSpark {
    Actor mActor;                   /* 0x00 */
    Prim* mSparks;                  /* 0x30  sprites */
    Prim* mLights;                  /* 0x34  squares on the floor */
    Vec4* mSpeeds;                  /* 0x38  w: frames until it begins, below 0: it lies still and fades */
    s16 mTime;                      /* 0x3C */
    s16 mCount;                     /* 0x3E */
    s32 x40_;
    s32 mFreeTime;                  /* 0x44  frames in which nothing stops them */
    CollideBox* mBoxes;             /* 0x48 */
} FortSpark;
CHECK_SIZEOF(FortSpark, 0x4C);

static Vec4 sCorners[kCorners] = {
    {-1.0f, 0.0f, 1.0f, 1.0f}, {-1.0f, 0.0f, -1.0f, 1.0f}, {1.0f, 0.0f, 1.0f, 1.0f}, {1.0f, 0.0f, -1.0f, 1.0f}};

/* The light on the floor. */
static void SparkPlaceLight(Vec4* points, PrimVertex* vertices, s32 alpha) {
    f32 size = 210.0f * alpha;
    s32 dim = alpha / 4;
    Vec4* point;
    s32 i = kCorners;

    while (--i >= 0) {
        point = &points[i];
        PSVEC4Scale(&sCorners[i], point, size / 128.0f);
        PSVEC4Add(point, &lbl_805814D8, point);
        point->w = 1.0f;
        vertices[i].a = dim;
    }
}

static Vec4 sBounce = {1.38f, 1.38f, 1.38f, 0.0f};
static Vec4 sSize = {30.0f, 30.0f, 30.0f, 0.0f};

/* 1: it has come to rest. */
static s32 SparkMove(FortSpark* self, Vec4* speed, Vec4* at, Vec4* corners, PrimVertex* vertices, s32 alpha) {
    CollideBox* floor = NULL;
    s32 isStill = 0;

    speed->y -= 4.0f;
    if (self->mFreeTime == 0) {
        isStill = fn_7F32A51C(self->mBoxes, at, speed, &sBounce, &sSize) & 1;
    }
    if (isStill != 0) {
        speed->x *= 0.9f;
        speed->z *= 0.9f;
        if ((s32)speed->x == 0 && (s32)speed->z == 0 && (s32)(speed->y / 4.0f) == 0) {
            isStill = 1;
        } else {
            isStill = 0;
        }
    } else {
        PSVEC4Add(at, speed, at);
    }
    if (self->mFreeTime == 0) {
        floor = fn_7F33AF4C(self->mBoxes, at, NULL, 500.0f, 0.0f);
    }
    if (floor != NULL) {
        alpha = lbl_805814E8 <= 0.0f ? alpha : lbl_805814E8 >= 1.0f ? 0 : (s32)((1.0f - lbl_805814E8) * alpha);
    } else {
        alpha = 0;
    }
    SparkPlaceLight(corners, vertices, alpha);
    return isStill;
}

static void SparkUpdate(FortSpark* self) {
    Vec4* points;
    Vec4* oldPoints;
    Vec4* corners;
    Vec4* oldCorners;
    PrimVertex* vertices;
    PrimSprite* sprite;
    PrimSprite* oldSprite;
    Vec4* speed;
    s32 i;
    s32 left = 0;
    Prim* sparks = self->mSparks;
    Prim* lights = self->mLights;

    oldPoints = sparks->mPoints[sparks->mBuffer];
    oldSprite = sparks->mVertices[sparks->mBuffer];
    oldCorners = lights->mPoints[lights->mBuffer];
    sparks->mBuffer ^= 1;
    lights->mBuffer ^= 1;
    points = sparks->mPoints[sparks->mBuffer];
    sprite = sparks->mVertices[sparks->mBuffer];
    corners = lights->mPoints[lights->mBuffer];
    vertices = lights->mVertices[lights->mBuffer];
    speed = self->mSpeeds;
    if (self->mFreeTime > 0) {
        self->mFreeTime--;
    }
    i = self->mCount;
    while (--i >= 0) {
        if (speed->w > 0.0f) {
            left++;
            speed->w -= 1.0f;
        } else if (speed->w < 0.0f) {
            u8 before = sprite->a = oldSprite->a;

            left += before;
            if (before != 0) {
                s32 alpha;

                *points = *oldPoints;
                *corners = *oldCorners;
                alpha = oldSprite->a - (Random() & 0xF);
                alpha = alpha > 0 ? alpha : 0;
                sprite->a = alpha;
                vertices[0].a = vertices[1].a = vertices[2].a = vertices[3].a = alpha / 4;
            }
        } else {
            *points = *oldPoints;
            left++;
            sprite->a = (Random() & 0x7F) | 0x80;
            if (SparkMove(self, speed, points, corners, vertices, sprite->a) != 0) {
                speed->w = -1.0f;
            }
        }
        points++;
        oldPoints++;
        sprite++;
        oldSprite++;
        corners += kCorners;
        oldCorners += kCorners;
        vertices += kCorners;
        speed++;
    }
    if (self->mTime > 0) {
        self->mTime--;
    }
    if (left == 0 || self->mTime == 0) {
        ActorEnd(self);
    }
}

static void SparkEnd(FortSpark* self) {
    if (self->mSparks != NULL) {
        PrimDelete(self->mSparks);
    }
    if (self->mLights != NULL) {
        PrimDelete(self->mLights);
    }
    if (self->mSpeeds != NULL) {
        GV_FreeMemory(self->mSpeeds);
    }
}

static s32 sCounts[3] = {8, 16, 6};
static u32 sColors[3] = {0x7F7F7F, 0x7F7F7F, 0x7F7F7F};

static s32 SparkInit(FortSpark* self, const Vec4* at, const Vec4* way, CollideBox* boxes, s32 kind) {
    f32 length;
    s32 i;

    self->mFreeTime = 15;
    self->mTime = 600;
    self->mBoxes = boxes;
    self->mCount = sCounts[kind];
    if ((self->mSparks = fn_7F33B934(self->mCount, NameHash("svc_bonbori"), 0x48, 30.0f, sColors[kind])) == NULL) {
        return Complain("No Prim(no memory) : NewFortSpark\n");
    }
    if ((self->mLights = fn_7F33BF18(self->mCount, NameHash("drop01_alp2_mod1021"), 0x49, 0xFFFFFF)) == NULL) {
        return Complain("No Prim(no memory) : NewFortSpark\n");
    }
    if ((self->mSpeeds = GV_AllocMemory(self->mCount * sizeof(Vec4))) == NULL) {
        return Complain("Cannot GV_Malloc(no memory) : NewFortSpark\n");
    }
    length = sqrtf(PSVECDotProduct(way, way));
    i = self->mCount;
    while (--i >= 0) {
        self->mSpeeds[i] = *way;
        switch (kind) {
        case kSparkFlies:
            self->mSpeeds[i].x += length * (0.3f * RandomBothWays());
            self->mSpeeds[i].y += length * (0.3f * RandomBothWays());
            self->mSpeeds[i].z += length * (0.3f * RandomBothWays());
            self->mSpeeds[i].w = (u32)Random() & 7;
            break;
        case kSparkFollows:
            self->mSpeeds[i].x *= 0.3f * RandomBothWays() + 1.0f;
            self->mSpeeds[i].y *= 0.3f * RandomBothWays() + 1.0f;
            self->mSpeeds[i].z *= 0.3f * RandomBothWays() + 1.0f;
            self->mSpeeds[i].w = i * (((u32)Random() & 3) + 1);
            break;
        case kSparkDrops:
            self->mSpeeds[i].x = 5.0f * RandomBothWays();
            self->mSpeeds[i].y = 5.0f * Random01();
            self->mSpeeds[i].z = 5.0f * RandomBothWays();
            self->mSpeeds[i].w = i / 4 * (((u32)Random() & 7) + 8);
            break;
        }
        self->mSparks->mPoints[0][i] = *at;
        self->mSparks->mPoints[1][i] = *at;
    }
    return 0;
}

void* NewFortSpark(const Vec4* at, const Vec4* way, CollideBox* boxes, s32 kind) {
    FortSpark* self = ActorNew(6, 0x2000, sizeof(FortSpark), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SparkUpdate, (ActorFunc)SparkEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SparkInit(self, at, way, boxes, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
