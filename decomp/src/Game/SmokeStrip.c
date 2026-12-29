#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/SmokeStrip.h"
#include "Sdk/MTX.h"

/* A strip of smoke (a guess) that rises from a place: 32 pairs of points. In each frame all of them move on by one, and a new pair starts at
   the end, its direction and its width wandering at random. */

enum { kPairs = 32 };

typedef struct SmokeStrip {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    Matrix* mMatrix;                /* 0x034  what mAt is relative to, or NULL */
    Vec4 mAt;                       /* 0x038 */
    s32 mFrames;                    /* 0x048 */
    s32 mFramesLeft;                /* 0x04C */
    Vec4 mStart;                    /* 0x050  mAt in the world */
    Vec4 mPlaces[kPairs];           /* 0x060  the newest is the last */
    Vec4 mVelocities[kPairs];       /* 0x260 */
    f32 mAlphas[kPairs];            /* 0x460 */
    f32 mWidths[kPairs];            /* 0x4E0 */
    f32 mTurnX;                     /* 0x560  -256 to 256: of 4096 */
    f32 mTurnY;                     /* 0x564 */
    f32 mMoreWidth;                 /* 0x568 */
    f32 x56c_;                      /* 0x56C  1 */
    f32 mMostWidth;                 /* 0x570  of mMoreWidth */
    f32 mSpeed;                     /* 0x574 */
} SmokeStrip;
CHECK_SIZEOF(SmokeStrip, 0x578);

static Vec4 sUp = {0.0f, 1.0f, 0.0f, 0.0f};
static Vec4 sForward = {0.0f, 0.0f, 1.0f, 0.0f};

static void SmokeStripMove(SmokeStrip* self) {
    Matrix matrix;
    Vec4 edges[2] = {{0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}};
    Angles turn;
    s32 i;
    Vec4* place;
    Vec4* nextPlace;
    Vec4* velocity;
    Vec4* nextVelocity;
    Vec4* point;
    Vec4* back = &gChannels[0].mCamera.mRow[2];
    PrimVertex* vertex;
    f32* width;
    f32* alpha;
    Prim* prim = self->mPrim;

    prim->mBuffer ^= 1;
    point = prim->mPoints[prim->mBuffer];
    vertex = prim->mVertices[prim->mBuffer];
    place = self->mPlaces;
    velocity = self->mVelocities;
    nextPlace = place + 1;
    nextVelocity = velocity + 1;
    width = self->mWidths;
    alpha = self->mAlphas;
    for (i = 0; i < kPairs - 1; i++) {
        PSVEC4Add(nextPlace, nextVelocity, place);
        *velocity = *nextVelocity;
        *width = width[1];
        fn_7F22F204(&matrix, back, velocity, place);
        edges[0].x = *width;
        edges[1].x = -*width;
        TransformSet(&matrix);
        TransformPoints(edges, point, 2);
        *alpha = alpha[1] - 1.0f;
        if (*alpha < 0.0f) {
            *alpha = 0.0f;
        }
        vertex[0].a = vertex[1].a = (s32)*alpha;
        place++;
        velocity++;
        nextPlace++;
        nextVelocity++;
        width++;
        alpha++;
        point += 2;
        vertex += 2;
    }
    vertex[0].a = vertex[1].a = 0;
    *place = self->mStart;
    fn_7F22F204(&matrix, &sUp, &sForward, place);
    turn.x = AbsF(self->mTurnX);
    turn.y = AbsF(self->mTurnY);
    turn.z = 0;
    velocity->x = 0.0f;
    velocity->y = 0.0f;
    velocity->z = self->mSpeed;
    velocity->w = 0.0f;
    TransformSet(&matrix);
    TransformTurn(&turn);
    TransformDirections(velocity, velocity, 1);
    *width = 4.0f + AbsF(self->mMoreWidth);
    *alpha = 32.0f * self->mFramesLeft / self->mFrames;
    fn_7F22F204(&matrix, back, velocity, place);
    edges[0].x = *width;
    edges[1].x = -*width;
    TransformSet(&matrix);
    TransformPoints(edges, point, 2);
    self->mTurnX += 10.0f * Random01();
    if (self->mTurnX > 256.0f) {
        self->mTurnX = -256.0f;
    }
    self->mTurnY += 10.0f * Random01();
    if (self->mTurnY > 256.0f) {
        self->mTurnY = -256.0f;
    }
    self->mMoreWidth += 0.1f * Random01();
    if (self->mMoreWidth > self->mMostWidth) {
        self->mMoreWidth -= 2.0f * self->mMostWidth;
    }
}

static void SmokeStripUpdate(SmokeStrip* self) {
    if (self->mMatrix != NULL) {
        TransformSet(self->mMatrix);
        TransformPoints(&self->mAt, &self->mStart, 1);
    } else {
        self->mStart = self->mAt;
    }
    SmokeStripMove(self);
    if (--self->mFramesLeft < 0) {
        self->mPrim->mFlags |= 0x3000;
        ActorEnd(self);
    }
}

static void SmokeStripEnd(SmokeStrip* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static Prim* SmokeStripMakePrim(SmokeStrip* self, u32 textureName) {
    Prim* prim;
    Vec4* place = self->mPlaces;
    Vec4* velocity = self->mVelocities;
    f32* width = self->mWidths;
    f32* alpha = self->mAlphas;
    s32 i;
    Texture* texture;
    Vec4* point;
    Vec4* otherPoint;
    PrimVertex* vertex;
    PrimVertex* other;

    texture = TextureFind(textureName);
    if (texture == NULL) {
        return NULL;
    }
    prim = PrimNew(0xB0002, 1, 2 * kPairs, 0);
    if (prim == NULL) {
        return NULL;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    prim->mFlags |= 0xE000;
    point = prim->mPoints[0];
    otherPoint = prim->mPoints[1];
    vertex = prim->mVertices[0];
    other = prim->mVertices[1];
    for (i = 0; i < 2 * kPairs; i++) {
        *point = self->mStart;
        *otherPoint = self->mStart;
        vertex->r = 0x80;
        vertex->g = 0x80;
        vertex->b = 0x80;
        vertex->a = 0x40;
        vertex->q = 0x1000;
        vertex->mFlags = i < 2 ? 0x8FFF : 0xFFF;
        vertex->u = i & 1 ? 0x1000 : 0;
        vertex->v = (s32)(4096.0f * (i / 2 / 32.0f));
        *other = *vertex;
        if (i < kPairs) {
            *place++ = self->mStart;
            *velocity++ = lbl_7F493220;
            *width++ = 0.0f;
            *alpha++ = 0.0f;
        }
        point++;
        otherPoint++;
        vertex++;
        other++;
    }
    self->mTurnX = 256.0f * Random01();
    self->mTurnY = 256.0f * Random01();
    self->mMoreWidth = 0.0f;
    return prim;
}

static s32 SmokeStripInit(SmokeStrip* self, Matrix* matrix, Vec4* at, s32 frames) {
    self->mAt = *at;
    self->mMatrix = matrix;
    self->mFrames = frames;
    self->mFramesLeft = frames;
    self->x56c_ = 1.0f;
    if (self->mMatrix != NULL) {
        TransformSet(self->mMatrix);
        TransformPoints(&self->mAt, &self->mStart, 1);
    } else {
        self->mStart = self->mAt;
    }
    self->mPrim = SmokeStripMakePrim(self, 0x108E1D);
    if (self->mPrim == NULL) {
        return -1;
    }
    return 0;
}

void* fn_7F21DAD0(Matrix* matrix, Vec4* at, s32 frames, f32 speed, f32 width) {
    SmokeStrip* self;

    self = ActorNew(9, 0x1000, sizeof(SmokeStrip), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokeStripUpdate, (ActorFunc)SmokeStripEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mSpeed = speed;
        self->mMostWidth = width;
        if (SmokeStripInit(self, matrix, at, frames) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
