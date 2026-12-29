#include "Sdk/OS.h"
#include "Sdk/PPCArch.h"

/* What a debugger on the development hardware and the program share, at a fixed place. */
typedef struct DBInterface {
    s32 mPresent;
    u32 mExceptions;                /* 0x4  the debugger wants those */
    u32 mDestination;               /* 0x8  where they go, a physical address */
} DBInterface;

static DBInterface* sInterface;
static s32 sVerbose;

static void DBExceptionDestination(void);

void DBInit(void) {
    sInterface = (DBInterface*)0x80000040;
    ((DBInterface*)0x80000040)->mDestination = (u32)DBExceptionDestination - 0x80000000;
    sVerbose = 1;
}

void DBExceptionDestinationAux(void) {
    u32 physical = *(u32*)0xC0;
    OSContext* context = (OSContext*)(physical + 0x80000000);

    OSReport("DBExceptionDestination\n");
    OSDumpContext(context);
    PPCHalt();
}

/* Reached with the translation of addresses off, which it turns on. */
#ifdef __MWERKS__
static asm void DBExceptionDestination(void) {
    nofralloc
    mfmsr r3
    ori r3, r3, 0x30
    mtmsr r3
    b DBExceptionDestinationAux
}
#else
static void DBExceptionDestination(void) {
    __builtin_ppc_mtmsr(__builtin_ppc_mfmsr() | 0x30);
    DBExceptionDestinationAux();
}
#endif

s32 DBIsExceptionMarked(u8 exception) {
    return sInterface->mExceptions & 1 << exception;
}

void DBPrintf(const char* format, ...) {}
