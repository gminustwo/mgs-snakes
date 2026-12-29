#ifndef SDK_PAD_H
#define SDK_PAD_H

#include "types.h"

/* The console's controller library. A mask has the bit 0x80000000 >> port. */

typedef struct PADStatus {
    u16 button;                     /* 0x0 */
    s8 stickX;                      /* 0x2 */
    s8 stickY;                      /* 0x3 */
    s8 substickX;                   /* 0x4 */
    s8 substickY;                   /* 0x5 */
    u8 triggerL;                    /* 0x6 */
    u8 triggerR;                    /* 0x7 */
    u8 analogA;                     /* 0x8 */
    u8 analogB;                     /* 0x9 */
    s8 err;                         /* 0xA  0: fine, -1: nothing there */
} PADStatus;
CHECK_SIZEOF(PADStatus, 0xC);

s32 PADReset(u32 mask);                             /* 8002E7B8  asks again what is plugged in; always 1 */
s32 PADRecalibrate(u32 mask);                       /* 8002E8C8  the same, and the sticks' middle is where they are now */
s32 PADInit(void);                                  /* 8002E9DC */
u32 PADRead(PADStatus* pads);                       /* 8002EB2C  four of them; returns those that can rumble */
void PADSetSpec(u32 spec);                          /* 8002EEE4  0, 1: controllers of early development */
s32 PADDisableRecalibration(s32 disable);           /* 8002F80C  returns whether it was */
void PADControlMotor(s32 port, u32 command);        /* 8002EE2C  0 stop, 1 on, 2 stop hard */
void PADClampCircle(PADStatus* pads);               /* 8002DE34 */

typedef void (*PADSamplingCallback)(void);
PADSamplingCallback PADSetSamplingCallback(PADSamplingCallback callback);   /* 8002F7B8  called whenever the pads were read; returns the last one */

extern u32 gPadForcedSpec;                  /* 8027E240  the kind of controllers to begin with (PADSetSpec), 0: the usual one */

#endif
