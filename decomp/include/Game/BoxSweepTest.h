#ifndef GAME_BOXSWEEPTEST_H
#define GAME_BOXSWEEPTEST_H

#include "Game/BoxSweep.h"

/* What Game/BoxSweep.c and Game/BoxSweepTest.c share. Everything is seen from the box; the box that moves is taken for a point, and the
 * other one is made larger by its size instead. */

enum { kAddedBoxes = 64 };

enum {                              /* lbl_805814BC */
    kSweepInside = 0x20,            /* it is in the wall already: "part" is the distance out of it, in mm */
    kSweepMeets = 0x8000,           /* it gets there: "part" is how much of the way */
    kSweepListOnly = 0x10000        /* only in BoxSweep.c: the added boxes don't count */
};

enum {                              /* lbl_805814B4 */
    kSideAxis = 3,                  /* 0 to 2: x, y, z */
    kSideOwnNormal = 0x4000,        /* lbl_805814A0 has the way out */
    kSideHigh = 0x8000              /* the side towards +x (y, z) */
};

extern Vec4 lbl_805814A0;           /* the way out of a room's walls, all three together */
extern s32 lbl_805814B4;            /* the side of the box that was met */
extern f32 lbl_805814B8;            /* see kSweepInside and kSweepMeets */
extern s32 lbl_805814BC;            /* what was found: kSweepInside, kSweepMeets, 0: nothing */
extern f32 lbl_805814D4;            /* how long the way is */
extern CollideBox* lbl_805814F8[kAddedBoxes];   /* added to those of the lists */
extern s32 lbl_805815F8;            /* how many there are */


/* Where a step from "from" to "end" begins and ends. sum: both sizes together, inverse: 1 / sum. A digit for each axis:
   between the two sides (x: 1, y: 0x10, z: 0x100; the same << 16 for the beginning) */
s32 fn_7F32ABE4(CollideBox* box, Vec4* end, Vec4* from, Vec4* size, Vec4* sum, Vec4* inverse);
/* and beyond them (x: 0x1000, y: 0x100, z: 0x10; << 16) */
s32 fn_7F32AD40(CollideBox* box, Vec4* end, Vec4* from, Vec4* size, Vec4* sum, Vec4* inverse);
/* meets a solid box, a room, a box open along an axis */
s32 fn_7F32AEA4(CollideBox* box, Matrix* matrix, Vec4* end, Vec4* from, Vec4* step, Vec4* sum, Vec4* inverse, s32 where);
s32 fn_7F32B200(CollideBox* box, Matrix* matrix, Vec4* end, Vec4* from, Vec4* step, Vec4* sum, Vec4* inverse, s32 where);
s32 fn_7F32B41C(CollideBox* box, Matrix* matrix, Vec4* end, Vec4* from, Vec4* step, Vec4* size, s32 axis);

#endif
