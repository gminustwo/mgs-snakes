#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/AxisTurn.h"
#include "Game/HexTiles.h"
#include "Runtime/String.h"

enum { kTiles = 7, kFillPoints = 6, kEdgePoints = 7 };

/* 0 to n - 1; rand gives 15 bits */
#define RANDOM(n) ((u32)(rand() * (n)) >> 15)

#define SIN60 0.8660254f

typedef struct HexTiles {
    Actor mActor;                   /* 0x000 */
    s32 mMap;                       /* 0x030  gCurrentMap when it was made */
    Matrix mMatrix;                 /* 0x034 */
    f32 mSpeed;                     /* 0x074 */
    Prim* mFill;                    /* 0x078 */
    Prim* mEdges;                   /* 0x07C */
    Vec4 mSteps[kTiles];            /* 0x080  a frame */
    Matrix mTiles[kTiles];          /* 0x0F0 */
    Matrix mTurns[kTiles];          /* 0x2B0  a frame */
    s32 mTime;                      /* 0x470  up to 20 */
} HexTiles;
CHECK_SIZEOF(HexTiles, 0x474);

/* A tile as a strip, and its edge as a line. */
static Vec4 sFill[kFillPoints] = {
    {1.0f, 0.0f, 0.0f, 1.0f},
    {0.5f, 0.0f, SIN60, 1.0f},
    {0.5f, 0.0f, -SIN60, 1.0f},
    {-0.5f, 0.0f, SIN60, 1.0f},
    {-0.5f, 0.0f, -SIN60, 1.0f},
    {-1.0f, 0.0f, 0.0f, 1.0f}
};
static Vec4 sEdge[kEdgePoints] = {
    {1.0f, 0.0f, 0.0f, 1.0f},
    {0.5f, 0.0f, SIN60, 1.0f},
    {-0.5f, 0.0f, SIN60, 1.0f},
    {-1.0f, 0.0f, 0.0f, 1.0f},
    {-0.5f, 0.0f, -SIN60, 1.0f},
    {0.5f, 0.0f, -SIN60, 1.0f},
    {1.0f, 0.0f, 0.0f, 1.0f}
};
/* where the tiles are, one in the middle and six around it */
static Vec4 sPlaces[kTiles] = {
    {0.0f, 0.0f, 0.0f, 1.0f},
    {1.5f, 0.0f, SIN60, 1.0f},
    {1.5f, 0.0f, -SIN60, 1.0f},
    {0.0f, 0.0f, 2.0f * SIN60, 1.0f},
    {0.0f, 0.0f, -2.0f * SIN60, 1.0f},
    {-1.5f, 0.0f, SIN60, 1.0f},
    {-1.5f, 0.0f, -SIN60, 1.0f}
};

static void HexTilesPlace(HexTiles* self) {
    s32 i;
    Vec4* step;
    Matrix* tile = self->mTiles;
    Matrix* turn = self->mTurns;
    s32 k;

    for (i = 0; i < kTiles; i++) {
        Vec4 axis;

        PSMTX44Identity(tile);
        tile->mRow[0].x = 200.0f;
        tile->mRow[1].y = 200.0f;
        tile->mRow[2].z = 200.0f;
        PSVEC4Scale(&sPlaces[i], &tile->mRow[3], 200.0f);
        PSMTX44Identity(turn);
        axis.x = (s32)(RANDOM(256) - 128);
        axis.y = (s32)(RANDOM(256) - 128);
        axis.z = (s32)(RANDOM(256) - 128);
        VecNormalize(&axis, &axis);
        MatrixAboutAxis(turn, &axis, TurnToRadians(RANDOM(256) - 128));
        tile++;
        turn++;
    }
    step = self->mSteps;
    for (k = 0; k < kTiles; k++) {
        step->x = (s32)(RANDOM(70) - 35);
        step->z = (s32)(RANDOM(70) - 35);
        step->y = (s32)(RANDOM(100) + 50);
        step->w = 0.0f;
        PSVEC4Scale(step, step, self->mSpeed);
        step++;
    }
}

/* The game copies 0 bytes of the vertices: the second buffer keeps what was in it, here and for the edges. */
static void HexTilesMakeFill(HexTiles* self) {
    Prim* prim = self->mFill;
    Vec4* points = prim->mPoints[0];
    PrimVertex* vertex;
    s32 i, k;

    for (i = 0; i < kTiles; i++) {
        TransformSet(&self->mTiles[i]);
        TransformPoints(sFill, points, kFillPoints);
        points += kFillPoints;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kTiles * kFillPoints * sizeof(Vec4));
    vertex = prim->mVertices[0];
    for (i = 0; i < kTiles; i++) {
        for (k = 0; k < kFillPoints; k++) {
            vertex->mFlags = k < 2 ? 0x8FFF : 0xFFF;
            vertex->r = 0x50;
            vertex->g = 0xA0;
            vertex->b = 0x80;
            vertex->a = 0x30;
            vertex++;
        }
    }
    memcpy(prim->mVertices[1], prim->mVertices[0], 0);
}

static void HexTilesMakeEdges(HexTiles* self) {
    Prim* prim = self->mEdges;
    Vec4* points = prim->mPoints[0];
    PrimVertex* vertex;
    s32 i, k;

    for (i = 0; i < kTiles; i++) {
        TransformSet(&self->mTiles[i]);
        TransformPoints(sEdge, points, kEdgePoints);
        points += kEdgePoints;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kTiles * kEdgePoints * sizeof(Vec4));
    vertex = prim->mVertices[0];
    for (i = 0; i < kTiles; i++) {
        for (k = 0; k < kEdgePoints; k++) {
            vertex->mFlags = k == 0 ? 0x8FFF : 0xFFF;
            vertex->r = 0x50;
            vertex->g = 0xA0;
            vertex->b = 0x80;
            vertex->a = 0x30;
            vertex++;
        }
    }
    memcpy(prim->mVertices[1], prim->mVertices[0], 0);
}

static void HexTilesUpdate(HexTiles* self) {
    Matrix* tile;
    s32 i;
    Vec4* step;
    Prim* prim;
    Vec4* points;
    PrimVertex* vertex;
    Matrix* turn;
    s32 alpha;

    gCurrentMap = self->mMap;
    tile = self->mTiles;
    turn = self->mTurns;
    step = self->mSteps;
    for (i = 0; i < kTiles; tile++, i++, turn++, step++) {
        PSMTX44Concat(turn, tile, tile);
        PSVEC4Add(&tile->mRow[3], step, &tile->mRow[3]);
        step->y -= 10.0f;
        if (tile->mRow[3].y < 0.0f) {
            step->y = -step->y;
            PSVEC4Scale(step, step, 0.5f);
        }
    }
    prim = self->mFill;
    prim->mFlags &= ~0x3000;
    prim->mBuffer ^= 1;
    points = prim->mPoints[prim->mBuffer];
    tile = self->mTiles;
    for (i = 0; i < kTiles; i++, points += kFillPoints, tile++) {
        TransformSet(tile);
        TransformPoints(sFill, points, kFillPoints);
    }
    vertex = prim->mVertices[prim->mBuffer];
    alpha = 24.0f * (1.0f - self->mTime / 20.0f);
    if (alpha < 0) {
        alpha = 0;
    }
    for (i = 0; i < kTiles; i++) {
        vertex[0].a = alpha;
        vertex[1].a = alpha;
        vertex[2].a = alpha;
        vertex[3].a = alpha;
        vertex[4].a = alpha;
        vertex[5].a = alpha;
        vertex += kFillPoints;
    }
    prim = self->mEdges;
    prim->mFlags &= ~0x3000;
    prim->mBuffer ^= 1;
    points = prim->mPoints[prim->mBuffer];
    tile = self->mTiles;
    for (i = 0; i < kTiles; i++, points += kEdgePoints, tile++) {
        TransformSet(tile);
        TransformPoints(sEdge, points, kEdgePoints);
    }
    vertex = prim->mVertices[prim->mBuffer];
    alpha = 48.0f * (1.0f - self->mTime / 20.0f);
    if (alpha < 0) {
        alpha = 0;
    }
    for (i = 0; i < kTiles; i++) {
        vertex[0].a = alpha;
        vertex[1].a = alpha;
        vertex[2].a = alpha;
        vertex[3].a = alpha;
        vertex[4].a = alpha;
        vertex[5].a = alpha;
        vertex[6].a = alpha;
        vertex += kEdgePoints;
    }
    self->mTime++;
    if (self->mTime > 20) {
        ActorEnd(self);
    }
}

static void HexTilesEnd(HexTiles* self) {
    if (self->mFill != NULL) {
        PrimHide(self->mFill);
        PrimFree(self->mFill);
    }
    if (self->mEdges != NULL) {
        PrimHide(self->mEdges);
        PrimFree(self->mEdges);
    }
}

static s32 HexTilesInit(HexTiles* self, const Matrix* at, f32 speed) {
    Prim* prim;

    self->mMap = gCurrentMap;
    self->mMatrix = *at;
    self->mSpeed = speed;
    prim = PrimNew(0x80002, 1, kTiles * kFillPoints, 0);
    self->mFill = prim;
    if (prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0x3000;
    prim->mAlpha = 0x48;
    MatrixTurned(&self->mMatrix, &prim->mMatrix);
    prim = PrimNew(0x80001, 1, kTiles * kEdgePoints, 0);
    self->mEdges = prim;
    if (prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0x3000;
    prim->mAlpha = 0x48;
    MatrixTurned(&self->mMatrix, &prim->mMatrix);
    HexTilesPlace(self);
    HexTilesMakeFill(self);
    HexTilesMakeEdges(self);
    return 0;
}

void* NewHexTiles(const Matrix* at, f32 speed) {
    HexTiles* self = ActorNew(9, 0x2000, sizeof(HexTiles), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)HexTilesUpdate, (ActorFunc)HexTilesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (HexTilesInit(self, at, speed) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
