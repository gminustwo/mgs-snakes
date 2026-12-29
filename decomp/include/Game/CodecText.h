#ifndef GAME_CODECTEXT_H
#define GAME_CODECTEXT_H

#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Game/Font.h"

/* The text at the bottom of the codec's screen. It is drawn into a picture, the picture into display lists. The names are guesses. */

typedef struct CodecText {
    TextPicture mPicture;           /* 0x00 */
    u8* mPixels;                    /* 0x44 */
    s32 mWidth, mHeight;            /* 0x48 */
    s32 mSize;                      /* 0x50  bytes */
    DrawCall* mDraw;                /* 0x54 */
    u8 x58_[0x44];
    DisplayLists mLists;            /* 0x9C */
    s32 mX, mY;                     /* 0xB8  on the screen; it is drawn in the middle, not at mX */
    s32 mShownWidth, mShownHeight;  /* 0xC0  mWidth and mHeight again */
} CodecText;
CHECK_SIZEOF(CodecText, 0xC8);

void CodecTextStart(CodecText* self, s32 x, s32 y);                                 /* 7F18D58C */
void CodecTextShow(CodecText* self, char* text);                                    /* 7F18D5AC  NULL: none */
/* A part of the lines, from "top" on; the numbers are its place in the picture, 0 to 1 */
void CodecTextDrawPart(CodecText* self, s32 width, s32 top, s32 height, s32 isBright, f32 left, f32 upper, f32 right, f32 lower);   /* 7F18D740 */
s32 CodecTextLine(CodecText* self, s32 isChosen, s32 count, s32 line, char* text, s32 isNew);      /* 7F18D790  returns its width */
void CodecTextInit(CodecText* self, s32 width, s32 height);                         /* 7F18D820 */
void CodecTextHide(CodecText* self);                                                /* 7F18D8B8 */
void CodecTextUnhide(CodecText* self);                                              /* 7F18D8CC */
void CodecTextFree(CodecText* self);                                                /* 7F18D8E0 */

void CodecDraw(void* unused);                                                       /* 7F191E00  Game/Codec.c */

#endif
