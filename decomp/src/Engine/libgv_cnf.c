#include "Engine/MemoryMap.h"
#include "Sdk/OS.h"

/* The game's own messages call this file so. */

enum {
    kResidentSize = 0x380000,
    kMainHeapSize = 0xDCF800,
    kVirtualSize = 0xA7C000
};

u8* gMemoryStart;
static u8* sVirtual1;               /* 805ACBEC  nobody reads the ones without a use in their name */
u8* gStageHeapStart;
u8* gResidentFarEnd;
static u8* sVirtual2;               /* 805ACBF8 */
u8* gVirtualStart;
u8* lbl_805ACC00;                   /* the main heap's end; 7F017D5C reads it */
u8* gResidentEnd;
static u8* sHeap1;                  /* 805ACC08 */
static u8* sHeap2;                  /* 805ACC0C */
static u8* sHeap3;                  /* 805ACC10 */
u8* gMainHeapEnd;
u8* gMainHeapStart;
s32 gMemorySize;
s32 gMainHeapSize;

void* fn_800069A4(u32 size);        /* the start of the virtual memory */

void MemoryMapInit(void) {
    u8* at;

    if (gMainHeapSize == 0) {
        gMainHeapSize = kMainHeapSize;
    }
    gMemorySize = gMainHeapSize + 0x400000;
    gMemoryStart = fn_8004DD4C(gMemorySize, 1, "libgv_cnf.c", 94);
    gResidentEnd = gMemoryStart + kResidentSize;
    gMainHeapStart = gResidentEnd;
    gMainHeapEnd = gMainHeapStart + gMainHeapSize;
    sHeap2 = gMainHeapEnd - 0x600000;
    sHeap1 = gMainHeapEnd - 0x300000;
    lbl_805ACC00 = gMainHeapEnd;
    sHeap3 = gMainHeapEnd + 0x80000;
    at = fn_800069A4(kVirtualSize);
    gVirtualStart = at;
    sVirtual1 = at + 0x8000;
    sVirtual2 = at + 0x4AC800;
    gResidentFarEnd = at + 0x7CA000;
    gStageHeapStart = gResidentFarEnd;
}
