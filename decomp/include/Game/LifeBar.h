#ifndef GAME_LIFEBAR_H
#define GAME_LIFEBAR_H

#include "Engine/DrawCall.h"
#include "Engine/Math.h"

/* Somebody's life at the edge of the screen, with their stamina below it. */

typedef struct LifeBar {
    char mName[0x14];               /* 0x00 */
    u16 mWidth;                     /* 0x14  pixels */
    u16 mHeight;                    /* 0x16 */
    s16 mLife;                      /* 0x18 */
    s16 mFullLife;                  /* 0x1A  (a guess: the tank's life grows up to it) */
    s16 mLeastLife;                 /* 0x1C  where the bar is empty */
    u16 mWait;                      /* 0x1E  frames that what was lost takes to go */
    u16 mX;                         /* 0x20 */
    u8 x22_[2];
    s16 mOrder;                     /* 0x24  the lowest is on top; 0: Snake's */
    u16 mFlags;                     /* 0x26  1: hidden, 0x10: it blinks (a guess), 0x20: has the second bar */
    s16 mStamina;                   /* 0x28 */
    s16 mFullStamina;               /* 0x2A */
    s16 mLeastStamina;              /* 0x2C */
    u16 mStaminaWait;               /* 0x2E */
    u16 mStaminaShown;              /* 0x30  these three: as mShown and the next ones */
    u16 mStaminaBefore;             /* 0x32 */
    u16 mStaminaLeft;               /* 0x34 */
    u8 x36_[2];
    DrawCall* mDraw;                /* 0x38 */
    struct LifeBar* mNext;          /* 0x3C */
    u16 mShown;                     /* 0x40  the life that is still seen in another color */
    u16 mBefore;                    /* 0x42  the life a frame ago */
    u16 mLeft;                      /* 0x44  frames until mShown has got to mLife */
    u8 x46_[2];
    u8 mRed[4];                     /* 0x48  four colors: not used, no life, full life, what was lost */
    u8 mGreen[4];                   /* 0x4C */
    u8 mBlue[4];                    /* 0x50 */
    s32 mNameWidth;                 /* 0x54 */
    u8 mStaminaColors[4][3];        /* 0x58  the left end, the right end is made of both; what was lost, left and right */
    u8 x64_[4];
} LifeBar;
CHECK_SIZEOF(LifeBar, 0x68);

/* What it begins with. The names from mX on are guesses. */
typedef struct LifeBarSetup {
    LifeBar* mBar;                  /* 0x00 */
    s32 mLife[5];                   /* 0x04  by the game's difficulty */
    s32 mMaxLife[5];                /* 0x18 */
    s32 mX, mY;                     /* 0x2C */
    s32 mWidth;                     /* 0x34 */
    s32 x38_;
    s32 x3c_, x40_;
    s32 mColor;                     /* 0x44  0 to 2, others: blue */
    s32 mShown;                     /* 0x48 */
    s32 mHasStamina;                /* 0x4C */
    s32 mStamina;                   /* 0x50 */
    s32 x54_;
    s32 mMaxStamina;                /* 0x58 */
} LifeBarSetup;
CHECK_SIZEOF(LifeBarSetup, 0x5C);

void fn_7F0DCDF4(LifeBarSetup* setup, const char* name);
void fn_7F0DCEC8(LifeBar* bar, s32 life, s32 stamina, s16* frames);     /* every frame; shown for 5 s when one of them changes */
void fn_7F27E1C0(LifeBar* bar);                                         /* its end */
void fn_7F27E598(LifeBar* bar, s32 stamina, s32 maxStamina, s32 r6, s32 r7);     /* the second bar */
void fn_7F27E638(LifeBar* bar);                                         /* shows it */
void fn_7F27E314(LifeBar* bar, const char* name, s32 r5, s32 r6, s32 r7, s32 life, s32 maxLife, s32 r10, s32 x1e, s32 x24);
void fn_7F27E4C4(LifeBar* bar, s32 color);                              /* 0 to 2, others: blue */
void fn_7F27E0C8(LifeBar* bar);                                         /* puts it on the list */
void fn_7F27E404(LifeBar* bar, u8 r0, u8 g0, u8 b0, u8 r1, u8 g1, u8 b1, u8 r2, u8 g2, u8 b2, u8 r3, u8 g3, u8 b3);     /* four colors (a guess) */
void fn_7F27E648(LifeBar* bar);                                         /* mFlags |= 1 */
void* fn_7F27E020(void);                                                /* starts the actor that draws them all */
void fn_7F27E658(void);                                                 /* shows the second view's bar, */
void fn_7F27E670(void);                                                 /* hides it */
extern s32 lbl_805803E0;                                                /* 0: all are there, 1: gone, 2: they come, 3: they go */
extern s32 lbl_805803E4;                                                /* how many are drawn in this frame */
void fn_7F2BAAD8(LifeBar* life, LifeBar* grip, s32* most, u8 hangs);    /* Snake's two: his life and his grip; hangs: in the winter suit (a guess) */
void fn_7F2BB28C(void);                                                 /* Snake's bar comes up after his life changed (a guess) */
void fn_7F2BB23C(s32 on);                                               /* tells Snake's status that a bar is there (a guess) */

#endif
