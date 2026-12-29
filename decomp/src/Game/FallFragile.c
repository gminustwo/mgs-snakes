#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/NameHash.h"
#include "Engine/ObjectDraw.h"
#include "Game/FallFragile.h"
#include "Game/PrimMake.h"
#include "Game/PutTools.h"

/* Small shreds that come loose one after another and fall: each a square, long or short. */

enum { kCorners = 4 };

typedef struct Fragile {
    Vec4 mPlace;                    /* 0x00 */
    s16 mTurnX, mTurnY;             /* 0x10  65536 is a full turn */
    s16 mSpinX, mSpinY;             /* 0x14 */
    f32 mFall;                      /* 0x18 */
    f32 mGravity;                   /* 0x1C */
    f32 mScale;                     /* 0x20 */
    Vec4* mCorners;                 /* 0x24 */
    s16 mAlpha;                     /* 0x28  0: not there */
    s16 mWait;                      /* 0x2A  frames until it comes loose */
} Fragile;
CHECK_SIZEOF(Fragile, 0x2C);

typedef struct FallFragile {
    ActorListEnd mActor;            /* 0x00  as much as an actor that has no owner needs */
    Prim* mPrim;                    /* 0x20 */
    Fragile* mPieces;               /* 0x24 */
    s16 mCount;                     /* 0x28 */
    s16 mTime;                      /* 0x2A  until they fade */
} FallFragile;
CHECK_SIZEOF(FallFragile, 0x2C);

static Vec4 sLongCorners[kCorners] = { { -5.0f, 0.0f, 50.0f, 1.0f }, { 5.0f, 0.0f, 50.0f, 1.0f }, { -5.0f, 0.0f, -50.0f, 1.0f }, { 5.0f, 0.0f, -50.0f, 1.0f } };
static Vec4 sShortCorners[kCorners] = { { -5.0f, 0.0f, 10.0f, 1.0f }, { 10.0f, 0.0f, 10.0f, 1.0f }, { -10.0f, 0.0f, -10.0f, 1.0f }, { 5.0f, 0.0f, -10.0f, 1.0f } };

/* The light isn't looked at. */
static void FragilePlace(Fragile* piece, Vec4* points, PrimVertex* vertices, Lighting* lighting) {
    s32 light, i;
    Matrix matrix;

    matrix.mRow[2].x = matrix.mRow[2].y = matrix.mRow[1].x = matrix.mRow[1].z = matrix.mRow[0].y = matrix.mRow[0].z = 0.0f;
    matrix.mRow[0].x = matrix.mRow[1].y = matrix.mRow[2].z = piece->mScale;
    MatrixTurnY(&kIdentity, &matrix, 3.1415927f * piece->mTurnY / 32768.0f);
    MatrixTurnX(&matrix, &matrix, 3.1415927f * piece->mTurnX / 32768.0f);
    *(Vec*)&matrix.mRow[3] = *(Vec*)&piece->mPlace;
    light = 120.0f * AbsF(matrix.mRow[1].y);
    i = kCorners;
    while (--i >= 0) {
        MatrixApply(&matrix, &piece->mCorners[i], &points[i]);
        vertices[i].r = vertices[i].g = vertices[i].b = light;
        vertices[i].a = piece->mAlpha;
    }
}

static void FallFragileEnd(FallFragile* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
    if (self->mPieces != NULL) {
        GV_FreeMemory(self->mPieces);
    }
}

static void FallFragileUpdate(FallFragile* self) {
    Lighting lighting;
    s32 i;
    Vec4* points;
    PrimVertex* vertices;
    Fragile* piece;
    s32 left = 0;

    self->mPrim->mBuffer ^= 1;
    points = self->mPrim->mPoints[self->mPrim->mBuffer];
    vertices = self->mPrim->mVertices[self->mPrim->mBuffer];
    LightsAt(&self->mPieces->mPlace, &lighting, NULL);
    piece = self->mPieces;
    i = self->mCount;
    while (--i >= 0) {
        if (piece->mWait > 0 && --piece->mWait == 0) {
            piece->mAlpha = 128;
        }
        if (piece->mAlpha > 0) {
            if (self->mTime <= 0) {
                piece->mAlpha--;
            }
            piece->mTurnY += piece->mSpinY;
            piece->mTurnX += piece->mSpinX;
            if (piece->mFall > -100.0f) {
                piece->mFall -= piece->mGravity;
            }
            piece->mPlace.y += piece->mFall;
            FragilePlace(piece, points, vertices, &lighting);
        }
        left |= piece->mAlpha | piece->mWait;
        piece++;
        vertices += kCorners;
        points += kCorners;
    }
    if (self->mTime > 0) {
        self->mTime--;
    }
    if (left == 0) {
        ActorEnd(self);
    }
}

static s32 FallFragileInit(FallFragile* self, Vec4* at, s32 count, s32 time, s32 gap, f32 spread) {
    s32 i;
    Lighting lighting;
    Vec4* points;
    PrimVertex* vertices;
    Fragile* piece;

    if ((self->mPrim = fn_7F33BF18(count, NameHash("for_lnr_sling"), 0x44, 0x707F7F)) == NULL) {
        return Complain("No Prim(no memory) : NewFallFragile\n");
    }
    if ((self->mPieces = GV_AllocMemory(count * sizeof(Fragile))) == NULL) {
        return Complain("No memory for <work->piece> : NewFallFragile\n");
    }
    points = self->mPrim->mPoints[self->mPrim->mBuffer];
    vertices = self->mPrim->mVertices[self->mPrim->mBuffer];
    LightsAt(at, &lighting, NULL);
    self->mTime = time;
    self->mCount = count;
    i = count;
    piece = self->mPieces;
    while (--i >= 0) {
        piece->mCorners = i & 1 ? sLongCorners : sShortCorners;
        piece->mTurnX = Random();
        piece->mTurnY = Random();
        piece->mSpinX = Random() & 0xFFF;
        piece->mSpinY = Random() & 0xFFF;
        piece->mWait = i * gap + (Random() & 3) + 1;
        piece->mGravity = 30.0f * Random01() + 1.0f;
        piece->mScale = RandomBothWays();
        piece->mAlpha = 0;
        piece->mPlace = *at;
        piece->mFall = 0.0f;
        piece->mPlace.x += spread * RandomBothWays();
        piece->mPlace.z += spread * RandomBothWays();
        FragilePlace(piece, points, vertices, &lighting);
        vertices += kCorners;
        points += kCorners;
        piece++;
    }
    return 0;
}

void* NewFallFragile(Vec4* at, s32 count, s32 time, s32 gap, f32 spread) {
    FallFragile* self = ActorNew(6, 0x2000, sizeof(FallFragile), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FallFragileUpdate, (ActorFunc)FallFragileEnd);
        if (FallFragileInit(self, at, count, time, gap, spread) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
