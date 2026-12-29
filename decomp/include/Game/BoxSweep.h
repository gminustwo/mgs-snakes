#ifndef GAME_BOXSWEEP_H
#define GAME_BOXSWEEP_H

#include "Engine/Math.h"

/* Small things that fall and bounce: a box moves one step and stops at the first of many boxes in its way (Game/BoxSweep.c,
 * Game/BoxSweepTest.c). Each map part has a list of boxes, others are added while the game runs. */

enum {                              /* CollideBox.mFlags */
    kCollideOutside = 1,            /* solid: things stay outside */
    kCollideInside = 2,             /* a room: things stay inside */
    kCollideOpenX = 4,              /* both: a box without ends along x (a guess), */
    kCollideOpenY = 8,              /* y, */
    kCollideOpenZ = 16,             /* z */
    kCollideKind = 0xFFF,
    kCollideTurned = 0x8000         /* its matrix has more than a place */
};

typedef struct CollideBox {
    s32 mFlags;                     /* 0x00  0: the end of a list */
    Matrix* mParent;                /* 0x04  with kCollideTurned: what it hangs on, or NULL */
    Matrix mLocal;                  /* 0x08 */
    Matrix mMatrix;                 /* 0x48 */
    Matrix mInverse;                /* 0x88 */
    Vec4 mSize;                     /* 0xC8  from the middle to the sides, w: the square of its length */
} CollideBox;
CHECK_SIZEOF(CollideBox, 0xD8);

CollideBox* fn_7F329F4C(s32 number);                            /* gets a list ready */
/* another box, for all; NULL: no room. matrix, size, place: or NULL */
CollideBox* fn_7F329FF8(s32 flags, Matrix* parent, const Matrix* matrix, Vec4* size, Vec4* place, s32 r8);     /* r8: always 0, not looked at */
s32 fn_7F32A140(CollideBox* box);                               /* frees it; 1: it wasn't one of those */
/* Moves a box from "at" by "way", both are changed. bounce: how much of the speed against a wall it loses, 1: all of it, 2: it bounces.
   0: nothing in the way, 1: it is on a floor, 2: it met something else, */
s32 fn_7F32A51C(CollideBox* boxes, Vec4* at, Vec4* way, Vec4* bounce, Vec4* size);
s32 fn_7F32A8B4(Vec4* at, Vec4* way, Vec4* bounce, Vec4* size); /* only the boxes that are in gScratchpad */
struct Target;
s32 fn_7F32A900(CollideBox* boxes, Matrix* matrix, Vec4* way, Vec4* bounce, struct Target* target);      /* the box of a target */
void fn_7F32ABBC(s32 result, f32 part, s32 side);               /* notes a hit */
extern s32 lbl_805814EC;                                        /* the last hit: the side and the box's kind (a guess), */
extern CollideBox* lbl_805814F0;                                /* the box */
extern Vec4 lbl_805814D8;                                       /* where the last box stopped, */
extern f32 lbl_805814E8;                                        /* and after what part of its way */
extern Vec4 lbl_7F48A658;                                       /* a bounce that loses all speed: 1.0000001 three times, 1 */
void fn_7F32B560(void);                                         /* forgets the boxes that were added */

#endif
