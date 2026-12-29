#ifndef ENGINE_PAD_H
#define ENGINE_PAD_H

#include "types.h"

/* The controllers. The game was written for the PlayStation 2's: what the console's controllers say is turned into that pad's data
   first, and the game's records are made from it. */

enum { kPads = 4 };

/* mButtons, and with 0 for a pressed one what the PlayStation 2's pad sends */
enum {
    kPadL2 = 1, kPadR2 = 2, kPadL1 = 4, kPadR1 = 8,
    kPadTriangle = 0x10, kPadCircle = 0x20, kPadCross = 0x40, kPadSquare = 0x80,
    kPadSelect = 0x100, kPadL3 = 0x200, kPadR3 = 0x400, kPadStart = 0x800,
    kPadUp = 0x1000, kPadRight = 0x2000, kPadDown = 0x4000, kPadLeft = 0x8000,         /* the left stick also */
    kPadDirections = 0xF000,
    kPadRightStickUp = 0x10000, kPadRightStickRight = 0x20000, kPadRightStickDown = 0x40000, kPadRightStickLeft = 0x80000
};

/* Pad.mFlags */
enum {
    kPadOff = 1,                    /* no buttons */
    kPadOffByScript = 2,
    kPadMasked = 4,                 /* only the buttons of gPadMasks[].mGame */
    kPadMaskedByScript = 8,         /* and .mScript */
    kPadPress = 0x20,               /* PadPress, for one frame */
    kPadOffInPause = 0x100,
    kPadReplaced = 0x1000,          /* next time it is filled from a record in place of the controller */
    kPadStickApart = 0x2000,        /* the left stick doesn't set the buttons of the directions */
    kPadMissing = 0x4000
};

typedef struct Pad {
    s16 mState;                     /* 0x00  the PlayStation 2 library's, less 2: 3 with pressures, -2 not there */
    u32 mButtons;                   /* 0x04 */
    u32 mPressed;                   /* 0x08  since the last frame */
    u32 mReleased;                  /* 0x0C */
    s16 mDirection;                 /* 0x10  the left stick's or the cross's, turned by the camera (PadSetOrigin), -1: none */
    s16 mSticks;                    /* 0x12  which are pushed: 2 the right one, 4 the left one */
    u8 mRightX, mRightY;            /* 0x14  0x80 in the middle; y grows downward */
    u8 mLeftX, mLeftY;              /* 0x16 */
    u8 mPressures[16];              /* 0x18  right left up down triangle circle cross square L1 R1 L2 R2, the C stick's right left up down */
    s32 mFlags;                     /* 0x28 */
} Pad;
CHECK_SIZEOF(Pad, 0x2C);

typedef struct PadMasks {
    u32 mGame;                      /* 0x0 */
    u32 mScript;                    /* 0x4 */
} PadMasks;

extern Pad gPads[kPads];            /* 7F493700  what the game may see */
extern Pad GvPads[kPads];           /* 7F4937B0  the same without mFlags, the masks and the exchanged buttons */
extern PadMasks gPadMasks[kPads];   /* 805AC978 */

/* The controllers behind the numbers. The player may take up another one in the fight with Psycho Mantis. */
void PadAssign(s32 pad, s32 port, s32 now);         /* 7F3CA79C  the controller of this port gets the number; nothing without now */
s32 PadOfPort(s32 port);                            /* 7F3CA7B8 */
void PadsExchange(s32 on);                          /* 7F3CA7CC  the controller that is used becomes number 0 */
s32 PadActive(void);                                /* 7F3CA838  the port that was used last */
s32 PadOther(void);                                 /* 7F3CA848  that port, while the first one is as it was before */
void PadWatchOther(s32 on, s32 port);               /* 7F3CA8C4 */

s32 PadHasMotor(s32 port);                          /* 7F3CA8D8  a standard controller is plugged in there */
u32 PadRaw(u32 buttons, s32 held, s32 pad);         /* 7F3CA9B0  buttons as the console's library has them; held 0: only new ones */
void PadsInit(void);                                /* 7F3CB198 */
void PadsUpdate(void);                              /* 7F3CB280  every frame */
void PadsClear(void);                               /* 7F3CB4C4 */
void PadSetOrigin(s32 angle);                       /* 7F3CBCD0  what a stick's up means in the world */
s32 PadGetOrigin(void);                             /* 7F3CBCDC */
void PadVibrate(s32 pad, s32 strength);            /* 7F3CBCEC  0 to 7, for this frame */
void PadsStopMotors(void);                          /* 7F3CBE08 */

void PadSetFlags(s32 pad, s32 flags);               /* 7F3CBE48 */
void PadClearFlags(s32 pad, s32 flags);             /* 7F3CBE68 */
void PadOffInPause(s32 pad);                        /* 7F3CBE88 */
void PadOnAfterPause(s32 pad);                      /* 7F3CBEAC */
void PadOff(s32 pad);                               /* 7F3CBED0 */
void PadOn(s32 pad);                                /* 7F3CBEF4 */
void PadOffByScript(s32 pad);                       /* 7F3CBF18 */
void PadMaskOut(s32 pad, u32 buttons);              /* 7F3CBF3C  these don't work */
void PadMaskOutByScript(s32 pad, u32 buttons);      /* 7F3CBF70 */
void PadPress(s32 pad, u32 buttons);                /* 7F3CBFA8  for one frame */
void PadOnByScript(s32 pad, s32 what);              /* 7F3CBFD8  1: PadOffByScript, 2: PadMaskOutByScript, 0: both are over */
void PadMaskOutMore(s32 pad, u32 buttons);          /* 7F3CC048  these too. Right for pad 0 only */
void PadMaskIn(s32 pad, u32 buttons);               /* 7F3CC064  these again. The same */

#endif
