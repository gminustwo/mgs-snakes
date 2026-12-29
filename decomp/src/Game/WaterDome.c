#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Transform.h"
#include "Game/WaterBlast.h"

/* A part of a ball that grows, turns and fades: nine arcs of nine points, joined by eight strips. */

enum { kArcs = 9, kArcPoints = 9, kStrips = kArcs - 1, kStripPoints = 2 * kArcPoints, kDomeFrames = 8 };

typedef struct WaterDome {
    Actor mActor;                   /* 0x00 */
    s32 mTime;                      /* 0x30  frames that are left */
    s32 mFrames;                    /* 0x34  of all */
    Prim* mPrim;                    /* 0x38 */
    Matrix mMatrix;                 /* 0x3C */
    f32 mTurnX, mTurnY;             /* 0x7C  a frame, radians */
    f32 mPhase;                     /* 0x84  its size goes by the cosine */
    f32 mPhaseStep;                 /* 0x88 */
    f32 mSize;                      /* 0x8C */
    f32 x90_;                       /* 0x90  not used here */
    f32 mFirstArc;                  /* 0x94  radians */
    f32 mArcs;                      /* 0x98  from there to the last one */
} WaterDome;
CHECK_SIZEOF(WaterDome, 0x9C);

#define kPi 3.1415937f

static f32 sCos[kArcPoints];        /* 8057DEC0  half a circle */
static f32 sSin[kArcPoints];        /* 8057DEF0 */

static void WaterDomeUpdate(WaterDome* self) {
    s32 color;
    f32 angle;
    Vec4* from;
    Prim* prim;
    PrimVertex* lowVertex;
    PrimVertex* highVertex;
    Matrix* matrix;
    Vec4* low;
    Vec4* high;
    s32 buffer;
    s32 i, alpha, k;
    Vec4* arc;
    f32* sine;
    f32* cosine;
    Vec4 place;
    f32 width, height, radius, part;

    part = cosf(self->mPhase);
    part *= part;
    part *= part;
    radius = 0.75f * self->mSize + 0.25f * self->mSize * part;
    self->mPhase += self->mPhaseStep;
    prim = self->mPrim;
    prim->mFlags &= ~0x3000;
    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    buffer = prim->mBuffer;
    matrix = (Matrix*)gScratchpad;
    *matrix = self->mMatrix;
    place = matrix->mRow[3];
    matrix->mRow[3] = lbl_7F493220;
    MatrixTurnX(matrix, matrix, self->mTurnX);
    MatrixTurnY(matrix, matrix, self->mTurnY);
    matrix->mRow[3] = place;
    TransformSet(matrix);
    self->mMatrix = *matrix;
    alpha = self->mTime * 64 / self->mFrames;
    color = self->mTime * 58 / self->mFrames + 32;
    lowVertex = prim->mVertices[buffer];
    highVertex = lowVertex + 1;
    low = prim->mPoints[buffer];
    high = low + 1;
    for (i = 0; i < kArcs; i++) {
        angle = self->mFirstArc + self->mArcs * i / 9.0f;
        height = radius * cosf(angle);
        width = radius * sinf(angle);
        arc = (Vec4*)gScratchpad;
        sine = sSin;
        cosine = sCos;
        for (k = 0; k < kArcPoints; k++) {
            arc->x = width * *sine++;
            arc->y = width * *cosine++;
            arc->z = height;
            arc++;
        }
        from = (Vec4*)gScratchpad;
        TransformPoints(from, from, kArcPoints);
        if (i == 0) {
            for (k = 0; k < kArcPoints; k++) {
                *low = *from++;
                low += 2;
                lowVertex->r = color;
                lowVertex->g = color;
                lowVertex->b = color;
                lowVertex->a = alpha;
                lowVertex += 2;
            }
        } else if (i == kArcs - 1) {
            for (k = 0; k < kArcPoints; k++) {
                *high = *from++;
                high += 2;
                highVertex->r = color;
                highVertex->g = color;
                highVertex->b = color;
                highVertex->a = alpha;
                highVertex += 2;
            }
        } else {
            for (k = 0; k < kArcPoints; k++) {
                *high = *from;
                high += 2;
                *low = *from++;
                low += 2;
                lowVertex->r = highVertex->r = color;
                lowVertex->g = highVertex->g = color;
                lowVertex->b = highVertex->b = color;
                lowVertex->a = highVertex->a = alpha;
                highVertex += 2;
                lowVertex += 2;
            }
        }
    }
    if (self->mTime-- <= 0) {
        ActorEnd(self);
    }
}


static void WaterDomeEnd(WaterDome* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static void WaterDomeMakePrim(WaterDome* self, Prim* prim, Texture* texture) {
    PrimVertex* vertex;
    Vec4* points2;
    s32 i;
    f32 step;
    f32* sine;
    f32 far;
    s32 k;
    f32 near;
    PrimVertex* vertex2;
    f32* cosine;
    s32 n;
    f32 angle;

    self->mFirstArc = kPi / 4.0f * Random01();
    self->mArcs = 0.75f * kPi * (0.2f * Random01() + 0.8f);
    sine = sSin;
    cosine = sCos;
    for (i = 0; i < kArcPoints; i++) {
        angle = kPi * i / 9.0f;
        *sine++ = sinf(angle);
        *cosine++ = cosf(angle);
    }
    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    points2 = prim->mPoints[1];
    MemClear(prim->mPoints[0], kStrips * kStripPoints * sizeof(Vec4));
    MemClear(points2, kStrips * kStripPoints * sizeof(Vec4));
    vertex = prim->mVertices[0];
    vertex2 = prim->mVertices[1];
    if (Random() >> 8 & 1) {
        step = 2.0f * texture->mScaleV / 16.0f;
        for (n = 0; n < kStrips; n++) {
            far = texture->mScaleU * n / 8.0f;
            near = 4096.0f * far;
            far = 4096.0f * (texture->mScaleU * (n + 1) / 8.0f);
            for (k = 0; k < kStripPoints; k++) {
                if (k & 1) {
                    vertex2->u = vertex->u = far;
                } else {
                    vertex2->u = vertex->u = near;
                }
                vertex2->v = vertex->v = 4096.0f * ((k >> 1) * step);
                vertex2->q = vertex->q = 0x1000;
                vertex2->mFlags = vertex->mFlags = k == 0 ? 0x8FFF : 0xFFF;
                vertex2->r = vertex->r = 0;
                vertex2->g = vertex->g = 0;
                vertex2->b = vertex->b = 0;
                vertex2->a = vertex->a = 0;
                vertex++;
                vertex2++;
            }
        }
    } else {
        step = 2.0f * texture->mScaleU / 16.0f;
        for (k = 0; k < kStrips; k++) {
            far = texture->mScaleV * k / 8.0f;
            near = 4096.0f * far;
            far = 4096.0f * (texture->mScaleV * (k + 1) / 8.0f);
            for (n = 0; n < kStripPoints; n++) {
                if (n & 1) {
                    vertex2->v = vertex->v = far;
                } else {
                    vertex2->v = vertex->v = near;
                }
                vertex2->u = vertex->u = 4096.0f * ((n >> 1) * step);
                vertex2->q = vertex->q = 0x1000;
                vertex2->mFlags = vertex->mFlags = n == 0 ? 0x8FFF : 0xFFF;
                vertex2->r = vertex->r = 0;
                vertex2->g = vertex->g = 0;
                vertex2->b = vertex->b = 0;
                vertex2->a = vertex->a = 0;
                vertex++;
                vertex2++;
            }
        }
    }
}

static s32 WaterDomeInit(WaterDome* self) {
    Prim* prim;
    Texture* texture;

    self->mTime = kDomeFrames;
    self->mFrames = kDomeFrames;
    self->mPhase = -kPi / 8.0f;
    self->mPhaseStep = (kPi / 2.0f - self->mPhase) / 10.0f;
    texture = TextureFind(0x9695E3);
    prim = self->mPrim = PrimNew(0xF0002, kStrips, kStripPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    WaterDomeMakePrim(self, prim, texture);
    self->mPrim->mFlags |= 0x3000;
    self->mTurnX = kPi / 100.0f * RandomBothWays();
    self->mTurnY = kPi / 100.0f * RandomBothWays();
    return 0;
}

void* NewWaterDome(const Matrix* at, f32 size) {
    WaterDome* self = ActorNew(6, kActorNoLowMemory, sizeof(WaterDome), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WaterDomeUpdate, (ActorFunc)WaterDomeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mMatrix = *at;
        self->mSize = size;
        if (WaterDomeInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
