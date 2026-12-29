#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/BloodSplat.h"
#include "Game/CurveTools.h"
#include "Runtime/String.h"

enum { kSplats = 1, kCorners = 4, kPictures = 8 };

typedef struct BloodSplat {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Matrix mMatrix;                 /* 0x34 */
    Matrix* mFollowed;              /* 0x74  or NULL */
    f32 mTime;                      /* 0x78  frames */
    f32 mAlpha;                     /* 0x7C */
    f32 mRed, mGreen, mBlue;        /* 0x80 */
    Vec4 mCorners[kSplats][kCorners];   /* 0x8C */
    f32 mFrames[kSplats];           /* 0xCC */
    f32 mWidth, mHeight;            /* 0xD0 */
    s32 mAllSeen;                   /* 0xD8  0, not read here */
    s32 mShines;                    /* 0xDC */
} BloodSplat;
CHECK_SIZEOF(BloodSplat, 0xE0);

static void BloodSplatPlace(BloodSplat* self, f32 width, f32 height);

static void BloodSplatUpdate(BloodSplat* self) {
    s32 far;
    f32 part;
    s32 near, middle, n, i;
    PrimVertex* vertex;
    s32 buffer;
    Vec4* point;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    if (self->mFollowed != NULL) {
        BloodSplatPlace(self, self->mWidth, self->mHeight);
    }
    if (self->mTime < 60000.0f) {
        self->mTime += 1.0f;
    }
    vertex = self->mPrim->mVertices[buffer];
    point = self->mPrim->mPoints[buffer];
    for (n = 0; n < kSplats; n++) {
        if (self->mTime >= self->mFrames[n]) {
            far = middle = near = self->mAlpha;
        } else {
            near = self->mAlpha;
            part = self->mTime / (0.5f * self->mFrames[n]);
            if (part > 1.0f) {
                part = 1.0f;
            }
            middle = self->mAlpha * part;
            far = self->mAlpha * (self->mTime / self->mFrames[n]);
        }
        for (i = 0; i < kCorners; i++) {
            point->x = self->mCorners[n][i].x;
            point->y = self->mCorners[n][i].y;
            point->z = self->mCorners[n][i].z;
            if (i == 0) {
                vertex->a = middle;
            } else if (i == 1) {
                vertex->a = far;
            } else if (i == 2) {
                vertex->a = near;
            } else if (i == 3) {
                vertex->a = middle;
            }
            point++;
            vertex++;
        }
    }
}

static void BloodSplatEnd(BloodSplat* self) {
    self->mPrim = EffectPrimEnd(self->mPrim);
}

static void BloodSplatPlace(BloodSplat* self, f32 width, f32 height) {
    Vec4 to;
    s32 n, i;

    if (self->mFollowed != NULL) {
        self->mMatrix = *self->mFollowed;
    }
    for (n = 0; n < kSplats; n++) {
        self->mCorners[n][0].x = width;
        self->mCorners[n][0].y = 0.5f * height;
        self->mCorners[n][0].z = -5.0f;
        self->mCorners[n][0].w = 0.0f;
        self->mCorners[n][1].x = width + 0.5f * height;
        self->mCorners[n][1].y = 0.0f;
        self->mCorners[n][1].z = -5.0f;
        self->mCorners[n][1].w = 0.0f;
        self->mCorners[n][2].x = 0.0f;
        self->mCorners[n][2].y = 0.0f;
        self->mCorners[n][2].z = -5.0f;
        self->mCorners[n][2].w = 0.0f;
        self->mCorners[n][3].x = width;
        self->mCorners[n][3].y = 0.5f * -height;
        self->mCorners[n][3].z = -5.0f;
        self->mCorners[n][3].w = 0.0f;
        for (i = 0; i < kCorners; i++) {
            TransformSet(&self->mMatrix);
            TransformDirections(&self->mCorners[n][i], &to, 1);
            self->mCorners[n][i].x = to.x + self->mMatrix.mRow[3].x;
            self->mCorners[n][i].y = to.y + self->mMatrix.mRow[3].y;
            self->mCorners[n][i].z = to.z + self->mMatrix.mRow[3].z;
        }
    }
}

static void BloodSplatInit(BloodSplat* self, Matrix* matrix, u32 color, s32 follows, s32 shines, f32 width, f32 height, f32 frames) {
    f32 extra, most;

    self->mShines = shines;
    self->mMatrix = *matrix;
    self->mFollowed = NULL;
    if (follows) {
        self->mFollowed = matrix;
    }
    self->mTime = 0.0f;
    self->mWidth = width;
    self->mHeight = height;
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
    self->mFrames[0] = frames;
    BloodSplatPlace(self, self->mWidth, self->mHeight);
    self->mAllSeen = 0;
}

static s32 BloodSplatMakeVertices(Prim* prim, Texture* texture, BloodSplat* self) {
    PrimVertex* vertex;
    s32 i;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    if (self->mShines) {
        prim->mAlpha = 0x44;
    } else {
        prim->mAlpha = 0x42;
    }
    vertex = prim->mVertices[0];
    for (i = 0; i < kCorners; i++) {
        vertex->r = self->mRed;
        vertex->g = self->mGreen;
        vertex->b = self->mBlue;
        vertex->a = 0;
        if (i % 4 == 0) {
            vertex->u = 0;
            vertex->v = 0x1000;
        } else if (i % 4 == 1) {
            vertex->u = 0x1000;
            vertex->v = 0x1000;
        } else if (i % 4 == 2) {
            vertex->u = 0;
            vertex->v = 0;
        } else if (i % 4 == 3) {
            vertex->u = 0x1000;
            vertex->v = 0;
        }
        vertex->q = 0x1000;
        vertex->mFlags = 0xFFF;
        vertex++;
    }
    memset(prim->mPoints[0], 0, kCorners * sizeof(Vec4));
    memcpy(prim->mPoints[1], prim->mPoints[0], kCorners * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kCorners * sizeof(PrimVertex));
    return 1;
}

static s32 BloodSplatMakePrim(BloodSplat* self, s32 kind) {
    u32 names[kPictures] = {0x33D5C6, 0x53D5C4, 0xA3D5C4, 0x43D5C6, 0x53D5C6, 0x63D5C6, 0x73D5C6, 0x83D5C6};
    Prim* prim;
    Texture* texture;

    if (kind < 0) {
        kind = 0;
    } else if (kind >= kPictures) {
        kind = kPictures - 1;
    }
    prim = self->mPrim = PrimNew(0xA0002, kSplats, kCorners, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(names[kind]);
    if (texture == NULL) {
        return -1;
    }
    BloodSplatMakeVertices(prim, texture, self);
    prim->mFlags |= 0xE000;
    return 0;
}

void* NewBloodSplat(Matrix* matrix, u32 color, s32 kind, s32 follows, s32 shines, f32 width, f32 height, f32 frames) {
    BloodSplat* self = ActorNew(6, kActorNoLowMemory, sizeof(BloodSplat), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BloodSplatUpdate, (ActorFunc)BloodSplatEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        BloodSplatInit(self, matrix, color, follows, shines, width, height, frames);
        if (BloodSplatMakePrim(self, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
