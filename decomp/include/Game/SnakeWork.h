#ifndef GAME_SNAKEWORK_H
#define GAME_SNAKEWORK_H

#include "types.h"

/* What he does now, for the script that made him do it (guesses). */
typedef struct SnakeWork {
    s32 x0_;                        /* 0x00  a number that x20_ is compared with */
    u8 x04_[8];
    s32 mYaw;                       /* 0x0C  where he looks afterwards, -1: anywhere */
    s32 x10_;
    s32 x14_;                       /* 0x14  bits */
    s32 mMotionFile;                /* 0x18  its name */
    s32 mDoneScript;                /* 0x1C  the script's function that is called when he is done, 0: none */
    s32 x20_;                       /* 0x20  only if x0_ is that, < 0: always */
    s32 mScript;                    /* 0x24  the one that hears of each act, 0: none; code with 0x10 in mScriptFlags */
    s32 mScriptFlags;               /* 0x28  1: also while an act goes on, 2: at its end */
    s32 mArgs[4];                   /* 0x2C  for mDoneScript */
} SnakeWork;
CHECK_OFFSETOF(SnakeWork, mMotionFile, 0x18);

/* A script fills it with its commands 0xB5C64 ("v": the numbers up to 0x17) and 0x2B4D1C (Game/SnakeCommands.c). */
typedef struct SnakeLimits {
    u8 x00_[4];                     /* 0x00  motions (this one to x05_): he hangs by his hands, goes to one side, to the other, climbs up, */
    u8 x04_;                        /* 0x04  the same where a wall is in the way (a guess), */
    u8 x05_[7];                     /* 0x05  [0]: his grip is nearly gone, [1]: he lets go, [2]: falls, [6]: is hit */
    u8 x0c_[3];                     /* 0x0C  255: not given */
    u8 x0f_;
    u8 x10_, x11_;                  /* 0x10  parts of his body; x11_: where he will stand when he has climbed up (a guess) */
    s16 x12_;                       /* 0x12  bits; 0x100: x18_ and x1c_ are given, 0x200: x20_ and x24_ */
    s16 x14_, x16_;                 /* 0x14  yaws: while he hangs, and after he has climbed up; < 0: any */
    s32 x18_, x1c_;                 /* 0x18  how far he can go, x */
    s32 x20_, x24_;                 /* 0x20  and z */
} SnakeLimits;
CHECK_OFFSETOF(SnakeLimits, x24_, 0x24);

extern SnakeWork* lbl_805808D8;
extern SnakeLimits* lbl_805808D4;   /* what it is isn't known */

#endif
