#ifndef GAME_TAGNAMES_H
#define GAME_TAGNAMES_H

#include "Game/Body.h"

/* The names over the heads of those whose dog tags Snake has (Game/TagNames.c). */

typedef struct TagName {
    Body* mBody;                    /* 0x00 */
    Body* mSecond;                  /* 0x04  what is seen in its place while it is hidden, or NULL */
    Body* mThird;                   /* 0x08  the same again */
    Vec4 mSeen;                     /* 0x0C  where its head is on the screen, before the division by w */
    s32 mX, mY;                     /* 0x1C  pixels */
    s32 mDrop;                      /* 0x24  so much lower, to keep off the one above it */
    s32 mWidth, mHeight;            /* 0x28 */
    s32 mFrames;                    /* 0x30  it stays that long after it was seen; its last ones are its alpha */
    s32 mAlpha;                     /* 0x34 */
    s32 mBright;                    /* 0x38  the alpha it goes up to (a guess) */
    s32 mIsShown;                   /* 0x3C */
    char* mText;                    /* 0x40 */
    s32 mNumber;                    /* 0x44  the dog tag's */
    s32 x48_;
    s32 mMonth, mDay;               /* 0x4C  his birthday, 0: none */
    s32 x54_;
    struct TagName* mPrev;          /* 0x58 */
    struct TagName* mNext;          /* 0x5C  the next lower one on the screen */
} TagName;
CHECK_SIZEOF(TagName, 0x60);

s32 TagNameEnd(TagName* name);      /* 7F35A5A4  takes it off the list and frees it; -1: there is none */
void* NewTagNames(void);            /* 7F35A5E8  a script makes it */

#endif
