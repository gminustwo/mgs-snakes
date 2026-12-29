#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Game/Effects.h"

/* The edges of a box as lines, to see where something is while the game is tested. RexTest makes two of them. */

enum { kCorners = 8, kEdgePoints = 24 };

/* The prim is written over the actor's mChild: the box was once made for a shorter Actor (a guess). It never has children, so nothing
   comes of it. */
typedef struct TestBox {
    Actor mActor;                   /* 0x00 */
    u8 x30_[0x34];
    Vec4 mPoints[kEdgePoints];      /* 0x64  both ends of each edge */
    s32 x1e4_;
} TestBox;
CHECK_SIZEOF(TestBox, 0x1E8);

#define BOX_PRIM(box) (*(Prim**)&(box)->mActor.mChild)

static void TestBoxUpdate(TestBox* self) {
    ActorEnd(self);
}

static void TestBoxEnd(TestBox* self) {
    if (BOX_PRIM(self) != NULL) {
        PrimHide(BOX_PRIM(self));
        PrimFree(BOX_PRIM(self));
    }
}

static s32 TestBoxInit(TestBox* self, const Matrix* at, const Vec4* max, const Vec4* min, s32 color) {
    Vec4 corners[kCorners];
    Prim* prim;
    PrimVertex* vertices;
    s32 i;
    s32 k;

    for (i = 0; i < kCorners; i++) {
        corners[i].x = i & 1 ? max->x : min->x;
        corners[i].y = i & 2 ? max->y : min->y;
        corners[i].z = i & 4 ? max->z : min->z;
    }
    self->mPoints[0] = corners[0];
    self->mPoints[1] = corners[1];
    self->mPoints[2] = corners[1];
    self->mPoints[3] = corners[3];
    self->mPoints[4] = corners[3];
    self->mPoints[5] = corners[2];
    self->mPoints[6] = corners[2];
    self->mPoints[7] = corners[0];
    self->mPoints[8] = corners[4];
    self->mPoints[9] = corners[5];
    self->mPoints[10] = corners[5];
    self->mPoints[11] = corners[7];
    self->mPoints[12] = corners[7];
    self->mPoints[13] = corners[6];
    self->mPoints[14] = corners[6];
    self->mPoints[15] = corners[4];
    self->mPoints[16] = corners[0];
    self->mPoints[17] = corners[4];
    self->mPoints[18] = corners[1];
    self->mPoints[19] = corners[5];
    self->mPoints[20] = corners[2];
    self->mPoints[21] = corners[6];
    self->mPoints[22] = corners[3];
    self->mPoints[23] = corners[7];
    prim = BOX_PRIM(self) = PrimNew(0x10000 | kPrimBlended2 | kPrimSingle | kPrimLines, 1, kEdgePoints, 0);
    if (prim == NULL) {
        return 1;
    }
    prim->mAlpha = 0x44;
    MatrixTurned(at, &prim->mMatrix);
    prim->mGroups = 0x7FFFFFFF;
    vertices = prim->mVertices[0];
    for (k = 0; k < kEdgePoints; k++) {
        prim->mPoints[0][k] = self->mPoints[k];
        vertices[k].q = 0x1000;
        if (k & 1) {
            vertices[k].mFlags = 0xFFF;
        } else {
            vertices[k].mFlags = 0x8FFF;
        }
        vertices[k].r = color & 0xFF;
        vertices[k].g = color >> 8 & 0xFF;
        vertices[k].b = color >> 16 & 0xFF;
        vertices[k].a = 0x80;
    }
    return 0;
}

/* There for one frame. If there is no memory for the prim, the actor is kept all the same: init says 1 and not -1. */
void* fn_7F2CE284(const Matrix* at, const Vec4* max, const Vec4* min, s32 color) {
    TestBox* self = ActorNew(10, 0x2000, sizeof(TestBox), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)TestBoxUpdate, (ActorFunc)TestBoxEnd);
        if (TestBoxInit(self, at, max, min, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
