#ifndef SDK_MIX_H
#define SDK_MIX_H

#include "Sdk/AX.h"

/* The mixer: for each of the 64 voices a level, two pans and a fader, in tenths of a decibel. */

enum { kMixMono, kMixStereo, kMixSurround, kMixProLogic2 };                 /* MIXSetSoundMode */
enum { kMixAuxABeforeFader = 1, kMixAuxBBeforeFader = 2, kMixMuted = 4 };   /* mode of MIXInitChannel */

void MIXInit(void);
void MIXSetSoundMode(u32 mode);
u32 MIXGetSoundMode(void);
/* pan: 0 left to 127 right; span: 0 behind to 127 in front */
void MIXInitChannel(AXVoice* voice, u32 mode, s32 input, s32 auxA, s32 auxB, s32 pan, s32 span, s32 fader);
void MIXReleaseChannel(AXVoice* voice);
void MIXSetInput(AXVoice* voice, s32 volume);
void MIXSetAuxA(AXVoice* voice, s32 volume);
void MIXSetAuxB(AXVoice* voice, s32 volume);
void MIXSetPan(AXVoice* voice, s32 pan);
void MIXSetSPan(AXVoice* voice, s32 span);
void MIXSetFader(AXVoice* voice, s32 volume);
void MIXUpdateSettings(void);

#endif
