#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/HitEffects.h"
#include "Game/JeepSnake.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Sparks: up to 256 short lines that fly off from a place, fall and go out. */

enum { kMostSparks = 256 };

/* how the directions are found */
enum {
    kFromPlace = 1,                 /* turned between two angles, whatever stands there */
    kFromMatrix = 2,                /* the same, turned with a matrix */
    kFromMatrixWrapped = 3          /* the same, with all angles brought to 0 to 4095 */
};

typedef struct SparkLines {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    s32 mCount;                     /* 0x34 */
    f32 mLength;                    /* 0x38  how much of a frame's way a line covers */
    f32 mFall;                      /* 0x3C  mm a frame, each frame */
    f32 mLeft;                      /* 0x40  frames */
    f32 mFrames;                    /* 0x44 */
    u8 mIsLiquids;                  /* 0x48  not of what flies by in the jeep chase (a guess) */
    Vec4 mColor;                    /* 0x4C  0 to 255; w isn't used */
    Vec4 mWays[1];                  /* 0x5C  mm a frame; mCount of them */
} SparkLines;
CHECK_OFFSETOF(SparkLines, mWays, 0x5C);

static void SparkLinesMove(SparkLines* self) {
    Angles* step = JeepRoadStep();
    Vec4* point = self->mPrim->mPoints[self->mPrim->mBuffer];
    Vec4* way = self->mWays;
    s32 count = self->mCount;
    f32 length = 2.0f * self->mLength;
    s32 i;

    for (i = 0; i < count; i++) {
        Vec4 by;

        way->y -= self->mFall * lbl_7F47E5D0;
        PSVEC4Scale(way, &by, lbl_7F47E5D0);
        PSVEC4Add(point, &by, point);
        point[1].x = point->x - way->x * length;
        point[1].y = point->y - way->y * length;
        point[1].z = point->z - way->z * length;
        if (JeepSnakeIsThere() && !(self->mIsLiquids & 1)) {
            point[0].x += step->x;
            point[0].y += step->y;
            point[0].z += step->z;
            point[1].x += step->x;
            point[1].y += step->y;
            point[1].z += step->z;
        }
        point[0].w = 1.0f;
        point[1].w = 1.0f;
        point += 2;
        way++;
    }
}

static void SparkLinesUpdate(SparkLines* self) {
    s16 r;
    f32 left;
    Prim* prim;
    s16 g, b;
    PrimVertex* vertex;
    s32 size, i;

    self->mLeft -= lbl_7F47E5D0;
    left = self->mLeft;
    if (left <= 0.0f) {
        self->mPrim->mFlags |= 0x3000;
        ActorEnd(self);
        return;
    }
    self->mPrim->mFlags &= ~0x3000;
    prim = self->mPrim;
    PrimUseTexture(prim, gTextureSet);
    size = self->mCount * (2 * sizeof(Vec4));
    prim->mBuffer ^= 1;
    memcpy(prim->mPoints[prim->mBuffer], prim->mPoints[1 - prim->mBuffer], size);
    SparkLinesMove(self);
    left /= self->mFrames;
    vertex = prim->mVertices[prim->mBuffer];
    r = (s32)(self->mColor.x * left);
    g = (s32)(self->mColor.y * left);
    b = (s32)(self->mColor.z * left);
    for (i = 0; i < self->mCount; i++) {
        vertex->r = r;
        vertex->g = g;
        vertex->b = b;
        vertex += 2;
    }
}

static void SparkLinesEnd(SparkLines* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static void SparkLinesMakeVertices(SparkLines* self, Texture* texture) {
    PrimVertex* vertex = self->mPrim->mVertices[0];
    s32 i;

    for (i = self->mCount; i > 0; i--) {
        vertex[0].u = 0;
        vertex[0].v = 0;
        vertex[0].q = 0x1000;
        vertex[0].mFlags = 0x8FFF;
        vertex[0].r = self->mColor.x;
        vertex[0].g = self->mColor.y;
        vertex[0].b = self->mColor.z;
        vertex[0].a = 0x80;
        vertex[1].u = 0x1000;
        vertex[1].v = 0x1000;
        vertex[1].q = 0x1000;
        vertex[1].mFlags = 0xFFF;
        vertex[1].r = 0;
        vertex[1].g = 0;
        vertex[1].b = 0;
        vertex[1].a = 0x80;
        vertex += 2;
    }
}

static void SparkLinesFromPlace(SparkLines* self, Vec4* at, Angles* from, Angles* range, f32 speed, f32 faster) {
    Vec4* point = self->mPrim->mPoints[0];
    Vec4* way = self->mWays;
    s32 i;
    s32 count = self->mCount;
    f32 length = self->mLength;

    for (i = 0; i < count; i++) {
        Angles turn;

        if (range->x == 0) {
            range->x = 1;
        }
        turn.x = from->x + (u32)Random() % range->x;
        if (range->y == 0) {
            range->y = 1;
        }
        turn.y = from->y + (u32)Random() % range->y;
        if (range->z == 0) {
            range->z = 1;
        }
        turn.z = from->z + (u32)Random() % range->z;
        TransformMake(&lbl_7F493220, &turn);
        way->x = 0.0f;
        way->y = 0.0f;
        way->z = faster * Random01() + speed;
        way->w = 1.0f;
        TransformDirections(way, way, 1);
        PSVEC4Add(way, at, point);
        point[0].w = 1.0f;
        point[1].x = point->x - way->x * length;
        point[1].y = point->y - way->y * length;
        point[1].z = point->z - way->z * length;
        point[1].w = 1.0f;
        point += 2;
        way++;
    }
}

static void SparkLinesFromMatrix(SparkLines* self, Matrix* at, Angles* from, Angles* range, f32 speed, f32 faster) {
    Vec4* point = self->mPrim->mPoints[0];
    Vec4* way = self->mWays;
    s32 i;
    s32 count = self->mCount;
    f32 length = self->mLength;

    for (i = 0; i < count; i++) {
        Angles turn;

        if (range->x == 0) {
            range->x = 1;
        }
        turn.x = from->x + (u32)Random() % range->x;
        if (range->y == 0) {
            range->y = 1;
        }
        turn.y = from->y + (u32)Random() % range->y;
        if (range->z == 0) {
            range->z = 1;
        }
        turn.z = from->z + (u32)Random() % range->z;
        TransformSet(at);
        TransformTurn(&turn);
        way->x = 0.0f;
        way->y = 0.0f;
        way->z = faster * Random01() + speed;
        way->w = 1.0f;
        TransformDirections(way, way, 1);
        PSVEC4Add(way, &at->mRow[3], point);
        point[0].w = 1.0f;
        point[1].x = point->x - way->x * length;
        point[1].y = point->y - way->y * length;
        point[1].z = point->z - way->z * length;
        point[1].w = 1.0f;
        point += 2;
        way++;
    }
}

static void SparkLinesFromMatrixWrapped(SparkLines* self, Matrix* at, Angles* from, Angles* range, f32 speed, f32 faster) {
    Vec4* point = self->mPrim->mPoints[0];
    Vec4* way = self->mWays;
    s32 i;
    s32 count = self->mCount;
    f32 length = self->mLength;

    from->x = from->x + 0x1000;
    if (from->x >= 0x1000) {
        from->x -= 0x1000;
    }
    from->y = from->y + 0x1000;
    if (from->y >= 0x1000) {
        from->y -= 0x1000;
    }
    from->z = from->z + 0x1000;
    if (from->z >= 0x1000) {
        from->z -= 0x1000;
    }
    if (range->x == 0) {
        range->x = 1;
    }
    if (range->y == 0) {
        range->y = 1;
    }
    if (range->z == 0) {
        range->z = 1;
    }
    for (i = 0; i < count; i++) {
        Angles turn;

        turn.x = from->x + (u32)Random() % range->x;
        if (turn.x >= 0x1000) {
            turn.x -= 0x1000;
        }
        turn.y = from->y + (u32)Random() % range->y;
        if (turn.y >= 0x1000) {
            turn.y -= 0x1000;
        }
        turn.z = from->z + (u32)Random() % range->z;
        if (turn.z >= 0x1000) {
            turn.z -= 0x1000;
        }
        TransformSet(at);
        TransformTurn(&turn);
        way->x = 0.0f;
        way->y = 0.0f;
        way->z = faster * Random01() + speed;
        way->w = 1.0f;
        TransformDirections(way, way, 1);
        PSVEC4Add(way, &at->mRow[3], point);
        point[0].w = 1.0f;
        point[1].x = point->x - way->x * length;
        point[1].y = point->y - way->y * length;
        point[1].z = point->z - way->z * length;
        point[1].w = 1.0f;
        point += 2;
        way++;
    }
}

static s32 SparkLinesInit(SparkLines* self, Vec4* at, Angles* from, Angles* range, s32 kind, Matrix* matrix, f32 speed, f32 faster) {
    Prim* prim;
    Texture* texture;
    s32 count = self->mCount;

    prim = self->mPrim = PrimNew(kPrimHidden << kChannelOverlay | kPrimBlended | kPrimBlended2 | kPrimTextured | kPrimLines, count, 2, 0);
    if (prim == NULL) {
        return -1;
    }
    self->mPrim->mFlags |= 0x3000;
    switch (kind) {
    case kFromPlace:
        SparkLinesFromPlace(self, at, from, range, speed, faster);
        break;
    case kFromMatrix:
        SparkLinesFromMatrix(self, matrix, from, range, speed, faster);
        break;
    case kFromMatrixWrapped:
        SparkLinesFromMatrixWrapped(self, matrix, from, range, speed, faster);
        break;
    }
    count *= 2;
    memcpy(prim->mPoints[1], prim->mPoints[0], count * sizeof(Vec4));
    texture = TextureFind(0x837D98);
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    SparkLinesMakeVertices(self, texture);
    memcpy(prim->mVertices[1], prim->mVertices[0], count * sizeof(PrimVertex));
    self->mIsLiquids = lbl_805803C0 != 0;
    if (lbl_805803C0 != 0) {
        self->mLeft = 30.0f;
    }
    return 0;
}

#define MAKE_SPARKS(at, kind, matrix)                                                                               \
    SparkLines* self;                                                                                               \
                                                                                                                    \
    if (count > kMostSparks) {                                                                                      \
        count = kMostSparks;                                                                                        \
    }                                                                                                               \
    self = ActorNew(8, kActorNoLowMemory, count * sizeof(Vec4) + (sizeof(SparkLines) - sizeof(Vec4)), 0);           \
    if (self != NULL) {                                                                                             \
        ActorSetFuncs(self, (ActorFunc)SparkLinesUpdate, (ActorFunc)SparkLinesEnd);                                 \
        self->mActor.mFlags |= 0x80;                                                                                \
        self->mActor.mSibling = NULL;                                                                               \
        self->mActor.mOwner = NULL;                                                                                 \
        self->mActor.mChild = NULL;                                                                                 \
        self->mActor.mMessage = ActorDefaultMessage;                                                                \
        self->mCount = count;                                                                                       \
        self->mFrames = self->mLeft = frames;                                                                       \
        self->mLength = length;                                                                                     \
        self->mColor.x = color->x;                                                                                  \
        self->mColor.y = color->y;                                                                                  \
        self->mColor.z = color->z;                                                                                  \
        self->mColor.w = color->w;                                                                                  \
        self->mFall = fall;                                                                                         \
        if (SparkLinesInit(self, at, from, range, kind, matrix, speed, faster) < 0) {                               \
            ActorEnd(self);                                                                                         \
            return NULL;                                                                                            \
        }                                                                                                           \
    }                                                                                                               \
    return self

void* fn_7F1D49C8(s32 count, Vec4* at, Angles* from, Angles* range, f32 speed, f32 faster, f32 fall, f32 length, const Vec4* color,
                  s32 frames) {
    MAKE_SPARKS(at, kFromPlace, NULL);
}

void* fn_7F1D4B50(s32 count, const Matrix* at, Angles* from, Angles* range, f32 speed, f32 faster, f32 fall, f32 length, const Vec4* color,
                  s32 frames) {
    MAKE_SPARKS(NULL, kFromMatrix, (Matrix*)at);
}

void* fn_7F1D4CD8(s32 count, Matrix* at, Angles* from, Angles* range, const Vec4* color, s32 frames, f32 speed, f32 faster, f32 fall,
                  f32 length) {
    MAKE_SPARKS(NULL, kFromMatrixWrapped, at);
}
