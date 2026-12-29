#include "Sdk/AI.h"
#include "Sdk/DVD.h"
#include "Sdk/Hardware.h"
#include "Sdk/OSRegisters.h"

/* Starts the disc's first program again: loads the second part of its loader, which knows how. */

/* The head of that loader. */
typedef struct LoaderHeader {
    char mDate[16];
    u32 mEntry;                     /* 0x10 */
    u32 mSize;                      /* 0x14 */
    u32 mRebootSize;                /* 0x18  a second part behind the first, for this */
    u32 x1c_;
} LoaderHeader;
CHECK_SIZEOF(LoaderHeader, 0x20);

enum { kLoaderOnDisc = 0x2440 };
#define REBOOT_CODE ((void*)0x81300000)

/* Memory that outlives the restart. */
#ifdef __MWERKS__
u32 gResetCode : 0x817FFFFC;
u32 gResetMenu : 0x817FFFF8;
#else
#define gResetCode (*(u32*)0x817FFFFC)
#define gResetMenu (*(u32*)0x817FFFF8)
#endif


static u8* sKeptStart;                      /* a part of the memory the loader leaves alone (a guess); nothing sets them */
static u8* sKeptEnd;
static volatile s32 sDiscReady;
static LoaderHeader sHeader;

/* Assembly in the game, as the memory behind it is another program now. */
#ifdef __MWERKS__
static asm void RebootRun(register void* code) {
    nofralloc
    sync
    isync
    mtlr code
    blr
}
#else
static void RebootRun(void* code) {
    __builtin_ppc_sync();
    __builtin_ppc_isync();
    ((void (*)(void))code)();
}
#endif

static void DiscReady(s32 result, DVDCommandBlock* block) {
    sDiscReady = 1;
}

/* For a second at most, and only while the disc is in. */
#define WAIT_WHILE(condition)                                                                  \
    {                                                                                          \
        s64 start = OSGetTime();                                                               \
        while (condition) {                                                                    \
            if (!DVDCheckDisk() || OSGetTime() - start > TICKS_PER_SECOND) OSDoHotReset(gResetCode); \
        }                                                                                      \
    }

static inline s32 DiscStreams(void) {
    return DVDGetCurrentDiskID()->mStreaming ? 1 : 0;
}

static inline void Read(void* to, s32 size, s32 offset) {
    DVDCommandBlock block;

    DVDReadAbsAsyncPrio(&block, to, size, kLoaderOnDisc + offset, NULL, 0);
    WAIT_WHILE(DVDGetCommandBlockStatus(&block) != 0)
}

void OSReboot(u32 code, s32 toMenu) {
    OSContext context;
    s32 offset;
    u32 size;

    OSDisableInterrupts();
    gResetCode = 0;
    gResetMenu = 0;
    gRebooted = 1;
    gLeftStart = sKeptStart;
    gLeftEnd = sKeptEnd;
    OSClearContext(&context);
    OSSetCurrentContext(&context);
    DVDInit();
    DVDSetAutoInvalidation(1);
    DVDResume();
    sDiscReady = 0;
    DVDPrepareForReset(DiscReady);
    OSMaskInterrupts(0xFFFFFFE0);
    OSUnmaskInterrupts(0x400);
    OSEnableInterrupts();
    WAIT_WHILE(sDiscReady != 1)
    if (!lbl_8027E004 && DiscStreams()) {
        DVDCommandBlock block;

        AISetStreamVolLeft(0);
        AISetStreamVolRight(0);
        DVDCancelStreamAsync(&block, NULL);
        WAIT_WHILE(DVDGetCommandBlockStatus(&block) != 0)
        AISetStreamPlayState(0);
    }
    Read(&sHeader, sizeof(LoaderHeader), 0);
    offset = sHeader.mSize + sizeof(LoaderHeader);
    size = (sHeader.mRebootSize + 31) & ~31;
    Read(REBOOT_CODE, size, offset);
    ICInvalidateRange(REBOOT_CODE, size);
    OSDisableInterrupts();
    ICFlashInvalidate();
    RebootRun(REBOOT_CODE);
}
