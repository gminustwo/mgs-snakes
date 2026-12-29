#include "Sdk/VM.h"
#include "Engine/BootPager.h"
#include "Sdk/OS.h"
#include "Sdk/PPCArch.h"
#include "Runtime/String.h"

/* The paged memory's places in ARAM. The part of ARAM that is used is told by the module's loader. */

enum { kStored = 0x80000000 };      /* in sAramOf, together with the address: something was written there */

static u32* sPageAt;                /* for each page of ARAM the paged address that has it, 0: free */
static u32* sAramOf;                /* for each page its address in ARAM */
static u32 sUsed;
static u32 sLast;                   /* the page of ARAM that was given away last */

#define PAGE(address) (((address) >> 12) & (kVMPages - 1))

s32 VMAlloc(u32 address, u32 size) {
    u32 i;
    u32 first = VMGetAramStart() >> 12;
    u32 end = first + (VMGetAramSize() >> 12);

    if (sLast < first) {
        sLast = first;
    }
    if (sUsed + size > VMGetAramSize()) {
        return 0;
    }
    for (i = 0; i < size; i += kVMPageSize) {
        u32 page = address + i;

        do {
            sLast++;
            if (sLast >= end) {
                sLast = first;
            }
        } while (sPageAt[sLast] != 0);
        sPageAt[sLast] = page;
        sAramOf[PAGE(page)] = sLast << 12;
        sUsed += kVMPageSize;
    }
    return 1;
}

u32 VMAramFree(void) {
    return VMGetAramSize() - sUsed;
}

u32 VMAramOf(u32 address) {
    u32 at = sAramOf[PAGE(address)] & ~kStored;

    if (at != 0) {
        return at;
    }
    VMNotAllocated(address);
    return 0;
}

s32 VMIsAllocated(u32 address) {
    return (sAramOf[PAGE(address)] & ~kStored) != 0;
}

void VMNotAllocated(u32 address) {
    char text[1024];

    sprintf(text, "Virtual address (%x) has not been allocated. Call VMAlloc on virtual address ranges before using them.", address);
    PPCHalt();
}

void VMMarkStored(u32 address) {
    sAramOf[PAGE(address)] |= kStored;
}

s32 VMIsStored(u32 address) {
    return (sAramOf[PAGE(address)] & kStored) != 0;
}

void VMInitAramOfPages(void) {
    u32 i;
    u32 start = (u32)OSGetArenaLo();
    u32 end;

    sAramOf = (u32*)start;
    end = (u32)sAramOf + kVMPages * sizeof(u32);
    OSSetArenaLo((void*)end);
    for (i = 0; i < kVMPages * sizeof(u32); i += sizeof(u32)) {
        *(u32*)((u32)sAramOf + i) = 0;
    }
}

void VMInitAramPages(void) {
    u32 i;

    sPageAt = OSGetArenaLo();
    OSSetArenaLo(sPageAt + kVMAramPages);
    for (i = 0; i < kVMAramPages * sizeof(u32); i += sizeof(u32)) {
        *(u32*)((u32)sPageAt + i) = 0;
    }
}
