#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/FlatSquare.h"
#include "Runtime/String.h"

/* A picture on a square that stands in the world, across its matrix' x and y. */

typedef struct FlatSquare {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Matrix mAt;                     /* 0x34 */
    Vec4 mPoints[4];                /* 0x74  in the world */
} FlatSquare;
CHECK_SIZEOF(FlatSquare, 0xB4);

static void FlatSquareUpdate(FlatSquare* self) {
    Vec4* point;
    s32 i;

    self->mPrim->mBuffer ^= 1;
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    for (i = 0; i < 4; i++) {
        point->x = self->mPoints[i].x;
        point->y = self->mPoints[i].y;
        point->z = self->mPoints[i].z;
        point++;
    }
}

static void FlatSquareEnd(FlatSquare* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static void FlatSquarePlace(FlatSquare* self, Matrix* at, f32 size) {
    Vec4 turned[1][4];
    Vec4 corners[1][4] = {{
        {700.0f, 700.0f, 0.0f, 0.0f},
        {700.0f, -700.0f, 0.0f, 0.0f},
        {-700.0f, 700.0f, 0.0f, 0.0f},
        {-700.0f, -700.0f, 0.0f, 0.0f}
    }};
    s32 i, k;

    self->mAt = *at;
    for (k = 0; k < 1; k++) {
    for (i = 0; i < 4; i++) {
        corners[k][i].x = size * corners[k][i].x;
        corners[k][i].y = size * corners[k][i].y;
        corners[k][i].z = size * corners[k][i].z;
        TransformSet(&self->mAt);
        TransformDirections(&corners[k][i], &turned[k][i], 1);
        self->mPoints[i].x = self->mAt.mRow[3].x + turned[k][i].x;
        self->mPoints[i].y = self->mAt.mRow[3].y + turned[k][i].y;
        self->mPoints[i].z = self->mAt.mRow[3].z + turned[k][i].z;
    }
    }
}

static s32 FlatSquareMakePrim(Prim* prim, Texture* texture, s32 blend, u32 color) {
    Vec4* point;
    PrimVertex* vertex;
    f32 r, g, b, a;
    s32 i;

    if ((u32)blend != 0x42) {
        r = (s32)(color & 0xFF);
        g = (s32)(color >> 8 & 0xFF);
        b = (s32)(color >> 16 & 0xFF);
        a = (s32)(color >> 24);
        prim->mPriority = 0;
    } else {
        /* taken from what is behind it: the other way round, but not quite */
        f32 fromR, fromG, most, fromB;

        fromR = (s32)(color & 0xFF);
        fromG = (s32)(color >> 8 & 0xFF);
        most = fromR;
        if (most <= fromG) {
            most = fromG;
        }
        fromB = (s32)(color >> 16 & 0xFF);
        if (most <= fromB) {
            most = fromB;
        }
        a = (s32)(color >> 24);
        r = 0.1f * most + (most - fromR);
        g = 0.1f * most + (most - fromG);
        b = 0.1f * most + (most - fromB);
        if (r > 255.0f) {
            r = 255.0f;
        }
        if (g > 255.0f) {
            g = 255.0f;
        }
        if (b > 255.0f) {
            b = 255.0f;
        }
        prim->mPriority = -1000;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = blend;
    point = prim->mPoints[0];
    vertex = prim->mVertices[0];
    for (i = 0; i < 4; i++) {
        point->x = 0.0f;
        point->y = 0.0f;
        point->z = 0.0f;
        if (i % 4 == 0) {
            vertex->u = vertex->v = 0;
        } else if (i % 4 == 1) {
            vertex->v = 0;
            vertex->u = 0x1000;
        } else if (i % 4 == 2) {
            vertex->v = 0x1000;
            vertex->u = 0;
        } else if (i % 4 == 3) {
            vertex->u = vertex->v = 0x1000;
        }
        vertex->q = 0x1000;
        vertex->mFlags = 0xFFF;
        vertex->r = r;
        vertex->g = g;
        vertex->b = b;
        vertex->a = a;
        point++;
        vertex++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], 4 * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], 4 * sizeof(PrimVertex));
    return 1;
}

static s32 FlatSquareInit(FlatSquare* self, s32 blend, u32 texture, u32 color) {
    Prim* prim;
    Texture* found;

    prim = self->mPrim = PrimNew(kPrimStrip | kPrimTextured | kPrimBlended, 1, 4, 0);
    if (prim == NULL) {
        return -1;
    }
    found = TextureFind(texture);
    if (found == NULL) {
        return -1;
    }
    FlatSquareMakePrim(prim, found, blend, color);
    prim->mFlags |= 0xE000;
    return 0;
}

void* NewFlatSquare(Matrix* at, s32 blend, u32 texture, f32 size, u32 color) {
    FlatSquare* self = ActorNew(6, kActorNoLowMemory, sizeof(FlatSquare), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FlatSquareUpdate, (ActorFunc)FlatSquareEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        FlatSquarePlace(self, at, size);
        if (FlatSquareInit(self, blend, texture, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
