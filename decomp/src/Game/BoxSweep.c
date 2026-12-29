#include "Engine/GameState.h"
#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Scratchpad.h"
#include "Engine/Matrix.h"
#include "Game/BoxSweep.h"
#include "Game/BoxSweepTest.h"
#include "Game/PutTools.h"
#include "Game/Target.h"

/* Moves a box one step through a list of boxes. The first thing it meets is found with the tests of Game/BoxSweepTest.c. */

extern CollideBox* lbl_7F48DB10[];  /* the lists of the map parts, by the script's 'D' */

Vec4 lbl_805814A0;
s32 lbl_805814B4;
f32 lbl_805814B8;
s32 lbl_805814BC;
f32 lbl_805814D4;
CollideBox* lbl_805814F8[kAddedBoxes];
s32 lbl_805815F8;

static s32 sTurnedAt;               /* 805814B0  the frame (and list) for which the turned boxes were placed */
static s32 lbl_805814C0;
static Vec4 sNormal;                /* 805814C4  of the wall that was met */
Vec4 lbl_805814D8;                  /* where the last box stopped */
f32 lbl_805814E8;                   /* the part of the way that is free, */
s32 lbl_805814EC;                   /* what ends it: kSweep... */
CollideBox* lbl_805814F0;           /* and whose wall it is */

Vec4 lbl_7F48A658 = {1.0000001f, 1.0000001f, 1.0000001f, 1.0f};
static Vec4 sOnes = {1.0f, 1.0f, 1.0f, 0.0f};

static void CollideBoxMeasure(CollideBox* box) {
    box->mSize.w = PSVECDotProduct(&box->mSize, &box->mSize);
}

CollideBox* fn_7F329F4C(s32 number) {
    CollideBox* box;

    for (box = lbl_7F48DB10[number]; box->mFlags != 0; box++) {
        CollideBoxMeasure(box);
        PSMTX44Copy(&box->mLocal, &box->mMatrix);
        MatrixInvert(&box->mMatrix, &box->mInverse);
    }
    lbl_805814F0 = NULL;
    lbl_805814BC = lbl_805814C0 = sTurnedAt = lbl_805814EC = 0;
    return lbl_7F48DB10[number];
}

CollideBox* fn_7F329FF8(s32 flags, Matrix* parent, const Matrix* matrix, Vec4* size, Vec4* place, s32 r8) {
    s32 i;
    CollideBox* box;

    if (lbl_805815F8 < kAddedBoxes) {
        for (i = 0; i < kAddedBoxes; i++) {
            if (lbl_805814F8[i] == NULL) {
                box = GV_AllocMemory(sizeof(CollideBox));
                if (box != NULL) {
                    box->mFlags = flags;
                    box->mParent = parent;
                    if (matrix == NULL) {
                        matrix = &kIdentity;
                    }
                    PSMTX44Copy(matrix, &box->mLocal);
                    if (place != NULL) {
                        *(Vec*)&box->mLocal.mRow[3] = *(Vec*)place;
                    }
                    PSMTX44Copy(&box->mLocal, &box->mMatrix);
                    MatrixInvert(&box->mMatrix, &box->mInverse);
                    box->mSize = *(size != NULL ? size : &sOnes);
                    CollideBoxMeasure(box);
                    lbl_805814F8[i] = box;
                    lbl_805815F8++;
                    return box;
                }
            }
        }
    }
    return NULL;
}

s32 fn_7F32A140(CollideBox* box) {
    s32 i;

    if (box != NULL) {
        for (i = kAddedBoxes; --i >= 0;) {
            if (lbl_805814F8[i] == box) {
                lbl_805814F8[i] = NULL;
                lbl_805815F8--;
                GV_FreeMemory(box);
                return 0;
            }
        }
    }
    return 1;
}

/* One box of the list; what it finds is kept if it is nearer. "far": the square of a distance that nothing beyond is met at */
static void SweepAgainst(CollideBox* box, Vec4* at, Vec4* way, Vec4* bounce, Vec4* size, f32 far) {
    Vec4 sum, part;
    Vec4* end = (Vec4*)&gScratchpad[0x3FF0];
    Vec4* from = (Vec4*)&gScratchpad[0x3FE0];
    Vec4* step = (Vec4*)&gScratchpad[0x3FD0];
    Matrix* matrix = &box->mMatrix;
    s32 isNearer, where;

    if (box->mFlags & kCollideTurned) {
        MatrixApply(&box->mInverse, at, from);
    } else {
        PSVEC4Subtract(at, &box->mLocal.mRow[3], from);
    }
    if (PSVECDotProduct(from, from) > far + box->mSize.w) {
        return;
    }
    if (box->mFlags & kCollideTurned) {
        MatrixApply(&box->mInverse, way, step);
    } else {
        *step = *way;
    }
    PSVEC4Add(from, step, end);
    lbl_805814BC = 0;
    lbl_805814B8 = 1.0f;
    lbl_805814B4 = 0;
    switch (box->mFlags & kCollideKind) {
    case kCollideOutside:
        where = fn_7F32ABE4(box, end, from, size, &sum, &part);
        fn_7F32AEA4(box, matrix, end, from, step, &sum, &part, where);
        break;
    case kCollideInside:
        fn_7F32B200(box, matrix, end, from, step, &sum, &part, fn_7F32AD40(box, end, from, size, &sum, &part));
        break;
    case kCollideOpenX:
        fn_7F32B41C(box, matrix, end, from, step, size, 0);
        break;
    case kCollideOpenY:
        fn_7F32B41C(box, matrix, end, from, step, size, 1);
        break;
    case kCollideOpenZ:
        fn_7F32B41C(box, matrix, end, from, step, size, 2);
        break;
    }
    if (lbl_805814BC == 0) {
        return;
    }
    if (lbl_805814EC & kSweepInside) {
        isNearer = lbl_805814E8 < lbl_805814B8;
    } else {
        isNearer = lbl_805814E8 > lbl_805814B8 || (lbl_805814BC & kSweepInside);
    }
    if (isNearer || (lbl_805814B4 & kSideOwnNormal)) {
        lbl_805814F0 = box;
        lbl_805814EC |= lbl_805814BC;
        lbl_805814E8 = lbl_805814B8;
        if (lbl_805814B4 & kSideOwnNormal) {
            sNormal = lbl_805814A0;
        } else {
            PSVEC4Scale(&matrix->mRow[lbl_805814B4 & 3], &sNormal, lbl_805814B4 & kSideHigh ? 1.0f : -1.0f);
        }
    }
}

static void CollideBoxPlace(CollideBox* box);

s32 fn_7F32A51C(CollideBox* boxes, Vec4* at, Vec4* way, Vec4* bounce, Vec4* size) {
    Vec4 step;
    s32 now;
    f32 far;
    CollideBox** added;
    s32 count;
    CollideBox* box;

    way->w = 0.0f;
    at->w = 1.0f;
    far = PSVECDotProduct(way, way);
    lbl_805814F0 = NULL;
    lbl_805814EC &= ~0xFFFF;
    lbl_805814E8 = 1.0f;
    lbl_805814D4 = sqrtf(far);
    far += PSVECDotProduct(size, size);
    if (far < 120000.0f) {
        far = 120000.0f;
    }
    if (sTurnedAt != (now = gState->x108_ + (s32)boxes)) {
        sTurnedAt = now;
        if (!(lbl_805814EC & kSweepListOnly)) {
            added = lbl_805814F8;
            for (count = lbl_805815F8; count > 0; added++) {
                if (*added != NULL) {
                    CollideBoxPlace(*added);
                    count--;
                }
            }
        }
    }
    if (!(lbl_805814EC & kSweepListOnly)) {
        added = lbl_805814F8;
        for (count = lbl_805815F8; count > 0; added++) {
            if (*added != NULL) {
                SweepAgainst(*added, at, way, bounce, size, far);
                count--;
            }
        }
    }
    for (box = boxes; box->mFlags != 0; box++) {
        SweepAgainst(box, at, way, bounce, size, far);
    }
    if (lbl_805814EC != 0) {
        PSVEC4Scale(lbl_805814EC & kSweepInside ? &sNormal : way, &step, lbl_805814E8);
        PSVEC4Add(at, &step, at);
        lbl_805814D8 = *at;
        if ((lbl_805814EC & kSweepInside) && (s32)(0.001f * lbl_805814E8) == 0) {
            VecNormalize(&sNormal, &sNormal);
            PSVEC4Scale(&sNormal, way, 0.9f * lbl_805814D4);
        } else {
            if ((step.w = PSVECDotProduct(&sNormal, way)) < 0.0f) {
                PSVEC4Scale(&sNormal, &step, step.w);
                fn_7F115684(&step, &step, bounce);
                PSVEC4Subtract(way, &step, way);
            }
        }
        if (sNormal.y > 0.7f) {
            return 1;
        }
        return 2;
    }
    return 0;
}

static void CollideBoxPlace(CollideBox* box) {
    if ((box->mFlags & kCollideTurned) && box->mParent != NULL) {
        PSMTX44Concat(&box->mLocal, box->mParent, &box->mMatrix);
        MatrixInvert(&box->mMatrix, &box->mInverse);
    }
}

s32 fn_7F32A8B4(Vec4* at, Vec4* way, Vec4* bounce, Vec4* size) {
    lbl_805814EC |= kSweepListOnly;
    return fn_7F32A51C((CollideBox*)gScratchpad, at, way, bounce, size);
}

s32 fn_7F32A900(CollideBox* boxes, Matrix* matrix, Vec4* way, Vec4* bounce, Target* target) {
    Vec4 from, corner, to;
    Vec4 low = {60000.0f, 60000.0f, 60000.0f, 0.0f};
    Vec4 high = {-60000.0f, -60000.0f, -60000.0f, 0.0f};
    s32 met, i;

    MatrixApply(&target->mMatrix, &target->mOffset, &from);
    PSVEC4Add(&from, &target->mPosition, &from);
    *way = from;
    to = target->mOffset;
    to.w = 1.0f;
    MatrixApply(matrix, &to, &to);
    PSVEC4Add(&to, &target->mPosition, &to);
    PSVEC4Subtract(&to, &from, &to);
    corner.w = 0.0f;
    for (i = 8; --i >= 0;) {
        corner.x = i & 1 ? target->mSize.x : -target->mSize.x;
        corner.y = i & 2 ? target->mSize.y : -target->mSize.y;
        corner.z = i & 4 ? target->mSize.z : -target->mSize.z;
        MatrixApply(matrix, &corner, &corner);
        BoxExtend(&low, &high, &corner);
    }
    PSVEC4Subtract(&high, &low, &corner);
    PSVEC4Scale(&corner, &corner, 0.5f);
    met = fn_7F32A51C(boxes, &from, &to, bounce, &corner);
    PSVEC4Subtract(&from, way, way);
    return met;
}

void fn_7F32ABBC(s32 result, f32 part, s32 side) {
    lbl_805814BC |= result;
    lbl_805814B8 = part;
    lbl_805814B4 = side;
}
