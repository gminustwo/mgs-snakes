#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/CurveTools.h"
#include "Game/SmokePlume.h"
#include "Game/SmokeThread.h"
#include "Runtime/String.h"

/* A thread of smoke behind a matrix: two crossed strips along a curve through up to 16 points. The points stay behind, rise, sway and drift with
   the wind while the strips get wider and fade. */

enum { kPoints = 16, kSteps = 32, kStrips = 2, kPictures = 30, kPicturesInRow = 8 };

typedef struct SmokeThread {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    Matrix* mMatrix;                /* 0x034 */
    f32 mX[kPoints], mY[kPoints], mZ[kPoints];                  /* 0x038  the points again, for CurveMake */
    f32 mSteps[kPoints];                                        /* 0x0F8  what it needs for itself */
    f32 mSums[kPoints];                                         /* 0x138 */
    f32 mAt[kPoints];                                           /* 0x178 */
    f32 mBendX[kPoints], mBendY[kPoints], mBendZ[kPoints];      /* 0x1B8 */
    Vec4 mBefore;                   /* 0x278  where the matrix was in the last frame, */
    Vec4 mNow;                      /* 0x288  and is */
    Vec4 mPoints[kPoints];          /* 0x298  w isn't set, here and below */
    Vec4 mVelocities[kPoints];      /* 0x398 */
    u16 mSwayX[kPoints];            /* 0x498  degrees */
    u16 mSwayZ[kPoints];            /* 0x4B8 */
    s32 mTurnX[kPoints];            /* 0x4D8  5 to 9 degrees a frame */
    s32 mTurnZ[kPoints];            /* 0x518 */
    f32 mSway[kPoints];             /* 0x558  mm a frame */
    f32 mSpread;                    /* 0x598  mm */
    f32 mSidesX[kSteps][2];         /* 0x59C  of the first strip */
    f32 mSidesZ[kSteps][2];         /* 0x69C  of the second */
    f32 mAlphas[kSteps];            /* 0x79C */
    f32 mFade;                      /* 0x81C  a frame's */
    f32 mUsed;                      /* 0x820  points that the matrix has left behind */
    s32 mLife;                      /* 0x824  frames that are left, */
    s32 mWholeLife;                 /* 0x828  and at the start */
    f32 mCount;                     /* 0x82C  points */
    f32 mAlpha;                     /* 0x830  at the start */
} SmokeThread;
CHECK_SIZEOF(SmokeThread, 0x834);

static void SmokeThreadUpdate(SmokeThread* self) {
    Vec4 points[kSteps];
    Vec4 way, place;
    PrimVertex* vertex;
    Vec4* point;
    s32 buffer, i, k, n;
    f32 windX, windY, windZ, length, part;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    self->mNow.x = self->mMatrix->mRow[3].x;
    self->mNow.y = self->mMatrix->mRow[3].y;
    self->mNow.z = self->mMatrix->mRow[3].z;
    windX = 0.3f * lbl_7F47ED28.x;
    windY = 0.3f * lbl_7F47ED28.y;
    windZ = 0.3f * lbl_7F47ED28.z;
    VectorSubtract(&way, &self->mNow, &self->mBefore);
    length = VectorLength(&way);
    VectorNormalize(&way, &way);
    for (i = 0; i < kSteps; i++) {
        self->mAlphas[i] -= self->mFade;
        if (self->mAlphas[i] < 0.0f) {
            self->mAlphas[i] = 0.0f;
        }
    }
    for (i = 0; i < self->mCount; i++) {
        self->mVelocities[i].x = self->mSway[i] * SinDegrees(&self->mSwayX[i]);
        self->mSwayX[i] += self->mTurnX[i];
        self->mVelocities[i].z = self->mSway[i] * SinDegrees(&self->mSwayZ[i]);
        self->mSwayZ[i] += self->mTurnZ[i];
        self->mVelocities[i].y = 4.0f;
    }
    self->mUsed += 0.2f;
    VectorCopy(&place, &self->mBefore);
    VectorScale(&way, &way, 50.0f);
    for (i = 0; i < self->mCount; i++) {
        if (i >= self->mUsed) {
            if (length >= 50.0f) {
                VectorAdd(&place, &place, &way);
                self->mPoints[i].x = place.x;
                self->mPoints[i].y = place.y;
                self->mPoints[i].z = place.z;
                length -= 50.0f;
                self->mUsed = i;
            } else {
                self->mPoints[i].x = self->mNow.x;
                self->mPoints[i].y = self->mNow.y;
                self->mPoints[i].z = self->mNow.z;
            }
        } else {
            self->mPoints[i].x += self->mVelocities[i].x + windX;
            self->mPoints[i].y += self->mVelocities[i].y + windY;
            self->mPoints[i].z += self->mVelocities[i].z + windZ;
        }
    }
    self->mSpread += 1.0f;
    for (i = 0; i < kSteps; i++) {
        part = (i + 1) / 32.0f;
        part = 1.0f - part;
        self->mSidesX[i][0] = self->mSpread * part;
        if (self->mSidesX[i][0] > 5.0f) {
            self->mSidesX[i][0] = 5.0f;
        }
        self->mSidesX[i][1] = -self->mSpread * part;
        if (self->mSidesX[i][1] < -5.0f) {
            self->mSidesX[i][1] = -5.0f;
        }
        self->mSidesZ[i][0] = self->mSpread * part;
        if (self->mSidesZ[i][0] > 5.0f) {
            self->mSidesZ[i][0] = 5.0f;
        }
        self->mSidesZ[i][1] = -self->mSpread * part;
        if (self->mSidesZ[i][1] < -5.0f) {
            self->mSidesZ[i][1] = -5.0f;
        }
    }
    for (i = 0; i < self->mCount; i++) {
        self->mX[i] = self->mPoints[i].x;
        self->mY[i] = self->mPoints[i].y;
        self->mZ[i] = self->mPoints[i].z;
    }
    CurveMake(self->mCount, self->mX, self->mY, self->mZ, self->mBendX, self->mBendY, self->mBendZ, self->mAt, self->mSteps, self->mSums);
    for (k = 0; k < kStrips; k++) {     /* the same twice */
        part = 0.0f;
        for (n = 0; n < kSteps; n++) {
            CurvePointAt(self->mCount, self->mAt, self->mX, self->mY, self->mZ, self->mBendX, self->mBendY, self->mBendZ, &points[n].x,
                &points[n].y, &points[n].z, part);
            part += 1.0f / (kSteps - 1);
        }
    }
    vertex = self->mPrim->mVertices[buffer];
    point = self->mPrim->mPoints[buffer];
    for (k = 0; k < kStrips; k++) {
        if (k == 0) {
            for (i = 0; i < kSteps; i++) {
                point[0].x = self->mSidesX[i][0] + points[i].x;
                point[0].y = points[i].y;
                point[0].z = points[i].z;
                vertex[0].a = self->mAlphas[i];
                point[1].x = self->mSidesX[i][1] + points[i].x;
                point[1].y = points[i].y;
                point[1].z = points[i].z;
                point += 2;
                vertex[1].a = self->mAlphas[i];
                vertex += 2;
            }
        } else {
            for (i = 0; i < kSteps; i++) {
                point[0].x = points[i].x;
                point[0].y = points[i].y;
                point[0].z = self->mSidesZ[i][0] + points[i].z;
                vertex[0].a = self->mAlphas[i];
                point[1].x = points[i].x;
                point[1].y = points[i].y;
                point[1].z = self->mSidesZ[i][1] + points[i].z;
                point += 2;
                vertex[1].a = self->mAlphas[i];
                vertex += 2;
            }
        }
    }
    self->mBefore.x = self->mNow.x;
    self->mBefore.y = self->mNow.y;
    self->mBefore.z = self->mNow.z;
    self->mLife--;
    if (self->mLife <= 0) {
        ActorEnd(self);
    }
}

static void SmokeThreadEnd(SmokeThread* self) {
    self->mPrim = EffectPrimEnd(self->mPrim);
}

static void SmokeThreadInit(SmokeThread* self, Matrix* matrix, s32 life, s32 count, u32 color) {
    s32 i, k;

    self->mMatrix = matrix;
    if (count > kPoints) {
        count = kPoints;
    }
    self->mCount = count;
    for (i = 0; i < self->mCount; i++) {
        self->mPoints[i].x = self->mMatrix->mRow[3].x;
        self->mPoints[i].y = self->mMatrix->mRow[3].y;
        self->mPoints[i].z = self->mMatrix->mRow[3].z;
        self->mX[i] = self->mPoints[i].x;
        self->mY[i] = self->mPoints[i].y;
        self->mZ[i] = self->mPoints[i].z;
        self->mSteps[i] = 0.0f;
        self->mSums[i] = 0.0f;
        self->mAt[i] = 0.0f;
        self->mBendX[i] = 0.0f;
        self->mBendY[i] = 0.0f;
        self->mBendZ[i] = 0.0f;
    }
    for (i = 0; i < self->mCount; i++) {
        self->mVelocities[i].x = 0.0f;
        self->mVelocities[i].y = 0.0f;
        self->mVelocities[i].z = 0.0f;
        self->mSwayX[i] = RandomDegrees();
        self->mSwayZ[i] = RandomDegrees();
        self->mTurnX[i] = 5.0f + RandomBelow(5);
        self->mTurnZ[i] = 5.0f + RandomBelow(5);
        self->mSway[i] = 0.25f;
    }
    self->mSpread = 0.0f;
    self->mUsed = 0.0f;
    self->mWholeLife = life;
    self->mLife = self->mWholeLife;
    self->mAlpha = (s32)(color >> 24);
    for (i = 0; i < kSteps; i++) {
        for (k = 0; k < 2; k++) {
            self->mSidesX[i][k] = 0.0f;
            self->mSidesZ[i][k] = 0.0f;
        }
        self->mAlphas[i] = self->mAlpha;
    }
    self->mFade = self->mAlpha / self->mWholeLife;
    self->mNow.x = self->mMatrix->mRow[3].x;
    self->mNow.y = self->mMatrix->mRow[3].y;
    self->mNow.z = self->mMatrix->mRow[3].z;
    self->mBefore.x = self->mNow.x;
    self->mBefore.y = self->mNow.y;
    self->mBefore.z = self->mNow.z;
}

/* Each strip shows one picture of the film. */
static s32 SmokeThreadMakeVertices(Prim* prim, Texture* texture, SmokeThread* self, u32 color) {
    Vec4* point;
    PrimVertex* vertex;
    s32 k, i;
    f32 red, green, blue, right, row, height, u, v, picture, pixelU, pixelV, width;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    vertex = prim->mVertices[0];
    red = (s32)(color & 0xFF);
    green = (s32)(color >> 8 & 0xFF);
    blue = (s32)(color >> 16 & 0xFF);
    for (k = 0; k < kStrips; k++) {
        row = 0.0f;
        picture = RandomBelow(kPictures);
        u = (s32)picture % kPicturesInRow * (32.0f * (pixelU = texture->mScaleU / 255.0f)) + texture->mU;
        v = (s32)picture / kPicturesInRow * (64.0f * (pixelV = texture->mScaleV / 255.0f)) + texture->mV;
        height = 63.0f * pixelV;
        width = 31.0f * pixelU;
        right = width + u;
        for (i = 0; i < 2 * kSteps; i++) {
            point->x = self->mMatrix->mRow[3].x;
            point->y = self->mMatrix->mRow[3].y;
            point->z = self->mMatrix->mRow[3].z;
            if (i % 2 == 0) {
                vertex->u = ToTexCoord(u);
                vertex->v = ToTexCoord(row / 32.0f * height + v);
            } else if (i % 2 == 1) {
                vertex->u = ToTexCoord(right);
                vertex->v = ToTexCoord(row / 32.0f * height + v);
                row += 1.0f;
            }
            vertex->q = 0x1000;
            vertex->mFlags = 0xFFF;
            vertex->r = red;
            vertex->g = green;
            vertex->b = blue;
            vertex->a = 0;
            point++;
            vertex++;
        }
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kStrips * 2 * kSteps * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kStrips * 2 * kSteps * sizeof(PrimVertex));
    return 1;
}

static s32 SmokeThreadMakePrim(SmokeThread* self, u32 color) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0xA0002, kStrips, 2 * kSteps, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0xF7C767);
    if (texture == NULL) {
        return -1;
    }
    SmokeThreadMakeVertices(prim, texture, self, color);
    prim->mFlags |= 0xE000;
    return 0;
}

void* NewSmokeThread(Matrix* matrix, s32 life, s32 count, u32 color) {
    SmokeThread* self = ActorNew(6, kActorNoLowMemory, sizeof(SmokeThread), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokeThreadUpdate, (ActorFunc)SmokeThreadEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        SmokeThreadInit(self, matrix, life, count, color);
        if (SmokeThreadMakePrim(self, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
