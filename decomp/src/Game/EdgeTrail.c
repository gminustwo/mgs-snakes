#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/CurveTools.h"
#include "Game/EdgeTrail.h"
#include "Runtime/String.h"

/* The trail behind an edge that moves with a matrix (a blade's, a guess): a strip along a curve through where the edge was in the last eight frames.
   The edge begins in the matrix's place and goes along its z. */

enum { kStrips = 1, kPlaces = 8, kSteps = 32, kStepsInPlace = kSteps / kPlaces };

/* A curve through the places of one end. */
typedef struct EdgeCurve {
    f32 mX[kPlaces], mY[kPlaces], mZ[kPlaces];                  /* 0x00 */
    f32 mSteps[kPlaces];                                        /* 0x60  what CurveMake needs for itself */
    f32 mSums[kPlaces];                                         /* 0x80 */
    f32 mAt[kPlaces];                                           /* 0xA0 */
    f32 mBendX[kPlaces], mBendY[kPlaces], mBendZ[kPlaces];      /* 0xC0 */
} EdgeCurve;
CHECK_SIZEOF(EdgeCurve, 0x120);

typedef struct EdgeTrail {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    Vec4 mNear[kPlaces];            /* 0x034  where the ends were, the newest first */
    Vec4 mFar[kPlaces];             /* 0x0B4 */
    f32 x134_[kPlaces];             /* 0x134  0 */
    EdgeCurve mNearCurve;           /* 0x154 */
    EdgeCurve mFarCurve;            /* 0x274 */
    Vec4 mNearPoints[kSteps];       /* 0x394  what is drawn */
    Vec4 mFarPoints[kSteps];        /* 0x594 */
    f32 mAlphas[kSteps];            /* 0x794 */
    Matrix* mMatrix;                /* 0x814 */
    Vec4 mNearNow;                  /* 0x818 */
    Vec4 mFarNow;                   /* 0x828 */
    f32 mLength;                    /* 0x838  mm */
    f32 mRed, mGreen, mBlue;        /* 0x83C */
    f32 mAlpha;                     /* 0x848  at the new end */
    f32 mFade;                      /* 0x84C  mAlpha / mFrames, not used here */
    f32 mFrames;                    /* 0x850 */
    s8 mIsOn;                       /* 0x854 */
    s32 mIsRough;                   /* 0x858  no curve */
} EdgeTrail;
CHECK_SIZEOF(EdgeTrail, 0x85C);

static void EdgeCurveClear(EdgeCurve* curve) {
    s32 i;

    for (i = 0; i < kPlaces; i++) {
        curve->mX[i] = 0.0f;
        curve->mY[i] = 0.0f;
        curve->mZ[i] = 0.0f;
        curve->mSteps[i] = 0.0f;
        curve->mSums[i] = 0.0f;
        curve->mAt[i] = 0.0f;
        curve->mBendX[i] = 0.0f;
        curve->mBendY[i] = 0.0f;
        curve->mBendZ[i] = 0.0f;
    }
}

/* Where the edge is now. */
#define EDGE_ENDS(self, near, far, at)                  \
    at.x = 0.0f;                                        \
    at.y = 0.0f;                                        \
    at.z = 0.0f;                                        \
    TransformSet(self->mMatrix);                        \
    TransformDirections(&at, &near, 1);                 \
    near.x += self->mMatrix->mRow[3].x;                 \
    near.y += self->mMatrix->mRow[3].y;                 \
    near.z += self->mMatrix->mRow[3].z;                 \
    at.x = 0.0f;                                        \
    at.y = 0.0f;                                        \
    at.z = self->mLength;                               \
    TransformSet(self->mMatrix);                        \
    TransformDirections(&at, &far, 1);                  \
    far.x += self->mMatrix->mRow[3].x;                  \
    far.y += self->mMatrix->mRow[3].y;                  \
    far.z += self->mMatrix->mRow[3].z

/* As if the edge had always been where it is. */
static void EdgeTrailRestart(EdgeTrail* self) {
    Vec4 near, far, at;             /* their w is never set */
    s32 i;

    EDGE_ENDS(self, near, far, at);
    for (i = 0; i < kPlaces; i++) {
        self->mNear[i] = near;
        self->mFar[i] = far;
        self->x134_[i] = 0.0f;
    }
    for (i = 0; i < kSteps; i++) {
        self->mNearPoints[i] = near;
        self->mFarPoints[i] = far;
        self->mAlphas[i] = 0.0f;
    }
}

static void EdgeTrailMove(EdgeTrail* self) {
    Vec4 near, far, at;             /* as above */
    Vec4 nearPoint, farPoint;
    s32 i;
    f32 part;

    EDGE_ENDS(self, near, far, at);
    if (!self->mIsOn) {
        for (i = 0; i < kPlaces; i++) {
            self->mNear[i] = near;
            self->mFar[i] = far;
            self->x134_[i] = 0.0f;
        }
        return;
    }
    for (i = kPlaces - 1; i >= 0; i--) {
        if (i == 0) {
            self->mNear[i] = near;
            self->mFar[i] = far;
        } else {
            s32 before = i - 1;

            self->mNear[i] = self->mNear[before];
            self->mFar[i] = self->mFar[before];
        }
    }
    if (self->mIsRough == 0) {
        for (i = 0; i < kPlaces; i++) {
            self->mNearCurve.mX[i] = self->mNear[i].x;
            self->mNearCurve.mY[i] = self->mNear[i].y;
            self->mNearCurve.mZ[i] = self->mNear[i].z;
            self->mFarCurve.mX[i] = self->mFar[i].x;
            self->mFarCurve.mY[i] = self->mFar[i].y;
            self->mFarCurve.mZ[i] = self->mFar[i].z;
        }
        CurveMake(kPlaces, self->mNearCurve.mX, self->mNearCurve.mY, self->mNearCurve.mZ, self->mNearCurve.mBendX, self->mNearCurve.mBendY,
            self->mNearCurve.mBendZ, self->mNearCurve.mAt, self->mNearCurve.mSteps, self->mNearCurve.mSums);
        CurveMake(kPlaces, self->mFarCurve.mX, self->mFarCurve.mY, self->mFarCurve.mZ, self->mFarCurve.mBendX, self->mFarCurve.mBendY,
            self->mFarCurve.mBendZ, self->mFarCurve.mAt, self->mFarCurve.mSteps, self->mFarCurve.mSums);
        part = 0.0f;
        for (i = 0; i < kSteps; i++) {
            CurvePointAt(kPlaces, self->mNearCurve.mAt, self->mNearCurve.mX, self->mNearCurve.mY, self->mNearCurve.mZ, self->mNearCurve.mBendX,
                self->mNearCurve.mBendY, self->mNearCurve.mBendZ, &nearPoint.x, &nearPoint.y, &nearPoint.z, part);
            CurvePointAt(kPlaces, self->mFarCurve.mAt, self->mFarCurve.mX, self->mFarCurve.mY, self->mFarCurve.mZ, self->mFarCurve.mBendX,
                self->mFarCurve.mBendY, self->mFarCurve.mBendZ, &farPoint.x, &farPoint.y, &farPoint.z, part);
            self->mNearPoints[i] = nearPoint;
            self->mFarPoints[i] = farPoint;
            part += 1.0f / (kSteps - 1);
            self->mAlphas[i] = self->mAlpha * (1.0f - (i + 1) / 32.0f);
        }
    } else {
        for (i = 0; i < kSteps; i++) {
            self->mNearPoints[i].x = self->mNear[i / kStepsInPlace].x;
            self->mNearPoints[i].y = self->mNear[i / kStepsInPlace].y;
            self->mNearPoints[i].z = self->mNear[i / kStepsInPlace].z;
            self->mFarPoints[i].x = self->mFar[i / kStepsInPlace].x;
            self->mFarPoints[i].y = self->mFar[i / kStepsInPlace].y;
            self->mFarPoints[i].z = self->mFar[i / kStepsInPlace].z;
        }
        for (i = 0; i < kSteps; i++) {
            self->mAlphas[i] = self->mAlpha * (1.0f - (i + 1) / 32.0f);
        }
    }
    self->mNearNow = near;
    self->mFarNow = far;
}

static void EdgeTrailUpdate(EdgeTrail* self) {
    PrimVertex* vertex;
    Vec4* near;
    Vec4* far;
    Vec4* point;
    s32 i, buffer;

    self->mPrim->mBuffer ^= 1;
    EdgeTrailMove(self);
    near = self->mNearPoints;
    far = self->mFarPoints;
    buffer = self->mPrim->mBuffer;
    vertex = self->mPrim->mVertices[buffer];
    point = self->mPrim->mPoints[buffer];
    for (i = 0; i < kSteps; i++) {
        point[0].x = near->x;
        point[0].y = near->y;
        point[0].z = near->z;
        near++;
        vertex[0].a = self->mAlphas[i];
        vertex[0].r = self->mRed;
        vertex[0].g = self->mGreen;
        vertex[0].b = self->mBlue;
        point[1].x = far->x;
        point[1].y = far->y;
        point[1].z = far->z;
        far++;
        vertex[1].a = self->mAlphas[i];
        vertex[1].r = self->mRed;
        vertex[1].g = self->mGreen;
        vertex[1].b = self->mBlue;
        point += 2;
        vertex += 2;
    }
}

static void EdgeTrailEnd(EdgeTrail* self) {
    self->mPrim = EffectPrimEnd(self->mPrim);
}

static void EdgeTrailInit(EdgeTrail* self, Matrix* matrix) {
    Vec4 near, far, at;             /* as above */
    s32 i;

    self->mMatrix = matrix;
    self->mRed = 128.0f;
    self->mGreen = 128.0f;
    self->mBlue = 128.0f;
    self->mAlpha = 128.0f;
    self->mLength = 500.0f;
    self->mIsOn = 1;
    self->mFrames = 60.0f;
    self->mFade = self->mAlpha / 60.0f * (60.0f / self->mFrames);
    EDGE_ENDS(self, near, far, at);
    for (i = 0; i < kPlaces; i++) {
        self->mNear[i] = near;
        self->mFar[i] = far;
        self->x134_[i] = 0.0f;
    }
    for (i = 0; i < kSteps; i++) {
        self->mNearPoints[i] = near;
        self->mNearPoints[i].z += 0.00001f * i;
        self->mFarPoints[i] = far;
        self->mFarPoints[i].z += 0.00001f * i;
        self->mAlphas[i] = 0.0f;
    }
    EdgeCurveClear(&self->mNearCurve);
    EdgeCurveClear(&self->mFarCurve);
    self->mIsRough = 0;
}

static s32 EdgeTrailMakeVertices(Prim* prim, Texture* texture, EdgeTrail* self) {
    Vec4* point;
    PrimVertex* vertex;
    Vec4* near;
    Vec4* far;
    s32 i, k;
    f32 row;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    row = 0.0f;
    point = prim->mPoints[0];
    vertex = prim->mVertices[0];
    for (k = 0; k < kStrips; k++) {
        for (i = 0; i < 2 * kSteps; i++) {
            *point = lbl_7F493220;
            if (i % 4 == 0) {
                vertex->v = 0;
                vertex->u = 0;
            } else if (i % 4 == 1) {
                vertex->v = 0;
                vertex->u = 0x1000;
            } else if (i % 4 == 2) {
                vertex->v = (s32)(4096.0f * (row / 32.0f));
                vertex->u = 0;
            } else if (i % 4 == 3) {
                vertex->v = (s32)(4096.0f * (row / 32.0f));
                vertex->u = 0x1000;
                row += 1.0f;
            }
            vertex->q = 0x1000;
            vertex->mFlags = 0xFFF;
            vertex->r = self->mRed;
            vertex->g = self->mGreen;
            vertex->b = self->mBlue;
            vertex->a = self->mAlpha;
            point++;
            vertex++;
        }
    }
    /* nobody reads this */
    point = (Vec4*)gScratchpad;
    near = self->mNearPoints;
    far = self->mFarPoints;
    for (i = 0; i < kSteps; i++) {
        point[0].x = near->x;
        point[0].y = near->y;
        point[0].z = near->z;
        near++;
        point[1].x = far->x;
        point[1].y = far->y;
        point[1].z = far->z;
        far++;
        point += 2;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kStrips * 2 * kSteps * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kStrips * 2 * kSteps * sizeof(PrimVertex));
    return 1;
}

static s32 EdgeTrailMakePrim(EdgeTrail* self) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0x80002, kStrips, 2 * kSteps, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0x108E1D);
    if (texture == NULL) {
        return -1;
    }
    EdgeTrailMakeVertices(prim, texture, self);
    prim->mFlags |= 0xE000;
    return 0;
}

#define CLAMP_BYTE(x)     \
    if (x > 255) {        \
        x = 255;          \
    } else if (x < 0) {   \
        x = 0;            \
    }

/* 0: on, 1: off; 2: its length and how long it stays; 3: its color; 4: whether it is rough */
static s32 EdgeTrailMessage(EdgeTrail* self, s32 message, s32* words) {
    s32 r, g, b, a;

    switch (message) {
    case 0:
        if (!self->mIsOn) {
            self->mIsOn = 1;
            EdgeTrailRestart(self);
        }
        break;
    case 1:
        if (self->mIsOn) {
            self->mIsOn = 0;
            EdgeTrailRestart(self);
        }
        break;
    case 2:
        self->mLength = words[1];
        self->mFrames = 60.0f * (words[2] / 300.0f);
        self->mFade = self->mAlpha / 60.0f * (60.0f / self->mFrames);
        break;
    case 3:
        r = words[1];
        g = words[2];
        b = words[3];
        a = words[4];
        CLAMP_BYTE(r);
        CLAMP_BYTE(g);
        CLAMP_BYTE(b);
        CLAMP_BYTE(a);
        self->mRed = r;
        self->mGreen = g;
        self->mBlue = b;
        self->mAlpha = a;
        self->mFade = self->mAlpha / 60.0f * (60.0f / self->mFrames);
        break;
    case 4:
        if (words[1] < 0) {
            words[1] = 0;
        } else if (words[1] > 1) {
            words[1] = 1;
        }
        self->mIsRough = words[1];
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewEdgeTrail(Matrix* matrix) {
    EdgeTrail* self;

    if (matrix == NULL) {
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(EdgeTrail), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)EdgeTrailUpdate, (ActorFunc)EdgeTrailEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        EdgeTrailInit(self, matrix);
        if (EdgeTrailMakePrim(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)EdgeTrailMessage);
    }
    return self;
}
