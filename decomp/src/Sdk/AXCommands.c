#include "Sdk/AX.h"
#include "Sdk/OS.h"

/* The list of commands for one frame. */
enum {
    kSetUp = 0,                     /* the address of what fades out after stopped voices */
    kAddVoices = 2,                 /* the address of the first voice's block; kRunVoices mixes them */
    kRunVoices = 3,
    kEffectA = 4,                   /* what goes out to it, what comes back */
    kEffectB = 5,
    kSetSurround = 7,
    kFinish = 14,                   /* the surround buffer, the output */
    kEnd = 15,
    kSecondOutput = 16,
    kSetSurroundSecond = 17,
    kCompress = 18,
    kEffectA4 = 19                  /* the one with four channels */
};

static u16 sLists[2][0x180];
static u32 sListIndex;
static u16* sWrite;
static u32 sCycles;                 /* what the sound processor needs for it, more or less */
static u32 sCompressor;
u32 gAxMode;

static inline void Write(u16 word) {
    *sWrite = word;
    sWrite++;
}

#define WRITE_ADDRESS(address)      \
    Write((u16)((address) >> 16));  \
    Write((u16)(address))

u32 AXGetCommandCycles(void) { return sCycles; }

u32 AXGetCommandList(void) {
    u32 list = (u32)sLists[sListIndex];
    sListIndex++;
    sListIndex &= 1;
    sWrite = sLists[sListIndex];
    return list;
}

void AXBuildCommandList(u32 surround, u32 output) {
    u32 address;
    u16* start = sWrite;
    sCycles = 425;
    address = AXGetDepop();
    Write(kSetUp);
    WRITE_ADDRESS(address);
    sCycles += 11844;
    switch (gAxMode) {
    case 0:
        Write(kSetSurround);
        WRITE_ADDRESS(surround);
        sCycles += 1350;
        break;
    case 1:
        Write(kSetSurroundSecond);
        WRITE_ADDRESS(surround);
        sCycles += 1510;
        break;
    case 2:
        break;
    }
    address = AXGetVoiceParams();
    Write(kAddVoices);
    WRITE_ADDRESS(address);
    Write(kRunVoices);
    if (gAxMode == 2) {
        AXGetAuxAInput(&address);
        if (address != 0) {
            Write(kEffectA4);
            WRITE_ADDRESS(address);
            AXGetAuxAInputSurround(&address);
            WRITE_ADDRESS(address);
            AXGetAuxAOutput(&address);
            WRITE_ADDRESS(address);
            AXGetAuxAOutputRight(&address);
            WRITE_ADDRESS(address);
            AXGetAuxAOutputSurround(&address);
            WRITE_ADDRESS(address);
            AXGetAuxBOutputSurround(&address);
            WRITE_ADDRESS(address);
            sCycles += 3565;
        }
        Write(kSecondOutput);
        AXGetSecondOutput(&address);
        WRITE_ADDRESS(address);
        AXGetSecondOutputNext(&address);
        WRITE_ADDRESS(address);
        sCycles += 3565;
    } else {
        AXGetAuxAInput(&address);
        if (address != 0) {
            Write(kEffectA);
            WRITE_ADDRESS(address);
            AXGetAuxAOutput(&address);
            WRITE_ADDRESS(address);
            sCycles += 3565;
        }
        AXGetAuxBInput(&address);
        if (address != 0) {
            Write(kEffectB);
            sCycles += 3565;
            WRITE_ADDRESS(address);
            AXGetAuxBOutput(&address);
            WRITE_ADDRESS(address);
        }
    }
    if (sCompressor != 0) {
        Write(kCompress);
        Write(0x8000);
        Write(10);
        WRITE_ADDRESS((u32)gAxCompressorTable);
        sCycles += 3000;
    }
    Write(kFinish);
    WRITE_ADDRESS(surround);
    WRITE_ADDRESS(output);
    sCycles += 10000;
    Write(kEnd);
    sCycles += 2;
    DCFlushRange(start, sizeof(sLists[0]));
}

void AXInitCommands(void) {
    gAxMode = 0;
    sListIndex = 0;
    sWrite = sLists[0];
    sCompressor = 1;
}

void AXSetMode(u32 mode) {
    if (gAxMode == mode) return;
    gAxMode = mode;
}
