#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/BloodStreak.h"
#include "Game/CurveTools.h"
#include "Runtime/String.h"

/* Game/BloodSpatter.c makes the spots that go with it. */

enum { kStreaks = 42, kPoints = 6 };

typedef struct BloodStreak {
    Actor mActor;                   /* 0x0000 */
    Prim* mPrim;                    /* 0x0030 */
    Matrix mMatrix;                 /* 0x0034 */
    Matrix* mFollowed;              /* 0x0074  or NULL */
    f32 mTime;                      /* 0x0078  frames */
    s32 mCount;                     /* 0x007C */
    f32 mAlpha;                     /* 0x0080 */
    f32 mRed, mGreen, mBlue;        /* 0x0084 */
    f32 mWidth;                     /* 0x0090 */
    f32 mLength;                    /* 0x0094 */
    Vec4 mPoints[kStreaks][kPoints];    /* 0x0098  two where it begins, two at mWidth, two at the end */
    f32 mFrames[kStreaks];          /* 0x1058  until each is whole */
    u8 x1100_[8];
    s32 mAllSeen;                   /* 0x1108  not read here */
    s32 mShines;                    /* 0x110C */
} BloodStreak;
CHECK_SIZEOF(BloodStreak, 0x1110);

static void BloodStreakPlace(BloodStreak* self, f32 width, f32 length);

static void BloodStreakUpdate(BloodStreak* self) {
    Vec4 at;
    s32 far, i;
    Vec4 to;
    s32 near, middle, k;
    PrimVertex* vertex;
    s32 buffer;
    Vec4* point;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    if (self->mFollowed != NULL) {
        BloodStreakPlace(self, self->mWidth, self->mLength);
    }
    if (self->mTime < 60000.0f) {
        self->mTime += 1.0f;
    }
    vertex = self->mPrim->mVertices[buffer];
    point = self->mPrim->mPoints[buffer];
    self->mAllSeen = 1;
    for (i = 0; i < self->mCount; i++) {
        if (self->mTime >= self->mFrames[i]) {
            near = middle = far = self->mAlpha;
        } else {
            near = self->mAlpha;
            far = self->mAlpha * (self->mTime / self->mFrames[i]);
            self->mAllSeen = 0;
            middle = near;
        }
        for (k = 0; k < kPoints; k++) {
            if (self->mTime >= self->mFrames[i] || (k != 4 && k != 5)) {
                at.x = self->mPoints[i][k].x;
                at.y = self->mPoints[i][k].y;
                at.z = self->mPoints[i][k].z;
            } else {
                f32 width = self->mWidth;

                at.x = (self->mPoints[i][k].x - width) * (self->mTime / self->mFrames[i]);
                at.x += width;
                at.y = self->mPoints[i][k].y;
                at.z = self->mPoints[i][k].z;
            }
            TransformSet(&self->mMatrix);
            TransformDirections(&at, &to, 1);
            point->x = to.x + self->mMatrix.mRow[3].x;
            point->y = to.y + self->mMatrix.mRow[3].y;
            point->z = to.z + self->mMatrix.mRow[3].z;
            if (k == 0) {
                vertex->a = near;
            } else if (k == 1) {
                vertex->a = near;
            } else if (k == 2) {
                vertex->a = middle;
            } else if (k == 3) {
                vertex->a = middle;
            } else if (k == 4) {
                vertex->a = far;
            } else if (k == 5) {
                vertex->a = far;
            }
            point++;
            vertex++;
        }
    }
}

static void BloodStreakEnd(BloodStreak* self) {
    self->mPrim = EffectPrimEnd(self->mPrim);
}

/* New lengths, and some mirrored, by chance: while it follows a matrix they flicker. */
static void BloodStreakPlace(BloodStreak* self, f32 width, f32 length) {
    s32 i;
    f32 half, end;

    if (self->mFollowed != NULL) {
        self->mMatrix = *self->mFollowed;
    }
    for (i = 0; i < kStreaks; i++) {
        half = 0.5f * width;
        if (i <= 0) {
            end = length + width;
        } else {
            end = 0.7f * length * Random01();
            end += 0.3f * length;
            end += width;
        }
        if (Random01() < 0.5f) {
            half = -half;
        }
        self->mPoints[i][0].x = 0.0f;
        self->mPoints[i][0].y = half;
        self->mPoints[i][0].z = -5.0f;
        self->mPoints[i][0].w = 0.0f;
        self->mPoints[i][1].x = 0.0f;
        self->mPoints[i][1].y = -half;
        self->mPoints[i][1].z = -5.0f;
        self->mPoints[i][1].w = 0.0f;
        self->mPoints[i][2].x = width;
        self->mPoints[i][2].y = half;
        self->mPoints[i][2].z = -5.0f;
        self->mPoints[i][2].w = 0.0f;
        self->mPoints[i][3].x = width;
        self->mPoints[i][3].y = -half;
        self->mPoints[i][3].z = -5.0f;
        self->mPoints[i][3].w = 0.0f;
        self->mPoints[i][4].x = end;
        self->mPoints[i][4].y = half;
        self->mPoints[i][4].z = -5.0f;
        self->mPoints[i][4].w = 0.0f;
        self->mPoints[i][5].x = end;
        self->mPoints[i][5].y = -half;
        self->mPoints[i][5].z = -5.0f;
        self->mPoints[i][5].w = 0.0f;
    }
}

static void BloodStreakInit(BloodStreak* self, Matrix* matrix, u32 color, s32 count, s32 follows, s32 shines, f32 width, f32 length,
    f32 frames) {
    s32 i;
    f32 extra, most;

    self->mShines = shines;
    self->mCount = count;
    self->mMatrix = *matrix;
    self->mFollowed = NULL;
    if (follows) {
        self->mFollowed = matrix;
    }
    self->mTime = 0.1f * frames;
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
    self->mWidth = width;
    self->mLength = length;
    for (i = 0; i < kStreaks; i++) {
        self->mFrames[i] = frames;
    }
    BloodStreakPlace(self, self->mWidth, self->mLength);
    self->mAllSeen = 0;
}

static s32 BloodStreakMakeVertices(Prim* prim, Texture* texture, BloodStreak* self) {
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
    for (i = 0; i < kStreaks; i++) {
        for (k = 0; k < kPoints; k++) {
            vertex->r = self->mRed;
            vertex->g = self->mGreen;
            vertex->b = self->mBlue;
            vertex->a = 0;
            if (k % kPoints == 0) {
                vertex->u = 0;
                vertex->v = 0;
            } else if (k % kPoints == 1) {
                vertex->u = 0x1000;
                vertex->v = 0;
            } else if (k % kPoints == 2) {
                vertex->u = 0;
                vertex->v = 0x800;
            } else if (k % kPoints == 3) {
                vertex->u = 0x1000;
                vertex->v = 0x800;
            } else if (k % kPoints == 4) {
                vertex->u = 0;
                vertex->v = 0x1000;
            } else if (k % kPoints == 5) {
                vertex->u = 0x1000;
                vertex->v = 0x1000;
            }
            vertex->q = 0x1000;
            vertex->mFlags = 0xFFF;
            vertex++;
        }
    }
    memset(prim->mPoints[0], 0, kStreaks * kPoints * sizeof(Vec4));
    memcpy(prim->mPoints[1], prim->mPoints[0], kStreaks * kPoints * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kStreaks * kPoints * sizeof(PrimVertex));
    return 1;
}

static s32 BloodStreakMakePrim(BloodStreak* self) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0xA0002, kStreaks, kPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0x53D5C4);
    if (texture == NULL) {
        return -1;
    }
    BloodStreakMakeVertices(prim, texture, self);
    prim->mFlags |= 0xE000;
    return 0;
}

void* NewBloodStreak(Matrix* matrix, u32 color, s32 count, s32 follows, s32 shines, f32 width, f32 length, f32 frames) {
    BloodStreak* self = ActorNew(6, kActorNoLowMemory, sizeof(BloodStreak), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BloodStreakUpdate, (ActorFunc)BloodStreakEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        BloodStreakInit(self, matrix, color, count, follows, shines, width, length, frames);
        if (BloodStreakMakePrim(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
