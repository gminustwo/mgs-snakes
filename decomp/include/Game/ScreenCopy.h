#ifndef GAME_SCREENCOPY_H
#define GAME_SCREENCOPY_H

#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Engine/Math.h"

/* Copies the picture and draws it again over itself, left and right changed about: a mirror (what it is for is a guess). */
typedef struct ScreenCopy {
    Actor mActor;                   /* 0x00 */
    DrawCall* mDraw;                /* 0x30 */
    Vec4 mCorners[4];               /* 0x34  from the middle of the screen, in pixels */
    u8 x74_[0x70];
} ScreenCopy;
CHECK_SIZEOF(ScreenCopy, 0xE4);

/* It doesn't look at the matrix. Messages: 0 shows it, 1 hides it (it is hidden at first). */
ScreenCopy* NewScreenCopy(Matrix* matrix);                      /* 7F3D3BFC */

#endif
