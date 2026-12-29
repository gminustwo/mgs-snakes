#ifndef GAME_MENUFONT_H
#define GAME_MENUFONT_H

#include "Engine/Actor.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"

/* Texts of single bytes for the menus and the displays, in three fonts whose letters are pictures of different widths. Places are
   sixteenths of a pixel. */

enum { kMenuFonts = 3 };

typedef struct MenuLetters {
    s32 mX, mY;                     /* 0x00  where in the picture they begin */
    s32 mWidth, mHeight;            /* 0x08  the picture's */
    s32 mSpaceX, mSpaceY;           /* 0x10  guesses */
    s32 mCellWidth, mCellHeight;    /* 0x18  32 letters in a row */
    const s8* mWidths;              /* 0x20  from the space on */
    s32 mTexture;                   /* 0x24  its name */
} MenuLetters;
CHECK_SIZEOF(MenuLetters, 0x28);

typedef struct MenuText {
    union {
        struct {
            u8 r, g, b, a;
        };
        u32 mColor;                 /* 0x00 */
    };
    s32 mX, mY;                     /* 0x04  where the next letter goes */
    s32 mAlign;                     /* 0x0C  1: ends at mX, 2: its middle is there */
    s32 mLeft;                      /* 0x10  where a new line begins */
} MenuText;
CHECK_SIZEOF(MenuText, 0x14);

typedef struct MenuFont {
    Actor mActor;                   /* 0x000 */
    DrawCall* mDraw;                /* 0x030 */
    MenuLetters mLetters[kMenuFonts];           /* 0x034 */
    u8 xac_[4];
    MenuText mTexts[kMenuFonts];    /* 0x0B0  one for each font */
    DisplayLists mLists;            /* 0x0EC */
    u32 mBlend;                     /* 0x108  for DrawSetBlend */
    DisplayLists* mBefore;          /* 0x10C  between MenuFontBegin and MenuFontEnd */
} MenuFont;
CHECK_SIZEOF(MenuFont, 0x110);
CHECK_OFFSETOF(MenuFont, mTexts, 0xB0);

/* The one everybody has (Common), and those that somebody has made. font: 0 to 2, the text's number too. */
void MenuFontBegin(void);                               /* 7F0B941C  what is drawn now goes with the texts */
void MenuFontEnd(void);                                 /* 7F0B9454 */
void* MenuFontStart(void);                              /* 7F0B96B4  makes the common one */
void* NewMenuTexts(s32 name, s32 flags, s32 stages, s32 order);     /* 7F0BA2A4  as DrawCallNew's; the first isn't used */

void MenuTextColor(MenuFont* self, s32 font, s32 r, s32 g, s32 b, s32 a);           /* 7F0B987C  a: 128 is all */
void MenuTextColorCommon(s32 font, s32 r, s32 g, s32 b, s32 a);                     /* 7F0B98C4 */
void MenuTextGray(MenuFont* self, s32 font);                                        /* 7F0B9904 */
void MenuTextGrayCommon(s32 font);                                                  /* 7F0B9934 */
void MenuTextPlace(MenuFont* self, s32 font, s32 x, s32 y, s32 align);              /* 7F0B9960  pixels */
void fn_7F0B9990(s32 font, s32 x, s32 y, s32 align);                                /* the same for the common one */
void MenuTextBlend(MenuFont* self, u8 blend);                                       /* 7F0B99CC  for DrawSetBlend */
void MenuTextBlendCommon(u8 blend);                                                 /* 7F0B9A40 */

void MenuTextDraw(MenuFont* self, s32 font, const u8* text);                        /* 7F0BA0B4  goes on where the last one ended */
void MenuTextDrawCommon(s32 font, const u8* text);                                  /* 7F0BA0E8 */
void MenuTextPrint(const char* format, ...);                                        /* 7F0BA11C  the common one's font 0 */
void MenuTextPrintSmall(const char* format, ...);                                   /* 7F0BA1C0  font 1; NULL: nothing */
void MenuTextDrawSized(MenuFont* self, s32 font, const u8* text, s32 height);       /* 7F0BA35C  sixteenths */
void MenuTextDrawStep(MenuFont* self, s32 font, const u8* text, s32 height, s32 step);     /* 7F0BA390  every letter as wide as step, 0: its own */
void MenuTextDrawHalf(MenuFont* self, s32 font, const u8* text);                    /* 7F0BA3C8  half as high */

extern s8 gMenuWidths1[];           /* 7F478570  the second font's widths, from the space on */

#endif
