#include "Game/SparkSplash.h"
#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Sdk/MTX.h"

/* Orange sparks that spray out of a place, slow down, fall and go out: 64 short lines, each from where its spark was to where it is. */

enum { kRows = 2, kInRow = 32, kSparks = kRows * kInRow };
enum { kColorR = 0xFF, kColorG = 0x80, kColorB = 0x20 };

typedef struct SparkSplash {
    Actor mActor;                   /* 0x000 */
    Vec4 mWays[kSparks];            /* 0x030  mm a frame; w: its alpha, one less each frame */
    Prim* mPrim;                    /* 0x430 */
    s32 x434_;
    f32 mSpeed;                     /* 0x438  of the fastest */
    Matrix* mAt;                    /* 0x43C */
} SparkSplash;
CHECK_SIZEOF(SparkSplash, 0x440);

static void SparkSplashUpdate(SparkSplash* self) {
    s32 i, k;
    s32 gone;
    Vec4* way;
    Vec4* point;
    Vec4* before;
    PrimVertex* vertex;

    self->mPrim->mBuffer ^= 1;
    way = self->mWays;
    gone = 0;
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    before = self->mPrim->mPoints[1 - self->mPrim->mBuffer];
    vertex = self->mPrim->mVertices[self->mPrim->mBuffer];
    before++;
    for (i = 0; i < kRows; i++) {
        for (k = 0; k < kInRow; k++) {
            f32 alpha;

            point[0] = *before;
            way->w -= 1.0f;
            if (way->w <= 0.0f) {
                gone++;
                way->w = 0.0f;
            }
            alpha = (s32)way->w;
            vertex[0].a = alpha;
            vertex[1].a = alpha;
            vertex += 2;
            PSVEC4Add(before, way, &point[1]);
            point += 2;
            way->y += kGravity / 2.0f;
            PSVEC4Scale(way, way, 0.95f);
            before += 2;
            way++;
        }
    }
    if (gone == kSparks) {
        ActorEnd(self);
    }
}

static void SparkSplashEnd(SparkSplash* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static void SparkSplashMakePrim(SparkSplash* self, Prim* prim, Texture* texture, Matrix* at) {
    s32 i, k;
    Vec4* way;
    Vec4* point0;
    Vec4* point1;
    PrimVertex* vertex0;
    PrimVertex* vertex1;
    Vec4 up;
    Vec4 place;
    Angles turn;

    up.x = 0.0f;
    up.y = 1.0f;
    up.z = 0.0f;
    up.w = 0.0f;
    turn.z = 0;
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    way = self->mWays;
    place = at->mRow[3];
    self->mPrim->mBuffer = 0;
    vertex0 = prim->mVertices[0];
    vertex1 = prim->mVertices[1];
    point0 = prim->mPoints[0];
    point1 = prim->mPoints[1];
    for (i = 0; i < kRows; i++) {
        for (k = 0; k < kInRow; k++) {
            turn.x = (Random() & 0x7F) + 0x300;
            turn.y = Random() & 0xFFF;
            turn.z = 0;
            TransformSet(at);
            TransformTurn(&turn);
            TransformDirections(&up, way, 1);
            PSVEC4Scale(way, way, self->mSpeed * Random01());
            way->w = 32.0f * Random01() + 220.0f;
            PSVEC4Add(&place, way, point0);
            PSVEC4Add(point0, way, point1);
            way++;
            vertex0->u = vertex1->u = 0x1000;
            vertex0->v = vertex1->v = 0x1000;
            vertex0->mFlags = vertex1->mFlags = 0x8FFF;
            vertex0->q = vertex1->q = 0x1000;
            vertex0->r = vertex1->r = kColorR;
            vertex0->g = vertex1->g = kColorG;
            vertex0->b = vertex1->b = kColorB;
            vertex0->a = vertex1->a = 0;
            vertex0++;
            vertex1++;
            point0++;
            point1++;
            *point0++ = place;
            *point1++ = place;
            vertex0->u = vertex1->u = 0;
            vertex0->v = vertex1->v = 0;
            vertex0->mFlags = vertex1->mFlags = 0xFFF;
            vertex0->q = vertex1->q = 0x1000;
            vertex0->r = vertex1->r = kColorR;
            vertex0->g = vertex1->g = kColorG;
            vertex0->b = vertex1->b = kColorB;
            vertex0->a = vertex1->a = 0;
            vertex0++;
            vertex1++;
        }
    }
}

static s32 SparkSplashInit(SparkSplash* self) {
    Texture* texture = TextureFind(NameHash("blood_1bw_msk"));
    Prim* prim = self->mPrim = PrimNew(0x1B0001, kRows, kInRow * 2, 0);

    if (prim == NULL) {
        return -1;
    }
    SparkSplashMakePrim(self, prim, texture, self->mAt);
    prim->mFlags &= ~0x3000;
    PrimUseTexture(prim, gTextureSet);
    return 0;
}

void* NewSparkSplash(Matrix* at, f32 speed) {
    SparkSplash* self = ActorNew(6, kActorNoLowMemory, sizeof(SparkSplash), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SparkSplashUpdate, (ActorFunc)SparkSplashEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mSpeed = speed;
        self->mAt = at;
        if (SparkSplashInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
