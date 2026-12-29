#ifndef SDK_SI_H
#define SDK_SI_H

#include "Sdk/OS.h"

/* The serial interface: four channels, one for each controller. */

typedef void (*SICallback)(s32 channel, u32 status, struct OSContext* context);
typedef void (*SITypeCallback)(s32 channel, u32 type);
typedef void (*SIPollingHandler)(s16 interrupt, struct OSContext* context);

s32 SIBusy(void);
s32 SIIsChannelBusy(s32 channel);
s32 SIRegisterPollingHandler(SIPollingHandler handler);     /* called when all of them have answered */
s32 SIUnregisterPollingHandler(SIPollingHandler handler);
void SIInit(void);
u32 SIGetStatus(s32 channel);
void SISetCommand(s32 channel, u32 command);                /* what is sent to it for every picture, */
void SITransferCommands(void);                              /* from now on */
u32 SISetXY(u32 lines, u32 times);                          /* how often they are asked */
u32 SIEnablePolling(u32 channels);                          /* both return the setting */
u32 SIDisablePolling(u32 channels);
s32 SIGetResponse(s32 channel, u32* data);                  /* two words; 0: nothing new */
s32 SITransfer(s32 channel, void* output, u32 outputBytes, void* input, u32 inputBytes, SICallback done, s64 delay);
u32 SIGetType(s32 channel);                                 /* what is plugged in, bits of its answer; asks it again if need be */
u32 SIGetTypeAsync(s32 channel, SITypeCallback callback);
u32 SIDecodeType(u32 type);                                 /* only the kind; 8, 0x40, 0x80: nothing useful */
enum { kSiStandard = 0x09000000 };                          /* of its results: the console's own controller */
u32 SIProbe(s32 channel);                                   /* both together */
void SISetSamplingRate(u32 milliseconds);
void SIRefreshSamplingRate(void);                           /* the same again, after another TV mode */

extern u32 gSiFixChannels;                                  /* 8027DFE8  bit 31 - n: the controller of channel n gets back the number it had */

#endif
