#ifndef SDK_EXI_H
#define SDK_EXI_H

#include "Sdk/OS.h"

/* The serial bus of the memory cards, the clock's chip and the debugger's console: three channels. */

typedef void (*EXICallback)(s32 channel, struct OSContext* context);

enum { kExiRead, kExiWrite };
enum { kExiDma = 1, kExiImmediate = 2, kExiBusy = 3, kExiSelected = 4, kExiAttached = 8, kExiLocked = 0x10 };       /* EXIGetState */

s32 EXILock(s32 channel, u32 device, EXICallback free);     /* `free` is called when somebody else lets go of it */
s32 EXIUnlock(s32 channel);
s32 EXISelect(s32 channel, u32 device, u32 frequency);
s32 EXIDeselect(s32 channel);
s32 EXIImm(s32 channel, void* data, s32 size, u32 type, EXICallback done);      /* up to 4 bytes */
s32 EXIImmEx(s32 channel, void* data, s32 size, u32 type);                      /* any number, and waits */
s32 EXIDma(s32 channel, void* data, s32 size, u32 type, EXICallback done);
s32 EXISync(s32 channel);                                   /* waits for the end of the transfer */
s32 EXIProbe(s32 channel);
s32 EXIProbeEx(s32 channel);                                /* 1: something is there, 0: only just, -1: nothing */
s32 EXIAttach(s32 channel, EXICallback pulledOut);          /* claims the slot's interrupts */
s32 EXIDetach(s32 channel);
EXICallback EXISetExiCallback(s32 channel, EXICallback callback);       /* for the device's own interrupts; returns the old one */
u32 EXIGetState(s32 channel);
s32 EXIGetID(s32 channel, u32 device, u32* id);             /* asks the device what it is; 0: no answer */
void EXIInit(void);

#endif
