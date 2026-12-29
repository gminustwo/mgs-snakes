#ifndef GAME_PADVIBRATION_H
#define GAME_PADVIBRATION_H

#include "types.h"

/* Vibration of the pad. The tables: pairs of bytes, how strong and for how many frames, up to 0, 0. */

enum {                                          /* a control word */
    kPlays = 1,
    kLoops = 0x100,                             /* starts again when it is through */
    kAdds = 0x200,                              /* on top of what vibrates already */
    kRestart = 0x800,                           /* starts again now */
    kStop = 0x1000,
    kMute = 0x2000
};

void* NewPadVibration(const u8* table, s32 motor);              /* 7F013B6C  motor 1 or 2, | 0x100: again and again */
void* NewPadVibrationNamed(s32 name, s32 length, s32 list);     /* 7F013C98  tables by name; length in frames, 0: the tables' */
void* NewPadVibrationTimed(s32 name, s32 length);               /* 7F013E60 */
void* NewPadVibrationInPause(s32 name);                         /* 7F013E84 */
void* NewPadVibrationControlled(const u8* tables, s32* control);        /* 7F013EAC  the control word belongs to the caller */
void* PadVibrationCommand(s32 name, s32 script);                /* 7F0139F8 */
void PadVibrationsInit(void);                                   /* 7F013FFC */

extern u8 lbl_7F485D74[], lbl_7F485D78[];                       /* the two motors when Snake is hit, */
extern u8 lbl_7F485D84[], lbl_7F485D90[];                       /* and hard */

#endif
