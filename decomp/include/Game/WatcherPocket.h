#ifndef GAME_WATCHERPOCKET_H
#define GAME_WATCHERPOCKET_H

#include "Engine/Math.h"

/* What somebody drops when he is shaken: the script says it (fn_7F14AFB0). */
typedef struct WatcherPocket {
    s32 mScripts[4];                /* 0x00  functions of the script that put something there, one after the other */
    u8 mChances[4];                 /* 0x10  of a hundred */
    s16 mCount;                     /* 0x14  how many are gone */
    s16 mMost;                      /* 0x16  how many there are */
    s32 mOwner;                     /* 0x18  his name */
    char* mName;                    /* 0x1C  given to them as well */
    s8 x20_;                        /* 0x20 */
    u8 x21_[3];
} WatcherPocket;
CHECK_SIZEOF(WatcherPocket, 0x24);

/* A dog tag that Snake can take: a pocket with one thing in it, which is gone when he has it. */
typedef struct TagPocket {
    WatcherPocket mPocket;          /* 0x00 */
    s32 mNumber;                    /* 0x24  -1: none */
    s32 mIsShown;                   /* 0x28  the actors of the tag look at it; -1: it has fallen down */
} TagPocket;
CHECK_SIZEOF(TagPocket, 0x2C);

void fn_7F14AFB0(WatcherPocket* pocket, s32 name);                          /* reads it from the script */
s32 fn_7F14B02C(WatcherPocket* pocket, Vec4* at, s32 flags, s32 number, f32 chance);        /* 1: the next one falls down there; number: a dog tag's */
s32 fn_7F14B18C(WatcherPocket* pocket, Vec4* at, s32 flags, f32 chance);    /* the same if there is memory for it; chance: times the usual one */

#endif
