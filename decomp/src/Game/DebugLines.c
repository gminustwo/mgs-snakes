#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Game/DebugLines.h"

/* Lines and shapes that are seen for one frame, for the programmers. Its actors have the short header of an older engine: the place of
 * mChild and what follows is the actor's own. */

typedef struct DebugLines {
    ActorListEnd mActor;            /* 0x00 */
    Prim* mLines;                   /* 0x20 */
    Prim* mFaces;                   /* 0x24  shapes with three corners and more: filled */
    s32 x28_;
    s32 mMadeAt;                    /* 0x2C  gFrames */
    s32 mIsEnded;                   /* 0x30 */
    s32 mLife;                      /* 0x34  -1: the frame it is made in */
} DebugLines;
CHECK_SIZEOF(DebugLines, 0x38);

static void DebugLinesUpdate(DebugLines* self) {
    s32 life = self->mLife;

    if (life != -1) {
        life--;
    }
    self->mLife = life;
    if (self->mLife == -1 && self->mMadeAt != gFrames || self->mLife == 0) {
        PrimDelete(self->mLines);
        PrimDelete(self->mFaces);
        ActorEnd(self);
        self->mIsEnded = 1;
    }
}

static void DebugLinesEnd(DebugLines* self) {
    if (!self->mIsEnded) {
        PrimDelete(self->mLines);
        PrimDelete(self->mFaces);
    }
}

static s32 sLife = -1;

/* So many shapes, each of so many corners and closed. */
static s32 DebugLinesInit(DebugLines* self, Vec4* points, s32 count, s32 r, s32 g, s32 b, s32 corners, s32 r10) {
    PrimVertex* vertex2;
    PrimVertex* vertex;
    Vec4* to;
    Texture* texture;
    s32 i;
    PrimVertex* v;
    Vec4* p;
    Vec4* q;
    Prim* prim;
    Vec4* from;
    s32 k;
    s32 n;
    s32 each;

    texture = TextureFind(0x67A570);
    self->mLife = sLife;
    self->mMadeAt = gFrames;
    from = points;
    prim = self->mLines = PrimNew(0xC10001, 1, count * (corners + 1), 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mPriority = 1000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0;
    each = corners + 1;
    k = 0;
    prim->mBuffer ^= 1;
    to = prim->mPoints[prim->mBuffer];
    vertex = prim->mVertices[prim->mBuffer];
    for (i = 0; i < count * (corners + 1); i++) {
        vertex->r = r;
        vertex->g = g;
        vertex->b = b;
        vertex->a = 0x80;
        vertex->q = 0x1000;
        if (i % each == 0) {
            vertex->mFlags = 0x8FFF;
        } else {
            vertex->mFlags = 0xFFF;
        }
        if (k == corners) {
            *to = *points;
            k = 0;
            points += corners;
        } else {
            *to = points[k];
            k++;
        }
        to->w = 1.0f;
        vertex++;
        to++;
    }
    if (corners >= 3) {
        points = from;
        prim = PrimNew(0x890002, count, corners, 0);
        self->mFaces = prim;
        PrimSetTexture(prim, texture);
        prim->mAlpha = 0x48;
        prim->mPriority = 1000;
        prim->mBuffer ^= 1;
        to = prim->mPoints[prim->mBuffer];
        vertex2 = prim->mVertices[prim->mBuffer];
        if (prim == NULL) {
            return -1;
        }
        for (i = 0; i < count; i++) {
            Vec4 first;

            v = vertex2;
            p = points;
            q = to;
            for (n = 0; n < corners; n++) {
                v->r = r;
                v->g = g;
                v->b = b;
                v->a = 0x10;
                v->q = 0x1000;
                if (n < 2) {
                    v->mFlags = 0x8FFF;
                } else {
                    v->mFlags = 0xFFF;
                }
                *q = *p;
                q->w = 1.0f;
                p++;
                v++;
                q++;
            }
            first = to[0];
            to[0] = to[1];
            to[1] = first;
            to += corners;
            vertex2 += corners;
            points += corners;
        }
    }
    return 0;
}

static void* NewDebugLines(Vec4* points, s32 count, s32 r, s32 g, s32 b) {
    DebugLines* self = ActorNew(8, kActorNoLowMemory, sizeof(DebugLines), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DebugLinesUpdate, (ActorFunc)DebugLinesEnd);
        if (DebugLinesInit(self, points, count, r, g, b, 2, 0) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void DebugAxes(Matrix* matrix, f32 length) {
    Vec4 lines[3][2];

    lines[0][0].x = matrix->mRow[3].x;
    lines[0][0].y = matrix->mRow[3].y;
    lines[0][0].z = matrix->mRow[3].z;
    lines[1][0] = lines[0][0];
    lines[2][0] = lines[0][0];
    lines[0][1].x = matrix->mRow[0].x * length + matrix->mRow[3].x;
    lines[0][1].y = matrix->mRow[0].y * length + matrix->mRow[3].y;
    lines[0][1].z = matrix->mRow[0].z * length + matrix->mRow[3].z;
    lines[1][1].x = matrix->mRow[1].x * length + matrix->mRow[3].x;
    lines[1][1].y = matrix->mRow[1].y * length + matrix->mRow[3].y;
    lines[1][1].z = matrix->mRow[1].z * length + matrix->mRow[3].z;
    lines[2][1].x = matrix->mRow[2].x * length + matrix->mRow[3].x;
    lines[2][1].y = matrix->mRow[2].y * length + matrix->mRow[3].y;
    lines[2][1].z = matrix->mRow[2].z * length + matrix->mRow[3].z;
    NewDebugLines(lines[0], 1, 0xFF, 0, 0);
    NewDebugLines(lines[1], 1, 0, 0xFF, 0);
    NewDebugLines(lines[2], 1, 0, 0, 0xFF);
}
