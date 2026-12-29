#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Transform.h"
#include "Game/Shreds.h"
#include "Runtime/String.h"

/* Twelve small shreds that are thrown up at a place, each a square of four points that fly on their own, and fall while they fade. */

enum { kShreds = 12, kCorners = 4, kPoints = kShreds * kCorners, kLife = 60 };

typedef struct Shreds {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    Matrix mPlace;                  /* 0x034 */
    Vec4 mSpeeds[kPoints];          /* 0x074 */
    s32 mTime;                      /* 0x374  counts down */
} Shreds;
CHECK_SIZEOF(Shreds, 0x378);

/* what ShredsMake keeps in the scratchpad */
typedef struct ShredWork {
    Vec4 mCorners[kCorners];        /* 0x00  the way each corner flies */
    f32 u0, v0, u1, v1;             /* 0x40 */
} ShredWork;

static void ShredsMove(Shreds* self) {
    Vec4* point;
    Vec4* speed;
    s32 i;

    speed = self->mSpeeds;
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    i = kPoints;
    while (--i >= 0) {
        PSVEC4Add(point, speed, point);
        point++;
        speed->y += -0.5f;
        speed++;
    }
}

static void ShredsUpdate(Shreds* self) {
    Prim* prim = self->mPrim;
    PrimVertex* vertex;
    u16 alpha;
    s32 i;

    if (self->mTime < 0) {
        ActorEnd(self);
    }
    prim->mBuffer ^= 1;
    memcpy(prim->mPoints[prim->mBuffer], prim->mPoints[1 - prim->mBuffer], kPoints * sizeof(Vec4));
    ShredsMove(self);
    vertex = prim->mVertices[prim->mBuffer];
    alpha = self->mTime * 48 / kLife;
    i = kPoints;
    while (--i >= 0) {
        vertex->a = (i & 3) == 0 ? 0 : alpha;
        vertex++;
    }
    self->mTime--;
}

static void ShredsEnd(Shreds* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static void ShredsMake(Shreds* self, Texture* texture) {
    ShredWork* work = (ShredWork*)&gScratchpad[0x840];
    Vec4* points = self->mPrim->mPoints[0];
    PrimVertex* vertices = self->mPrim->mVertices[0];
    Vec4* speeds = self->mSpeeds;
    s32 i, k;
    f32 z;
    Angles turn;

    work->u0 = texture->mU;
    work->v0 = texture->mV;
    work->u1 = texture->mScaleU + texture->mU;
    work->v1 = texture->mScaleV + texture->mV;
    self->mPlace.mRow[3].y += 20.0f;
    for (i = 0; i < kShreds; i++) {
        for (k = 0; k < kCorners; k++) {
            *points++ = self->mPlace.mRow[3];
        }
        z = 15.0f * (2.0f * Random01() + 0.2f);
        work->mCorners[0].x = 0.0f;
        work->mCorners[0].y = 0.0f;
        work->mCorners[0].z = z;
        work->mCorners[1].x = 15.0f * (Random01() * 0.25f + 0.2f);
        work->mCorners[1].y = 0.0f;
        work->mCorners[1].z = z * 0.5f;
        work->mCorners[2].x = -15.0f * (Random01() * 0.25f + 0.2f);
        work->mCorners[2].y = 0.0f;
        work->mCorners[2].z = z * 0.5f;
        work->mCorners[3].x = 0.0f;
        work->mCorners[3].y = 0.0f;
        work->mCorners[3].z = z * 0.125f;
        TransformSet(&self->mPlace);
        turn.x = -((u32)Random() % 0x300 + 0x280);
        turn.y = Random() & 0xFFF;
        turn.z = 0;
        TransformTurn(&turn);
        TransformDirections(work->mCorners, speeds, kCorners);
        speeds += kCorners;

#define CORNER(n, atU, atV, flags)      \
    vertices[n].u = 4096.0f * atU;      \
    vertices[n].v = 4096.0f * atV;      \
    vertices[n].q = 0x1000;             \
    vertices[n].mFlags = flags;         \
    vertices[n].r = 255;                \
    vertices[n].g = 255;                \
    vertices[n].b = 255;                \
    vertices[n].a = 48
        CORNER(0, work->u0, work->v0, 0x8FFF);
        CORNER(1, work->u1, work->v0, 0x8FFF);
        CORNER(2, work->u0, work->v1, 0xFFF);
        CORNER(3, work->u1, work->v1, 0xFFF);
        vertices += kCorners;
    }
}

static s32 ShredsInit(Shreds* self, const Matrix* place) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0xB0002, kShreds, kCorners, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0x98909E);
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    self->mPlace = *place;
    self->mTime = kLife;
    ShredsMake(self, texture);
    memcpy(prim->mPoints[1], prim->mPoints[0], kPoints * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPoints * sizeof(PrimVertex));
    return 0;
}

void* NewShreds(const Matrix* place) {
    Shreds* self = ActorNew(6, kActorNoLowMemory, sizeof(Shreds), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ShredsUpdate, (ActorFunc)ShredsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ShredsInit(self, place) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
