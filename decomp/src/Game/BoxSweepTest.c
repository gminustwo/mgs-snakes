#include "Engine/Matrix.h"
#include "Game/BoxSweepTest.h"

/* The tests of Game/BoxSweep.c: a point that moves against one box. */

#define AXIS(v, i) (((f32*)(v))[i])

s32 fn_7F32ABE4(CollideBox* box, Vec4* end, Vec4* from, Vec4* size, Vec4* sum, Vec4* inverse) {
    Vec4 first, last;
    s32 where;

    PSVEC4Add(&box->mSize, size, sum);
    inverse->x = 1.0f / sum->x;
    inverse->y = 1.0f / sum->y;
    inverse->z = 1.0f / sum->z;
    fn_7F115684(&first, from, inverse);
    fn_7F115684(&last, end, inverse);
    where = ((s32)last.x ? 0 : 0x1) | ((s32)last.y ? 0 : 0x10) | ((s32)last.z ? 0 : 0x100);
    where |= ((s32)first.x ? 0 : 0x10000) | ((s32)first.y ? 0 : 0x100000) | ((s32)first.z ? 0 : 0x1000000);
    return where;
}

s32 fn_7F32AD40(CollideBox* box, Vec4* end, Vec4* from, Vec4* size, Vec4* sum, Vec4* inverse) {
    Vec4 first, last;
    s32 where;

    PSVEC4Subtract(&box->mSize, size, sum);
    inverse->x = 1.0f / sum->x;
    inverse->y = 1.0f / sum->y;
    inverse->z = 1.0f / sum->z;
    fn_7F115684(&first, from, inverse);
    fn_7F115684(&last, end, inverse);
    where = ((s32)last.x ? 0x1000 : 0) | ((s32)last.y ? 0x100 : 0) | ((s32)last.z ? 0x10 : 0);
    where |= ((s32)first.x ? 0x10000000 : 0) | ((s32)first.y ? 0x1000000 : 0) | ((s32)first.z ? 0x100000 : 0);
    return where;
}

s32 fn_7F32AEA4(CollideBox* box, Matrix* matrix, Vec4* end, Vec4* from, Vec4* step, Vec4* sum, Vec4* inverse, s32 where) {
    Vec4 at;
    s32 i, crosses;
    f32 part;

    if (where == 0x01110111) {
        for (i = 3; --i >= 0;) {
            f32 depth;

            if (AXIS(from, i) > 0.0f) {
                depth = AXIS(from, i) - AXIS(sum, i) - 0.1f;
            } else {
                depth = 0.1f + (AXIS(from, i) + AXIS(sum, i));
            }
            if (!(lbl_805814BC & kSweepInside) || (s32)(depth / lbl_805814B8) == 0) {
                fn_7F32ABBC(kSweepInside, AXIS(from, i) > 0.0f ? -depth : depth, AXIS(from, i) > 0.0f ? i | kSideHigh : i);
            }
        }
        return 0;
    }
    fn_7F115684(&at, from, end);
    crosses = (at.x < 0.0f || at.y < 0.0f || at.z < 0.0f) ? 1 : 0;
    if ((where & 0x111) == 0x111 || crosses) {
        for (i = 3; --i >= 0;) {
            if (AXIS(step, i) != 0.0f) {
                if (AXIS(step, i) < 0.0f) {
                    part = AXIS(from, i) - AXIS(sum, i) - 0.1f;
                } else {
                    part = 0.1f + (AXIS(from, i) + AXIS(sum, i));
                }
                part /= -AXIS(step, i);
                if (lbl_805814D4 * part >= -50.0f && part < lbl_805814B8) {
                    if (crosses) {
                        PSVEC4Scale(step, &at, part);
                        PSVEC4Add(&at, from, &at);
                        fn_7F115684(&at, &at, inverse);
                        if (i == 0 && (at.y > 1.000001f || at.z > 1.000001f || at.y < -1.000001f || at.z < -1.000001f)) {
                            continue;
                        }
                        if (i == 1 && (at.x > 1.000001f || at.z > 1.000001f || at.x < -1.000001f || at.z < -1.000001f)) {
                            continue;
                        }
                        if (i == 2 && (at.x > 1.000001f || at.y > 1.000001f || at.x < -1.000001f || at.y < -1.000001f)) {
                            continue;
                        }
                    }
                    fn_7F32ABBC(kSweepMeets, part, AXIS(step, i) < 0.0f ? i | kSideHigh : i);
                }
            }
        }
    }
    return where;
}

s32 fn_7F32B200(CollideBox* box, Matrix* matrix, Vec4* end, Vec4* from, Vec4* step, Vec4* sum, Vec4* inverse, s32 where) {
    Vec4 out;
    s32 i;
    f32 part;

    if (where <= 0x3330 && where > 0) {
        for (i = 3; --i >= 0;) {
            if (AXIS(step, i) != 0.0f && (where & (0x3000 >> (i * 4)))) {
                if (AXIS(step, i) > 0.0f) {
                    part = 0.1f + (AXIS(from, i) - AXIS(sum, i));
                } else {
                    part = AXIS(from, i) + AXIS(sum, i) - 0.1f;
                }
                part /= -AXIS(step, i);
                if (lbl_805814D4 * part >= -50.0f && part < lbl_805814B8) {
                    fn_7F32ABBC(kSweepMeets, part, AXIS(step, i) > 0.0f ? i : i | kSideHigh);
                }
            }
        }
    } else if (where & 0x3330) {
        lbl_805814A0 = lbl_7F493220;
        for (i = 3; --i >= 0;) {
            if (where & (0x3000 >> (i * 4))) {
                if (AXIS(from, i) > 0.0f) {
                    part = 0.1f + (AXIS(from, i) - AXIS(sum, i));
                } else {
                    part = AXIS(from, i) + AXIS(sum, i) - 0.1f;
                }
                PSVEC4Scale(&matrix->mRow[i], &out, -part);
                PSVEC4Add(&lbl_805814A0, &out, &lbl_805814A0);
                fn_7F32ABBC(kSweepInside, 1.0f, i | kSideOwnNormal);
            }
        }
    }
    return where;
}

s32 fn_7F32B41C(CollideBox* box, Matrix* matrix, Vec4* end, Vec4* from, Vec4* step, Vec4* size, s32 axis) {
    Vec4 outerSum, outerInverse, innerSum, innerInverse;
    s32 beyond, between, betweenMask, beyondMask;

    beyond = fn_7F32AD40(box, end, from, size, &innerSum, &innerInverse);
    between = fn_7F32ABE4(box, end, from, size, &outerSum, &outerInverse);
    if (AXIS(end, axis) > 0.0f && between >= 0x1110000) {
        betweenMask = ~(0x10001 << (axis * 4));
        beyondMask = ~(0x100010 << (axis * 4));
    } else {
        betweenMask = 0x1110111;
        beyondMask = 0x33303330;
    }
    if (between >= 0x1110000) {
        fn_7F32B200(box, matrix, end, from, step, &innerSum, &innerInverse, beyond & beyondMask);
    } else if ((between & 0x111) == 0x111 && beyond == 0) {
        fn_7F32AEA4(box, matrix, end, from, step, &outerSum, &outerInverse, between & betweenMask);
    }
    return 0;
}

void fn_7F32B560(void) {
    s32 i;

    lbl_805815F8 = 0;
    for (i = 0; i < kAddedBoxes; i++) {
        lbl_805814F8[i] = NULL;
    }
}
