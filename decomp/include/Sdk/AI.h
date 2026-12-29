#ifndef SDK_AI_H
#define SDK_AI_H

#include "types.h"

/* What plays the sound: the samples a DMA brings from main memory, and the music streamed from the disc. */

typedef void (*AIDCallback)(void);

AIDCallback AIRegisterDMACallback(AIDCallback callback);    /* returns the one before */
void AIInitDMA(u32 address, u32 bytes);
void AIStartDMA(void);
void AISetStreamPlayState(u32 state);           /* 1: plays */
u32 AIGetStreamPlayState(void);
void AISetDSPSampleRate(u32 rate);              /* 0: 32 kHz, 1: 48 kHz */
u32 AIGetDSPSampleRate(void);
void AISetStreamSampleRate(u32 rate);           /* 1: 48 kHz */
u32 AIGetStreamSampleRate(void);
void AISetStreamVolLeft(u8 volume);
u8 AIGetStreamVolLeft(void);
void AISetStreamVolRight(u8 volume);
u8 AIGetStreamVolRight(void);
void AIInit(u8* stack);                         /* stack: its end, for the DMA's callback; NULL: the interrupted thread's */

#endif
