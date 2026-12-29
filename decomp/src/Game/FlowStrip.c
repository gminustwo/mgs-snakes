#include "Game/FlowStrip.h"
#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Resource.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/Camera.h"
#include "Game/StreakMath.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* A strip from its place along the matrix' z, turned to the camera. Three lines of points: an edge, the middle, the other edge. A
 * picture runs along it at a speed that changes every time it has gone through. */

typedef struct FlowStrip {
    Actor mActor;                   /* 0x00 */
    f32 mLength;                    /* 0x30 */
    f32 mWidth;                     /* 0x34 */
    u8 mBright;                     /* 0x38 */
    s32 mIsDark;                    /* 0x3C  its edges are */
    s32 mWidens;                    /* 0x40  the farther away the wider, so that it can still be seen */
    Matrix mMatrix;                 /* 0x44 */
    s32 mWait;                      /* 0x84  frames until it lights up */
    s32 mTexture;                   /* 0x88 */
    f32 mAt;                        /* 0x8C  where the picture begins, 0 to 1 */
    f32 mFlow;                      /* 0x90 */
    f32 mStep;                      /* 0x94 */
    f32 mSpeed;                     /* 0x98  1 */
    Prim* mPrim;                    /* 0x9C */
    Vec4 mSide;                     /* 0xA0  from the middle to an edge; the middle itself before */
    u8 xb0_[0x30];
    Vec4 mEnd;                      /* 0xE0 */
} FlowStrip;
CHECK_SIZEOF(FlowStrip, 0xF0);

#define GRAY(n, x)     \
    vertices[n].r = x; \
    vertices[n].g = x; \
    vertices[n].b = x

static void FlowStripDarkEdges(FlowStrip* self) {
    PrimVertex* vertices = self->mPrim->mVertices[0];

    GRAY(0, 0);
    GRAY(1, 0);
    GRAY(4, 0);
    GRAY(5, 0);
    memcpy(self->mPrim->mVertices[1], self->mPrim->mVertices[0], 6 * sizeof(PrimVertex));
}

static void FlowStripLightEdges(FlowStrip* self) {
    PrimVertex* vertices = self->mPrim->mVertices[0];

    GRAY(0, self->mBright);
    GRAY(1, self->mBright);
    GRAY(4, self->mBright);
    GRAY(5, self->mBright);
    memcpy(self->mPrim->mVertices[1], self->mPrim->mVertices[0], 6 * sizeof(PrimVertex));
}

static void FlowStripUpdate(FlowStrip* self) {
    Vec4* points;
    PrimVertex* vertices;
    Vec4* eye;
    s32 buffer;
    s32 v;
    f32 more;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    eye = &ViewCamera(0)->mEye;
    points = self->mPrim->mPoints[buffer];
    vertices = self->mPrim->mVertices[buffer];
    TransformSet(&self->mMatrix);
    VecAlong(&self->mEnd, &self->mMatrix.mRow[3], &self->mMatrix.mRow[2], self->mLength);
    more = 0.0f;
    if (self->mWidens) {
        VecMix(&self->mSide, &self->mMatrix.mRow[3], &self->mEnd, 0.5f);
        self->mSide.w = 1.0f;
        more = (s32)(0.0025f * VecApart(&self->mSide, eye));
    }
    VecAcross(&self->mSide, &self->mMatrix.mRow[3], &self->mEnd, eye, self->mWidth + more);
    PSVECScale(&self->mSide, &self->mSide, 0.5f);
    points[0] = self->mMatrix.mRow[3];
    PSVEC4Add(&points[0], &self->mSide, &points[0]);
    points[0].w = 1.0f;
    points[1] = self->mEnd;
    PSVEC4Add(&points[1], &self->mSide, &points[1]);
    points[1].w = 1.0f;
    points[2] = self->mMatrix.mRow[3];
    points[2].w = 1.0f;
    points[3] = self->mEnd;
    points[3].w = 1.0f;
    PSVECScale(&self->mSide, &self->mSide, -1.0f);
    points[4] = self->mMatrix.mRow[3];
    PSVEC4Add(&points[4], &self->mSide, &points[4]);
    points[4].w = 1.0f;
    points[5] = self->mEnd;
    PSVEC4Add(&points[5], &self->mSide, &points[5]);
    points[5].w = 1.0f;
    TextureFind(self->mTexture);
    self->mStep = lbl_7F47E5D0 * self->mSpeed;
    self->mAt += self->mFlow * self->mStep;
    if (self->mAt > 1.0f) {
        self->mAt -= 1.0f;
        self->mFlow = RandomTimes(10, 30, 0.0001f);
    }
    v = 4096.0f * self->mAt;
    self->mWait--;
    if (self->mWait < 0) {
        self->mWait = 0;
        if (vertices[2].r != self->mBright) {
            vertices[0].v = v;
            vertices[1].v = v;
            GRAY(2, self->mBright);
            vertices[2].v = v;
            GRAY(3, self->mBright);
            vertices[3].v = v;
            vertices[4].v = v;
            vertices[5].v = v;
        } else {
            vertices[0].v = v;
            vertices[1].v = v;
            vertices[2].r *= 0.75f;
            vertices[2].g = vertices[2].r;
            vertices[2].b = vertices[2].r;
            vertices[2].v = v;
            vertices[3].r *= 0.75f;
            vertices[3].g = vertices[3].r;
            vertices[3].b = vertices[3].r;
            vertices[3].v = v;
            vertices[4].v = v;
            vertices[5].v = v;
        }
    } else {
        vertices[0].v = v;
        vertices[1].v = v;
        vertices[2].v = v;
        vertices[3].v = v;
        vertices[4].v = v;
        vertices[5].v = v;
    }
}

static void FlowStripEnd(FlowStrip* self) {
    PrimDelete(self->mPrim);
}

static s32 FlowStripMessage(FlowStrip* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        self->mPrim->mHidden &= ~0x3000;
        break;
    case 1:
        self->mPrim->mHidden |= 0x3000;
        break;
    case 2:
        self->mIsDark = 1;
        FlowStripDarkEdges(self);
        break;
    case 3:
        self->mIsDark = 0;
        FlowStripLightEdges(self);
        break;
    case 4:
        self->mWidens = 1;
        break;
    case 5:
        self->mWidens = 0;
        break;
    case 0x8000:
        PSMTX44Copy((Matrix*)value, &self->mMatrix);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

#define CORNER(n, tu, flags)              \
    vertices[n].u = tu;                   \
    vertices[n].v = 4096.0f * self->mAt;  \
    vertices[n].q = 0x1000;               \
    vertices[n].mFlags = flags

#define EDGE(n, tu, flags)     \
    CORNER(n, tu, flags);      \
    if (self->mIsDark > 0) {   \
        GRAY(n, 0);            \
    } else {                   \
        GRAY(n, bright);       \
    }                          \
    vertices[n].a = 0x80

static s32 FlowStripInit(FlowStrip* self, Matrix* at, s32 full, f32 length, f32 width) {
    Prim* prim;
    Vec4* points;
    PrimVertex* vertices;
    u8 bright = self->mBright;      /* still 0: the game reads it before it is set, and the strip begins black */
    Texture* texture;

    if (at == NULL) {
        return -1;
    }
    PSMTX44Copy(at, &self->mMatrix);
    self->mLength = length;
    self->mWidth = width;
    self->mBright = full;
    self->mTexture = 0x67A570;
    texture = TextureFind(self->mTexture);
    prim = self->mPrim = PrimNew(0x5B0002, 1, 6, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    points = prim->mPoints[0];
    vertices = prim->mVertices[0];
    self->mSpeed = 1.0f;
    self->mIsDark = 1;
    self->mWidens = 1;
    self->mStep = lbl_7F47E5D0 * self->mSpeed;
    self->mWait = RandomWhole(0, 60);
    self->mAt = RandomTimes(0, 1000, 0.001f);
    self->mFlow = RandomTimes(10, 30, 0.0001f);
    points[0] = lbl_7F493220;
    points[1] = lbl_7F493220;
    points[2] = lbl_7F493220;
    points[3] = lbl_7F493220;
    points[4] = lbl_7F493220;
    points[5] = lbl_7F493220;
    EDGE(0, 0, 0x8FFF);
    EDGE(1, 0x1000, 0x8FFF);
    CORNER(2, 0, 0xFFF);
    GRAY(2, bright);
    vertices[2].a = 0x80;
    CORNER(3, 0x1000, 0xFFF);
    GRAY(3, bright);
    vertices[3].a = 0x80;
    EDGE(4, 0, 0xFFF);
    EDGE(5, 0x1000, 0xFFF);
    memcpy(prim->mPoints[1], prim->mPoints[0], 6 * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], 6 * sizeof(PrimVertex));
    self->mPrim->mHidden |= 0x3000;
    ActorSetMessage(self, (ActorMessageFunc)FlowStripMessage);
    return 1;
}

void* NewFlowStrip(Matrix* at, f32 length, f32 width, s32 bright) {
    FlowStrip* self = ActorNew(9, kActorNoLowMemory, sizeof(FlowStrip), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FlowStripUpdate, (ActorFunc)FlowStripEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (FlowStripInit(self, at, bright, length, width) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
