#ifndef GAME_TEXTWINDOW_H
#define GAME_TEXTWINDOW_H

#include "Engine/Actor.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Game/Font.h"

/* An actor with a picture that texts are drawn into, and that is drawn to the screen as a whole (Game/TextWindow.c). */
typedef struct TextWindow {
    Actor mActor;                   /* 0x00 */
    DisplayLists mLists;            /* 0x30  filled whenever a part is to be on the screen */
    DrawCall* mDrawCall;            /* 0x4C */
    TextPicture mPicture;           /* 0x50 */
    s32 mWidth, mHeight;            /* 0x94  multiples of 8 */
    u8* mPixels;                    /* 0x9C */
    s32 mSize;                      /* 0xA0  of mPixels in bytes */
    u8 xa4_[4];
    s32 xa8_;                       /* 0xA8  only set */
    s32 mIsAlways;                  /* 0xAC  drawn also when the rest isn't, kDrawCallAlways */
} TextWindow;
CHECK_SIZEOF(TextWindow, 0xB0);

void* fn_7F19CE98(s32 width, s32 height, s32 order);        /* a new one */
s32 fn_7F19C688(void);                                      /* 1: the codec's screen is there (a guess) */
void* fn_7F19CF4C(void);                                    /* one of 768 x 768 */
void* fn_7F19CDDC(s32 width, s32 height, s32 r5, s32 xa8);
void* fn_7F19CF78(s32 width, s32 height);                   /* one that is drawn always, from the codec's memory */
void* fn_7F19D064(s32 width, s32 height, s32 order);        /* one that is drawn always */
void* fn_7F19D118(void);
void fn_7F19C738(void* window);                             /* clears it */
s32 fn_7F19C814(void* window, s32 x, s32 y, s32 width, s32 height, s32 spaceX, s32 spaceY, const char* text);     /* how wide it came out */
void fn_7F19CC40(TextWindow* window, s32 on);               /* the picture is to be converted again (a guess) */
/* Draws a part of it to a part of the screen: 7F19C850 in sixteenths of a pixel, 7F19C9BC in pixels, 7F19CB2C the same with a black edge.
   x2, y2: the right and the bottom edge of the part. */
void fn_7F19C850(void* window, s32 left, s32 top, s32 right, s32 bottom, s32 x, s32 y, s32 x2, s32 y2, u32 color);
void fn_7F19C9BC(void* window, s32 left, s32 top, s32 right, s32 bottom, s32 x, s32 y, s32 x2, s32 y2, u32 color);
void fn_7F19CB2C(void* window, s32 left, s32 top, s32 right, s32 bottom, s32 x, s32 y, s32 x2, s32 y2, u32 color);

#endif
