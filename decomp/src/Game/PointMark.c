#include "Game/PointMark.h"
#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Marks a place with a dot, or a matrix with its axes in red, green and blue, for one frame. */

typedef struct PointMark {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
} PointMark;
CHECK_SIZEOF(PointMark, 0x34);

static void PointMarkUpdate(PointMark* self) {
    ActorEnd(self);
}

static void PointMarkEnd(PointMark* self) {
    PrimDelete(self->mPrim);
}

#define END(n, red, green, blue, flags) \
    vertices[n].q = 0x1000;             \
    vertices[n].mFlags = flags;         \
    vertices[n].r = red;                \
    vertices[n].g = green;              \
    vertices[n].b = blue;               \
    vertices[n].a = 0x80

/* From the matrix' place along one of its rows. */
#define AXIS(n, row, red, green, blue)                      \
    points[2 * n] = axes->mRow[3];                          \
    PSVEC4Scale(&axes->mRow[row], &way, size);              \
    PSVEC4Add(&axes->mRow[3], &way, &points[2 * n + 1]);    \
    END(2 * n, red, green, blue, 0x8FFF);                   \
    END(2 * n + 1, red, green, blue, 0xFFF)

static s32 PointMarkInit(PointMark* self, Vec4* at, Matrix* axes, u32 color, f32 size, f32 nearer) {
    Prim* prim;

    if (at == NULL && axes == NULL) {
        return -1;
    }
    if (at != NULL) {
        prim = self->mPrim = PrimNew(kPrimSprites | kPrimBlended, 1, 1, 0);
    } else if (axes != NULL) {
        prim = self->mPrim = PrimNew(kPrimLines | kPrimBlended, 3, 2, 0);
    } else {
        return -1;
    }
    if (prim == NULL) {
        return -1;
    }
    prim->mAlpha = 0x44;
    prim->mPriority = nearer;
    {
        Vec4 way = lbl_7F493220;

        if (at != NULL) {
            prim->mPoints[0][0] = *at;
            ((PrimSprite*)prim->mVertices[0])->mWidth = size;
            ((PrimSprite*)prim->mVertices[0])->mHeight = size;
            ((PrimSprite*)prim->mVertices[0])->r = color;
            ((PrimSprite*)prim->mVertices[0])->g = color >> 8;
            ((PrimSprite*)prim->mVertices[0])->b = color >> 16;
            ((PrimSprite*)prim->mVertices[0])->a = color >> 24;
            memcpy(prim->mPoints[1], prim->mPoints[0], sizeof(Vec4));
            memcpy(prim->mVertices[1], prim->mVertices[0], sizeof(PrimSprite));
        } else if (axes != NULL) {
            Vec4* points = prim->mPoints[0];
            PrimVertex* vertices = prim->mVertices[0];

            AXIS(0, 0, 0xFF, 0, 0);
            AXIS(1, 1, 0, 0xFF, 0);
            AXIS(2, 2, 0, 0, 0xFF);
            memcpy(prim->mPoints[1], prim->mPoints[0], 6 * sizeof(Vec4));
            memcpy(prim->mVertices[1], prim->mVertices[0], 6 * sizeof(PrimVertex));
        }
    }
    return 1;
}

void* NewPointMark(Vec4* at, Matrix* axes, u32 color, f32 size, f32 nearer) {
    PointMark* self = ActorNew(9, kActorNoLowMemory, sizeof(PointMark), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)PointMarkUpdate, (ActorFunc)PointMarkEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (PointMarkInit(self, at, axes, color, size, nearer) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
