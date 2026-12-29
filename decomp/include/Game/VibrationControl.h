#ifndef GAME_VIBRATIONCONTROL_H
#define GAME_VIBRATIONCONTROL_H

#include "Game/Motion.h"

/* The pad's vibration that goes with somebody's motions: a file with a table for each of them, started when the motion starts. */

typedef struct VibrationFile {
    s32 mMagic;                     /* 0x00  0x9A2112 */
    u16 mVersion;                   /* 0x04  2 */
    u16 mFlags;                     /* 0x06  1: no numbers; 0x1000: its offsets are addresses already */
    s32 mCount;                     /* 0x08 */
    u16* mNumbers;                  /* 0x0C  of the motions; an offset in the file, as the next two */
    s32* mNames;                    /* 0x10  hashes, or NULL */
    u8** mTables;                   /* 0x14  pairs for both motors, see Game/PadVibration.h */
} VibrationFile;
CHECK_SIZEOF(VibrationFile, 0x18);

/* Who makes it vibrate. The tables that he starts are his children. */
typedef struct VibrationControl {
    void* mOwner;                   /* 0x00  his actor */
    void* mVibration;               /* 0x04  what plays, NULL: nothing */
    Motion* mMotion;                /* 0x08 */
    VibrationFile* mFile;           /* 0x0C */
    s32 mControls[2];               /* 0x10  control words: the last one's and the one's before it */
    s32 mSlot;                      /* 0x18  which of them is the last one's */
    s32 mNumber;                    /* 0x1C  the motion's, -1: none */
} VibrationControl;
CHECK_SIZEOF(VibrationControl, 0x20);

VibrationFile* VibrationFileGet(s32 name);                                      /* 7F014108  NULL: none */
u8* VibrationTableFind(s32 name);                                               /* 7F0141F4 */
s32 VibrationControlInit(void* owner, VibrationControl* control, s32 file);     /* 7F0142D8  0 */
void VibrationControlSetMotion(VibrationControl* control, Motion* motion);      /* 7F014340 */
void VibrationControlUpdate(VibrationControl* control);                         /* 7F014348 */
void VibrationControlStart(VibrationControl* control, s32 number, s32 flags);   /* 7F01438C  number -1: no more of it */
void VibrationControlStop(VibrationControl* control);                           /* 7F014494 */
void VibrationControlAddFlags(VibrationControl* control, s32 flags);            /* 7F0144C0 */
void VibrationControlClearFlags(VibrationControl* control, s32 flags);          /* 7F0144DC */
void VibrationStart(VibrationFile* file, s32 name, s32 index, s32* control);    /* 7F0144F8  file NULL: the one with that name */

#endif
