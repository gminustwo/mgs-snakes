#ifndef GAME_CODECSCRIPT_H
#define GAME_CODECSCRIPT_H

#include "types.h"

/* A conversation on the codec is a script that runs in a thread of its own. What it wants of the screen it writes down here, then it sleeps
   until the screen has done it (Game/Codec.c wakes it). The names are guesses, but for those from the commands' own names. */

enum {                              /* CodecOrder.mWhat */
    kCodecNothing = 0,
    kCodecSay = 1,                  /* whose name, the text */
    kCodecVox = 2,                  /* a stream of speech, the text */
    kCodecMovie = 3,                /* number of the movie */
    kCodecBlock = 4,                /* files to load: their place */
    kCodecMotion = 5,               /* face, texture, person, how long it fades (+ 0x100: the script doesn't wait) */
    kCodecPose = 6,                 /* face, a motion's file, x, whether "W" was there */
    kCodecObject = 7,
    kCodecTarget = 8,               /* face, a number for the face's children */
    kCodecShow = 9,                 /* 0, 1: the screen is shown */
    kCodecPlayer = 10,              /* the name of the one whose lines L2 and R2 can stop */
    kCodecPress = 11,               /* 0, 1: whether L2 and R2 do something */
    kCodecSelect = 12,              /* how many answers, the one to begin with, their texts */
    kCodecSaveMode = 13,
    kCodecGoOn = 14,                /* another conversation after this one: frequency, place. No command sends it */
    kCodecSetFrequency = 15,
    kCodecWait = 16,
    kCodecShake = 17,               /* see CodecScreenShake */
    kCodecVibrate = 18,             /* strength, time */
    kCodecVibPlay = 19,             /* a vibration by its name */
    kCodecPicture = 20,             /* a face << 24 | a texture, a list of numbers, two numbers */
    kCodecNoise = 21,               /* face, on, time */
    kCodecEyes = 22,                /* face, on */
    kCodecMotionAlone = 23,         /* as 5; with the command's "a" */
    kCodecOver = 0xFF
};

typedef struct CodecOrder {
    s32 mWhat;                      /* 0x00 */
    s32 mValues[4];                 /* 0x04 */
    s32 mResult;                    /* 0x14  0, or -1: the player went back */
    s32 mChoice;                    /* 0x18 */
    u8 x1c_[0xC];
    void* mScript;                  /* 0x28 */
    void* mMemory;                  /* 0x2C  where it lies in */
    void* mStack;                   /* 0x30 */
    s32 mStackSize;                 /* 0x34 */
    s32 mThread;                    /* 0x38 */
} CodecOrder;
CHECK_SIZEOF(CodecOrder, 0x3C);

s32 CodecScriptStart(CodecOrder* order);                    /* 7F193544 */

extern s32 lbl_805730E4, lbl_805730E8, lbl_805730EC;        /* kCodecPose's "q", "o" and "b" */

#endif
