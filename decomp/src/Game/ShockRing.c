#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"

/* A ring that spreads over the ground from where something heavy came down: 32 pieces of a band whose outer edge begins high and lies down
   while it grows. */

enum {
    kPieces = 32,
    kEdges = kPieces + 1            /* the first one again at the end */
};

typedef struct ShockRing {
    ActorListEnd mActor;            /* 0x00  as much as an actor that has no owner needs */
    s32 mMap;                       /* 0x20 */
    Prim* mPrim;                    /* 0x24 */
    Matrix mPlace;                  /* 0x28  only its last row counts */
    s32 mRadius;                    /* 0x68 */
    s32 mSpeed;                     /* 0x6C  slower by an eighth every frame */
    s32 mWidth;                     /* 0x70  of the band */
    s32 mTilt;                      /* 0x74  an angle: how steep the band stands */
    s32 mLife;                      /* 0x78  frames */
} ShockRing;
CHECK_SIZEOF(ShockRing, 0x7C);

/* What ShockRingPlace lays out in the scratchpad. */
typedef struct RingWork {
    Matrix mScale;                  /* 0x000 */
    Vec4 mInner[kEdges];            /* 0x040 */
    Vec4 mOuter[kEdges];            /* 0x250 */
} RingWork;
CHECK_OFFSETOF(RingWork, mOuter, 0x250);

static void ShockRingPlace(Vec4* points, s32 inner, s32 outer, s32 height) {
    Vec4* edge;
    RingWork* work = (RingWork*)gScratchpad;
    s32 x, z;
    s32 i;
    s32 angle;

    edge = work->mInner;
    for (angle = 0, i = kPieces; i > 0; i--, angle += 4096 / kPieces) {
        x = AngleCos(angle);
        z = AngleSin(angle);
        edge->x = x;
        edge->y = 4096.0f;
        edge->z = z;
        edge[kEdges] = edge[0];
        edge++;
    }
    edge[0] = work->mInner[0];
    edge[kEdges] = edge[0];

    work->mScale = lbl_7F471C90;
    work->mScale.mRow[0].x = inner / 4096.0f;
    work->mScale.mRow[2].z = inner / 4096.0f;
    work->mScale.mRow[1].y = 0.0f;
    TransformSet(&work->mScale);
    TransformDirections(work->mInner, work->mInner, kEdges);
    work->mScale.mRow[0].x = outer / 4096.0f;
    work->mScale.mRow[2].z = outer / 4096.0f;
    work->mScale.mRow[1].y = height / 4096.0f;
    TransformSet(&work->mScale);
    TransformDirections(work->mOuter, work->mOuter, kEdges);

    edge = work->mInner;
    for (i = 0; i < kPieces; i++) {
        points[3] = edge[0];
        points[3].w = 1.0f;
        points[2] = edge[1];
        points[2].w = 1.0f;
        points[1] = edge[kEdges];
        points[1].w = 1.0f;
        points[0] = edge[kEdges + 1];
        points[0].w = 1.0f;
        edge++;
        points += 4;
    }
}

/* One corner of a piece, in both buffers. */
#define CORNER(n, alpha, tu, tv, flags)                             \
    vertices1[n].r = vertices0[n].r = 255;                          \
    vertices1[n].g = vertices0[n].g = 255;                          \
    vertices1[n].b = vertices0[n].b = 255;                          \
    vertices1[n].a = vertices0[n].a = alpha;                        \
    vertices0[n].q = 4096;                                          \
    vertices1[n].q = 4096;                                          \
    vertices0[n].mFlags = flags;                                    \
    vertices1[n].mFlags = flags;                                    \
    vertices0[n].u = tu;                                            \
    vertices0[n].v = tv;                                            \
    vertices1[n].u = tu;                                            \
    vertices1[n].v = tv;                                            \
    points0[n].w = 1.0f;                                            \
    points1[n].w = 1.0f

static void ShockRingMakeVertices(Prim* prim, Texture* texture) {
    PrimVertex* vertices0 = prim->mVertices[0];
    PrimVertex* vertices1 = prim->mVertices[1];
    Vec4* points0 = prim->mPoints[0];
    Vec4* points1 = prim->mPoints[1];
    s32 i;

    for (i = 0; i < kPieces; i++) {
        CORNER(0, 128, 0, 0, 0x8FFF);
        CORNER(1, 255, 4096, 0, 0x8FFF);
        CORNER(2, 255, 4096, 4096, 0xFFF);
        CORNER(3, 255, 0, 4096, 0xFFF);
        vertices0 += 4;
        vertices1 += 4;
        points0 += 4;
        points1 += 4;
    }
}

static void ShockRingSetAlpha(Prim* prim, s32 alpha) {
    PrimVertex* vertices = prim->mVertices[prim->mBuffer];
    s32 i;

    for (i = 0; i < kPieces; i++) {
        vertices[0].a = alpha;
        vertices[1].a = alpha;
        vertices[2].a = alpha;
        vertices[3].a = alpha;
        vertices += 4;
    }
}

static void ShockRingMoveTo(Prim* prim, Matrix* place) {
    s32 i;
    Vec4* points = prim->mPoints[prim->mBuffer];
    Matrix matrix = kIdentity;

    matrix.mRow[3] = place->mRow[3];
    for (i = 0; i < kPieces; i++) {
        MatrixApply(&matrix, &points[0], &points[0]);
        MatrixApply(&matrix, &points[1], &points[1]);
        MatrixApply(&matrix, &points[2], &points[2]);
        MatrixApply(&matrix, &points[3], &points[3]);
        points += 4;
    }
}

static void ShockRingUpdate(ShockRing* self) {
    Prim* prim;
    s16 life;
    s32 height;
    s32 radius;
    Vec4* points;

    MapSetCurrent(self->mMap);
    self->mPrim->mBuffer ^= 1;
    if ((life = --self->mLife) <= 0) {
        ActorEnd(self);
        return;
    }
    prim = self->mPrim;
    radius = self->mRadius;
    points = self->mPrim->mPoints[self->mPrim->mBuffer];
    height = self->mWidth * AngleSin(self->mTilt) / 4096;
    ShockRingPlace(points, radius, radius + self->mWidth * AngleCos(self->mTilt) / 4096, height);
    self->mRadius += self->mSpeed;
    self->mSpeed -= self->mSpeed / 8;
    self->mTilt = EaseBy8(self->mTilt, 0);
    ShockRingMoveTo(self->mPrim, &self->mPlace);
    prim->mFlags &= ~(3 * kPrimHidden);
    ShockRingSetAlpha(prim, life * 8);
}

static void ShockRingEnd(ShockRing* self) {
    PrimDelete(self->mPrim);
}

static s32 ShockRingInit(ShockRing* self, Matrix* at, s32 size) {
    Prim* prim;
    Texture* texture;

    self->mMap = gCurrentMap;
    self->mTilt = 600;
    prim = self->mPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimStrip, kPieces, 4, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0x59D093);
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(self->mPrim, texture);
    self->mPrim->mAlpha = 0x44;
    ShockRingMakeVertices(self->mPrim, texture);
    prim->mFlags |= 3 * kPrimHidden;
    prim->mPriority = 1000;
    self->mPlace = *at;
    self->mLife = 16;
    return 0;
}

/* size: twice the radius it begins with */
void* fn_7F0CB0B0(Matrix* at, s32 size) {
    ShockRing* self = ActorNew(6, 0x2000, sizeof(ShockRing), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ShockRingUpdate, (ActorFunc)ShockRingEnd);
        self->mRadius = size / 2;
        self->mWidth = self->mSpeed = self->mRadius / 5;
        if (ShockRingInit(self, at, size) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* fn_7F0CB158(Matrix* at, s32 size, s32 width, s32 speed, s32 frames) {
    ShockRing* self = ActorNew(6, 0x2000, sizeof(ShockRing), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ShockRingUpdate, (ActorFunc)ShockRingEnd);
        self->mRadius = size / 2;
        self->mWidth = width;
        self->mSpeed = speed;
        if (ShockRingInit(self, at, size) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mLife = frames;
    }
    return self;
}
