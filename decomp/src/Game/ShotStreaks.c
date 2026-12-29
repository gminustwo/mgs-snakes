#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/AxisTurn.h"
#include "Game/ShotStreaks.h"
#include "Runtime/String.h"

enum { kStreaks = 8 };

/* 0 to n - 1; rand gives 15 bits */
#define RANDOM(n) ((u32)(rand() * (n)) >> 15)

typedef struct ShotStreaks {
    Actor mActor;                   /* 0x00 */
    Matrix mGun;                    /* 0x30 */
    Prim* mPrim;                    /* 0x70 */
} ShotStreaks;
CHECK_SIZEOF(ShotStreaks, 0x74);

/* The four corners of a line as wide as this, as the camera sees it. */
static void StreakCorners(Vec4* corners, Vec4* from, Vec4* to, f32 width) {
    Vec4 a, b, way;

    TransformSet(&gChannels[0].mWorldToScreen);
    TransformPoints(from, &a, 1);
    TransformPoints(to, &b, 1);
    way.x = b.y * a.w - a.y * b.w;
    way.y = a.x * b.w - b.x * a.w;
    way.z = 0.0f;
    way.w = 0.0f;
    VecNormalize(&way, &way);
    a.x = -way.y;
    a.y = way.x;
    a.z = 0.0f;
    a.w = 0.0f;
    TransformSet(&gChannels[0].mCamera);
    TransformDirections(&way, &way, 1);
    TransformDirections(&a, &a, 1);
    PSVEC4Scale(&way, &way, width);
    PSVEC4Scale(&a, &a, width);
    PSVEC4Add(to, &way, &corners[0]);
    PSVEC4Subtract(to, &way, &corners[1]);
    PSVEC4Add(from, &way, &corners[2]);
    PSVEC4Subtract(from, &way, &corners[3]);
    PSVEC4Add(&corners[0], &a, &corners[0]);
    PSVEC4Add(&corners[1], &a, &corners[1]);
    PSVEC4Subtract(&corners[2], &a, &corners[2]);
    PSVEC4Subtract(&corners[3], &a, &corners[3]);
}

static void ShotStreaksUpdate(ShotStreaks* self) {
    Matrix turn;
    Vec4 at, from, to;
    Vec4* points;
    s32 i;

    self->mPrim->mBuffer ^= 1;
    points = self->mPrim->mPoints[self->mPrim->mBuffer];
    at.x = 0.0f;
    at.y = 0.0f;
    at.z = 0.0f;
    at.w = 1.0f;
    MatrixApply(&self->mGun, &at, &from);
    for (i = 0; i < 4 * kStreaks; i += 4) {
        at.x = (s32)RANDOM(256);
        at.y = -1500.0f;
        at.z = 0.0f;
        at.w = 1.0f;
        MatrixAbout(&turn, 0.0f, 1.0f, 0.0f, TurnToRadians(RANDOM(4096)));
        MatrixApply(&turn, &at, &at);
        MatrixApply(&self->mGun, &at, &to);
        StreakCorners(points, &from, &to, 300.0f);
        points += 4;
    }
    self->mPrim->mFlags &= ~0x3000;
    ActorEnd(self);
}

static void ShotStreaksEnd(ShotStreaks* self) {
    PrimDelete(self->mPrim);
}

/* The picture has four streaks: u0, v0, u1, v1 of each. */
static Vec4 sStreakPictures[4] = {
    {0.0f, 0.0f, 0.5f, 0.5f},
    {0.5f, 0.0f, 1.0f, 0.5f},
    {0.0f, 0.5f, 0.5f, 1.0f},
    {0.5f, 0.5f, 1.0f, 1.0f}
};

static s32 ShotStreaksInit(ShotStreaks* self, const Matrix* gun) {
    void* texture;
    Prim* prim;
    PrimVertex* vertex;
    Vec4* points;
    s32 buffer, i;

    self->mGun = *gun;
    texture = TextureFind(0x4407D7);
    prim = self->mPrim = PrimNew(0xB0002, 1, 4 * kStreaks, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    for (buffer = 0; buffer < 2; buffer++) {
        vertex = prim->mVertices[buffer];
        points = prim->mPoints[buffer];
        for (i = 0; i < 4 * kStreaks; i += 4) {
            s32 picture = RANDOM(4);
            f32 u0 = 4096.0f * sStreakPictures[picture].x;
            f32 v0 = 4096.0f * sStreakPictures[picture].y;
            f32 u1 = 4096.0f * sStreakPictures[picture].z;
            f32 v1 = 4096.0f * sStreakPictures[picture].w;

            points[0] = points[1] = points[2] = points[3] = lbl_7F493220;
            vertex[0].r = 0x80;
            vertex[0].g = 0x80;
            vertex[0].b = 0x80;
            vertex[0].a = 0x50;
            vertex[1].r = 0x80;
            vertex[1].g = 0x80;
            vertex[1].b = 0x80;
            vertex[1].a = 0x50;
            vertex[2].r = 0x80;
            vertex[2].g = 0x80;
            vertex[2].b = 0x80;
            vertex[2].a = 0x50;
            vertex[3].r = 0x80;
            vertex[3].g = 0x80;
            vertex[3].b = 0x80;
            vertex[3].a = 0x50;
            vertex[0].u = u0;
            vertex[0].v = v0;
            vertex[0].q = 0x1000;
            vertex[1].u = u1;
            vertex[1].v = v0;
            vertex[1].q = 0x1000;
            vertex[2].u = u0;
            vertex[2].v = v1;
            vertex[2].q = 0x1000;
            vertex[3].u = u1;
            vertex[3].v = v1;
            vertex[3].q = 0x1000;
            vertex[0].mFlags = 0x8FFF;
            vertex[1].mFlags = 0x8FFF;
            vertex[2].mFlags = 0xFFF;
            vertex[3].mFlags = 0xFFF;
            points += 4;
            vertex += 4;
        }
    }
    prim->mFlags |= 0x3000;
    return 0;
}

void* NewShotStreaks(const Matrix* gun) {
    ShotStreaks* self = ActorNew(8, 0x2000, sizeof(ShotStreaks), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ShotStreaksUpdate, (ActorFunc)ShotStreaksEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ShotStreaksInit(self, gun) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
