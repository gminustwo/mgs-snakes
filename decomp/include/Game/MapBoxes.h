#ifndef GAME_MAPBOXES_H
#define GAME_MAPBOXES_H

#include "Engine/Math.h"
#include "Game/BoxWatch.h"
#include "Game/Ground.h"

/* The named boxes of the maps, which the script's traps wait for. A cell of the ground has some of its own (GroundCell.mBoxes), counted
   from the cell's place; the wide ones lie anywhere on their map (GroundMoving.mBoxes). */

enum {                              /* NamedBox.mFlags and WideBox.mFlags */
    kBoxIsOff = 2,                  /* from the start; one of the next two counts instead, */
    kBoxSwitchedOn = 0x1000,        /* once it has been switched */
    kBoxSwitchedOff = 0x2000
};

typedef struct NamedBox {
    s16 mMinX, mMinY, mMinZ;        /* 0x00 */
    s16 mFlags;                     /* 0x06 */
    s16 mMaxX, mMaxY, mMaxZ;        /* 0x08 */
    s16 xe_;
    s32 mName;                      /* 0x10 */
} NamedBox;
CHECK_SIZEOF(NamedBox, 0x14);

typedef struct WideBox {
    Vec4 mMin, mMax;                /* 0x00 */
    s32 mName;                      /* 0x20 */
    struct WideBox* mNext;          /* 0x24 */
    s32 mFlags;                     /* 0x28 */
} WideBox;                          /* its size isn't known */

enum { kFacedBoxOneWay = 1 };       /* FacedBox.mFlags: only for who looks along its mYaw, a sixteenth of a turn more or less */

/* Where a camera goes. */
typedef struct FacedView {
    Vec mTarget, mEye;              /* 0x00 */
} FacedView;

typedef struct FacedBox {
    Vec4 mMin, mMax;                /* 0x00 */
    FacedView mView;                /* 0x20 */
    FacedView mRight;               /* 0x38  the same when he looks round the corner (guesses which is which), 0: he can't */
    FacedView mLeft;                /* 0x50 */
    s32 mYaw;                       /* 0x68 */
    s32 mFlags;                     /* 0x6C */
} FacedBox;
CHECK_SIZEOF(FacedBox, 0x70);

void fn_7F105008(u32 map, BoxWatch* watch);                 /* tells the traps which boxes it entered, left or is in */
void fn_7F10574C(u32 map, BoxWatch* watch);                 /* it leaves all of them */
s32 MapBoxHolds(u32 maps, Vec4* at, s32 name);        /* 7F10526C  1: the point is in a box of that name */
s32 MapBoxHoldsAnywhere(Vec4* at, s32 name);          /* 7F1054DC  the same for all maps; asks boxes that are off, too */
s32 MapBoxFind(u32 maps, s32 name, GroundCell** cell, NamedBox** box);      /* 7F1057C4  1: found; maps 0: all */
void MapBoxesReset(void);                                   /* 7F105920  no box of a cell is switched any more */
void MapBoxSwitch(u32 maps, s32 name, s32 isOn);            /* 7F1059B0  a name without its top byte: every box whose other bytes fit */
void fn_7F105B6C(void);                                     /* there are no faced boxes but the maps' own */
s32 FacedBoxesAt(u32 maps, FacedBox** out, Vec4* at, Angles* rotation);     /* 7F105B84  up to two; how many */

#endif
