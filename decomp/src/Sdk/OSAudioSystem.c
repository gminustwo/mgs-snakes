#include "Runtime/String.h"
#include "Sdk/Hardware.h"
#include "Sdk/OS.h"

enum {                                  /* the sound chip's control register */
    kReset = 1, kInterruptCpu = 2, kHalt = 4, kAramDone = 0x20, kDmaBusy = 0x200, kBooting = 0x400, kBootFromIpl = 0x800,
    kNoInterrupts = 0x8AC
};

#define CONTROL gDspRegs[5]
#define MAIL_FROM_CHIP (gDspRegs[2] << 16 | gDspRegs[3])

/* A program for the sound chip that says hello and stops. */
static u32 sHello[32] = {
    0x029F0010, 0x029F0033, 0x029F0034, 0x029F0035, 0x029F0036, 0x029F0037, 0x029F0038, 0x029F0039,
    0x12061203, 0x12041205, 0x00808000, 0x0088FFFF, 0x00841000, 0x0064001D, 0x02180000, 0x81001C1E,
    0x00441B1E, 0x00840800, 0x00640027, 0x191E0000, 0x00DEFFFC, 0x02A08000, 0x029C0028, 0x16FC0054,
    0x16FD4348, 0x002102FF, 0x02FF02FF, 0x02FF02FF, 0x02FF02FF, 0x00000000, 0x00000000, 0x00000000,
};

static inline void WaitTicks(s32 ticks) {
    u32 start = OSGetTick();
    while ((s32)(OSGetTick() - start) < ticks) {}
}

/* Runs that program from the start of the main memory's second third; what was there goes to the arena's end meanwhile. */
void OSInitAudioSystem(void) {
    u16 control;
    u16 high;
    u32 mail;

    memcpy((u8*)OSGetArenaHi() - sizeof(sHello), (void*)0x81000000, sizeof(sHello));
    memcpy((void*)0x81000000, sHello, sizeof(sHello));
    DCFlushRange((void*)0x81000000, sizeof(sHello));

    gDspRegs[9] = 0x43;
    CONTROL = kNoInterrupts;
    CONTROL |= kReset;
    while (CONTROL & kReset) {}
    gDspRegs[0] = 0;
    while (MAIL_FROM_CHIP & 0x80000000) {}

    /* Twice, 32 bytes from there to the start of the sound memory. */
    *(volatile u32*)&gDspRegs[16] = 0x1000000;
    *(volatile u32*)&gDspRegs[18] = 0;
    *(volatile u32*)&gDspRegs[20] = 32;
    control = CONTROL;
    while (!(control & kAramDone)) control = CONTROL;
    CONTROL = control;
    WaitTicks(0x892);
    *(volatile u32*)&gDspRegs[16] = 0x1000000;
    *(volatile u32*)&gDspRegs[18] = 0;
    *(volatile u32*)&gDspRegs[20] = 32;
    control = CONTROL;
    while (!(control & kAramDone)) control = CONTROL;
    CONTROL = control;

    CONTROL &= ~kBootFromIpl;
    while (CONTROL & kBooting) {}
    CONTROL &= ~kHalt;
    high = gDspRegs[2];
    while (!(high & 0x8000)) high = gDspRegs[2];
    mail = high << 16;
    if ((mail | gDspRegs[3]) != 0x544348) {}            /* nothing comes of a wrong answer */
    CONTROL |= kHalt;
    CONTROL = kNoInterrupts;
    CONTROL |= kReset;
    while (CONTROL & kReset) {}

    memcpy((void*)0x81000000, (u8*)OSGetArenaHi() - sizeof(sHello), sizeof(sHello));
}

void OSStopAudioSystem(void) {
    u16 control;
    CONTROL = kBootFromIpl | kHalt;
    control = gDspRegs[27];
    gDspRegs[27] = control & ~0x8000;
    control = CONTROL;
    while (control & kBooting) control = CONTROL;
    control = CONTROL;
    while (control & kDmaBusy) control = CONTROL;
    CONTROL = kNoInterrupts;
    gDspRegs[0] = 0;
    while (MAIL_FROM_CHIP & 0x80000000) {}
    WaitTicks(0x2C);
    CONTROL |= kReset;
    control = CONTROL;
    while (control & kReset) control = CONTROL;
}
