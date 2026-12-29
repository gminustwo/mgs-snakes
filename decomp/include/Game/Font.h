#ifndef GAME_FONT_H
#define GAME_FONT_H

#include "Sdk/GX.h"

extern u8 GameLanguage;             /* 801E8018 */
extern s32 gFontMargin;             /* 80556D1C  room below the last line (a guess) */

/* Text drawn into a picture with four bits a pixel: two for how strong it is, two for the color of a palette. A character is a number of two
 * bytes, as in the game's files: from 0x8100 on a wide one (24 x 24), below that 0x8000 | its ASCII code. */

struct TextPicture;
struct Text;
typedef s32 (*TextDrawFunc)(struct TextPicture* picture, s32 x, s32 y, s32 code, s32 underlined);      /* returns its width */
typedef s32 (*TextDrawRubyFunc)(struct Text* text, s32 x, s32 y, u8* at);

/* Where text goes. */
typedef struct TextPicture {
    u8 x00_[2];
    u8 mSpaceX;                     /* 0x02  between characters */
    u8 mSpaceY;                     /* 0x03  between lines */
    u8 mColor;                      /* 0x04 */
    u8 mFlags;                      /* 0x05  2: a line may use the whole width */
    u8 mHasRuby;                    /* 0x06  there is room between the lines for small characters */
    u8 mLineHeight;                 /* 0x07 */
    s16 mPitch;                     /* 0x08  bytes in a row */
    s16 mWidth;                     /* 0x0A */
    s16 mHeight;                    /* 0x0C */
    s16 mUsedWidth;                 /* 0x0E  of the longest line */
    u8* mPixels;                    /* 0x10 */
    TextDrawFunc mDraw;             /* 0x14 */
    TextDrawFunc mDrawWide;         /* 0x18 */
    TextDrawRubyFunc mDrawRuby;     /* 0x1C */
    GXTexObj mTexture;              /* 0x20 */
    u8 mIsNew;                      /* 0x40  a guess */
} TextPicture;
CHECK_SIZEOF(TextPicture, 0x44);

/* The laying out of a text. */
typedef struct Text {
    TextPicture* mPicture;          /* 0x00 */
    s32 mX, mY;                     /* 0x04 */
    s32 mColor;                     /* 0x0C */
    s32 mIsUnderlined;              /* 0x10 */
    s32 mRubyX, mRubyY, mRubyEnd;   /* 0x14  above which part of the line the small characters go */
    s32 mIsRuby;                    /* 0x20  inside of "#{...}" */
    s32 mDrawsRuby;                 /* 0x24 */
    s32 mIsLineEmpty;               /* 0x28  the line was broken just now */
    u8* (*mCommand)(struct Text* text, u8* at, s32 number);     /* 0x2C  for "#C"; returns where to go on or NULL */
    s16 mCommandX, mCommandY;       /* 0x30  it may change them */
    s32 mLines;                     /* 0x34 */
    u8* mRest;                      /* 0x38  what didn't fit, NULL: all did */
} Text;
CHECK_SIZEOF(Text, 0x3C);

enum { kTextIsLeft = 1, kTextWasBroken = 2 };       /* what TextLayout returns */

u8* TextRead(s32* code, u8* at);                    /* 7F02095C  returns where the next character is */
void FontSet(s32 which, void* font);                /* 7F0209A8  wide characters: 0 the game's, 2 the stage's, 3 the subtitles' */
void FontInit(u32* font);                           /* 7F020AA0 */
void TextPictureSetNew(TextPicture* picture, s32 on);                           /* 7F021620 */
void TextPictureInit(TextPicture* picture, u8* pixels, s32 width, s32 height, s32 spaceX, s32 spaceY, s32 flags);      /* 7F021628 */
void TextPaletteSet(u32 (*palettes)[4], s32 which, u32 color, u32 back);   /* 7F021754 */
s32 TextLayout(Text* text, u8* string);             /* 7F0218D4 */
void TextInit(Text* text, TextPicture* picture);    /* 7F021FFC */
void TextSetPlace(Text* text, s32 x, s32 y);        /* 7F022038 */
void TextSetColor(Text* text, s32 color);           /* 7F022044 */
void TextSetNumber(s32 number);                     /* 7F022054  what "#1" stands for */

void TextPictureTile(TextPicture* picture);         /* 7F027148  the picture is done: into the graphics chip's order. Game/TextTiles.c */

#endif
