#include "Engine/Actor.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/BloodSpatter.h"
#include "Game/CurveTools.h"
#include "Runtime/String.h"

enum { kSpots = 64 };

#define SPOT_SIZE 25.0f             /* mm, from the middle to the edge */

typedef struct BloodSpatter {
    Actor mActor;                   /* 0x0000 */
    Prim* mPrim;                    /* 0x0030 */
    Matrix mMatrix;                 /* 0x0034 */
    Matrix* mFollowed;              /* 0x0074  or NULL */
    f32 mTime;                      /* 0x0078  frames */
    s32 mCount;                     /* 0x007C */
    f32 mAlpha;                     /* 0x0080 */
    f32 mRed, mGreen, mBlue;        /* 0x0084 */
    Vec4 mCorners[kSpots][4];       /* 0x0090 */
    f32 mTimes[kSpots];             /* 0x1090  when each shows up */
    f32 mLength;                    /* 0x1190 */
    f32 mSpread;                    /* 0x1194  degrees */
    s32 mAllSeen;                   /* 0x1198  not read here */
    s32 mShines;                    /* 0x119C */
} BloodSpatter;
CHECK_SIZEOF(BloodSpatter, 0x11A0);

static void BloodSpatterPlace(BloodSpatter* self, f32 length, f32 spread);

static void BloodSpatterUpdate(BloodSpatter* self) {
    s32 alphas[2];                  /* outer, inner corners */
    s32 buffer, i, k;
    PrimVertex* vertex;
    Vec4* point;

    if (self->mFollowed != NULL) {
        BloodSpatterPlace(self, self->mLength, self->mSpread);
    }
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    if (self->mTime < 60000.0f) {
        self->mTime += 1.0f;
    }
    vertex = self->mPrim->mVertices[buffer];
    point = self->mPrim->mPoints[buffer];
    self->mAllSeen = 1;
    for (i = 0; i < self->mCount; i++) {
        if (self->mTime >= self->mTimes[i]) {
            alphas[0] = self->mAlpha;
            alphas[1] = self->mAlpha;
        } else {
            self->mAllSeen = 0;
            alphas[0] = 0;
            alphas[1] = 0;
        }
        for (k = 0; k < 4; k++) {
            point->x = self->mCorners[i][k].x;
            point->y = self->mCorners[i][k].y;
            point->z = self->mCorners[i][k].z;
            if (k == 0) {
                vertex->a = alphas[0];
            } else if (k == 1) {
                vertex->a = alphas[1];
            } else if (k == 2) {
                vertex->a = alphas[0];
            } else if (k == 3) {
                vertex->a = alphas[1];
            }
            point++;
            vertex++;
        }
    }
}

static void BloodSpatterEnd(BloodSpatter* self) {
    self->mPrim = EffectPrimEnd(self->mPrim);
}

/* New places for all spots, by chance: while it follows a matrix they jump about. */
static void BloodSpatterPlace(BloodSpatter* self, f32 length, f32 spread) {
    f32 distances[kSpots];
    Vec4 at;
    Angles angles;
    u16 up, side;
    s32 i, k;
    f32 size, y, x, turn;

    if (self->mFollowed != NULL) {
        self->mMatrix = *self->mFollowed;
    }
    for (i = 0; i < kSpots; i++) {
        distances[i] = length * Random01();
        size = distances[i] / length;
        self->mTimes[i] = 5.0f * size + 1.0f;
        size = 1.0f - size;
        if (size < 0.0f) {
            size = 0.7f;
        }
        self->mCorners[i][0].x = SPOT_SIZE * size;
        self->mCorners[i][0].y = SPOT_SIZE * size;
        self->mCorners[i][0].z = -5.0f;
        self->mCorners[i][0].w = 0.0f;
        self->mCorners[i][1].x = SPOT_SIZE * size;
        self->mCorners[i][1].y = -(SPOT_SIZE * size);
        self->mCorners[i][1].z = -5.0f;
        self->mCorners[i][1].w = 0.0f;
        self->mCorners[i][2].x = -(SPOT_SIZE * size);
        self->mCorners[i][2].y = SPOT_SIZE * size;
        self->mCorners[i][2].z = -5.0f;
        self->mCorners[i][2].w = 0.0f;
        self->mCorners[i][3].x = -(SPOT_SIZE * size);
        self->mCorners[i][3].y = -(SPOT_SIZE * size);
        self->mCorners[i][3].z = -5.0f;
        self->mCorners[i][3].w = 0.0f;
    }
    for (i = 0; i < kSpots; i++) {
        up = (s32)(spread * RandomBothWays()) + 90;
        y = distances[i] * SinDegrees(&up);
        side = up + 90;             /* a sine again: this is the cosine */
        x = distances[i] * SinDegrees(&side);
        for (k = 0; k < 4; k++) {
            at.x = 0.0f;
            at.y = 0.0f;
            at.z = 0.0f;
            turn = Atan2F(x, y);
            angles.z = (s32)(0.5f + 2048.0f * turn / 3.1415937f) & 0xFFF;
            angles.x = angles.y = 0;
            angles.z += 1023.75f;
            if (angles.z >= 4095.0f) {
                angles.z -= 4095.0f;
            }
            TransformSet(&kIdentity);
            TransformMake(&at, &angles);
            TransformDirections(&self->mCorners[i][k], &at, 1);
            self->mCorners[i][k].x = at.x;
            self->mCorners[i][k].y = at.y;
            self->mCorners[i][k].z = at.z;
            self->mCorners[i][k].x += y;
            self->mCorners[i][k].y += x;
            TransformSet(&self->mMatrix);
            TransformDirections(&self->mCorners[i][k], &at, 1);
            self->mCorners[i][k].x = at.x + self->mMatrix.mRow[3].x;
            self->mCorners[i][k].y = at.y + self->mMatrix.mRow[3].y;
            self->mCorners[i][k].z = at.z + self->mMatrix.mRow[3].z;
            self->mCorners[i][k].w = 1.0f;
        }
    }
}

static void BloodSpatterInit(BloodSpatter* self, Matrix* matrix, u32 color, s32 count, s32 follows, s32 shines, f32 length,
    f32 spread) {
    f32 extra, most;

    self->mShines = shines;
    self->mCount = count;
    self->mMatrix = *matrix;
    self->mFollowed = NULL;
    if (follows) {
        self->mFollowed = matrix;
    }
    self->mTime = 0.0f;
    if (self->mShines) {
        self->mRed = (s32)(color & 0xFF);
        self->mGreen = (s32)(0xFF & color >> 8);
        self->mBlue = (s32)(0xFF & color >> 16);
        self->mAlpha = (s32)(color >> 24);
    } else {
        self->mRed = (s32)(color & 0xFF);
        most = self->mRed;
        self->mGreen = (s32)(0xFF & color >> 8);
        if (most <= self->mGreen) {
            most = self->mGreen;
        }
        self->mBlue = (s32)(0xFF & color >> 16);
        if (most <= self->mBlue) {
            most = self->mBlue;
        }
        self->mAlpha = (s32)(color >> 24);
        extra = 0.1f * most;
        self->mRed = extra + (most - self->mRed);
        self->mGreen = extra + (most - self->mGreen);
        self->mBlue = extra + (most - self->mBlue);
    }
    if (self->mRed > 255.0f) {
        self->mRed = 255.0f;
    }
    if (self->mGreen > 255.0f) {
        self->mGreen = 255.0f;
    }
    if (self->mBlue > 255.0f) {
        self->mBlue = 255.0f;
    }
    self->mLength = length;
    self->mSpread = spread;
    BloodSpatterPlace(self, self->mLength, self->mSpread);
    self->mAllSeen = 0;
}

static s32 BloodSpatterMakeVertices(Prim* prim, Texture* texture, BloodSpatter* self) {
    PrimVertex* vertex;
    s32 i, k;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    if (self->mShines) {
        prim->mAlpha = 0x44;
    } else {
        prim->mAlpha = 0x42;
    }
    vertex = prim->mVertices[0];
    for (i = 0; i < kSpots; i++) {
        for (k = 0; k < 4; k++) {
            vertex->r = self->mRed;
            vertex->g = self->mGreen;
            vertex->b = self->mBlue;
            vertex->a = 0;
            if (k % 4 == 0) {
                vertex->u = 0;
                vertex->v = 0x1000;
            } else if (k % 4 == 1) {
                vertex->u = 0;
                vertex->v = 0;
            } else if (k % 4 == 2) {
                vertex->u = 0x1000;
                vertex->v = 0x1000;
            } else if (k % 4 == 3) {
                vertex->u = 0x1000;
                vertex->v = 0;
            }
            vertex->q = 0x1000;
            vertex->mFlags = 0xFFF;
            vertex++;
        }
    }
    memset(prim->mPoints[0], 0, kSpots * 4 * sizeof(Vec4));
    memcpy(prim->mPoints[1], prim->mPoints[0], kSpots * 4 * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kSpots * 4 * sizeof(PrimVertex));
    return 1;
}

static s32 BloodSpatterMakePrim(BloodSpatter* self) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0xA0002, kSpots, 4, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0x83D5C4);
    if (texture == NULL) {
        return -1;
    }
    BloodSpatterMakeVertices(prim, texture, self);
    prim->mFlags |= 0xE000;
    return 0;
}

void* NewBloodSpatter(Matrix* matrix, u32 color, s32 count, s32 follows, s32 shines, f32 length, f32 spread) {
    BloodSpatter* self = ActorNew(6, kActorNoLowMemory, sizeof(BloodSpatter), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BloodSpatterUpdate, (ActorFunc)BloodSpatterEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        BloodSpatterInit(self, matrix, color, count, follows, shines, length, spread);
        if (BloodSpatterMakePrim(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
