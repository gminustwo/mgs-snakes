#ifndef SDK_VM_H
#define SDK_VM_H

#include "types.h"

/* Paged memory: 32 MB at 0x7E000000, of which some pages of 4 KB are in main memory and the others in the sound memory (ARAM). A page
   that is touched while it isn't in main memory raises an exception, and the pager given to VMBaseInit brings it. */
enum { kVMStart = 0x7E000000, kVMPageSize = 0x1000, kVMPages = 0x2000, kVMFrames = 0x1000, kVMAramPages = 0x1000 };

/* VMMapping.c: which page is where in ARAM */
s32 VMAlloc(u32 address, u32 size);             /* 80048D2C  0: there isn't that much left */
u32 VMAramFree(void);                           /* 80048E2C  bytes */
u32 VMAramOf(u32 address);                      /* 80048E54 */
s32 VMIsAllocated(u32 address);                 /* 80048E94 */
void VMNotAllocated(u32 address);               /* 80048EB4  stops the program */
void VMMarkStored(u32 address);                 /* 80048EEC  ARAM has the page's contents from now on */
s32 VMIsStored(u32 address);                    /* 80048F04 */
void VMInitAramOfPages(void);                   /* 80048F18 */
void VMInitAramPages(void);                     /* 80048FC0 */

/* which frame is taken for the next page */
void VMSetPolicy(s32 policy);                   /* 80048A10  0, 1 or another: three ways to choose */
u32 VMTakeFrame(void);                          /* 80048A18 */

/* VMBase.c: the processor's page table, and the frames, the places for a page in main memory */
typedef struct VMTableEntry {
    u32 mUpper;                     /* 0x0  0x80000000: it counts; 0x3F: the page's upper bits */
    u32 mLower;                     /* 0x4  the address in main memory; 0x100: the page was used, 0x80: written to */
} VMTableEntry;

typedef void (*VMPager)(u32 address);

void VMBaseInit(VMPager pager);                 /* 80049060 */
void VMMapPage(u32 page, u32 memory, u32 frame);                /* 8004912C */
void VMUnmapPage(u32 page, u32 frame);          /* 80049198 */
s32 VMPageIsMapped(u32 page);                   /* 80049204 */
u32 VMPageWasUsed(u32 page);                    /* 8004922C */
s32 VMPageWasWritten(u32 page);                 /* 80049254 */
void VMSetPageUsed(u32 page, s32 used);         /* 8004927C */
u32 VMPageMemory(u32 page);                     /* 800492DC  where it is in main memory */
u32 VMPageInFrame(u32 frame);                   /* 80049308  0: none */
void VMSetPageInFrame(u32 frame, u32 page);     /* 80049318 */
s32 VMFrameIsLocked(u32 frame);                 /* 80049328 */
void VMLockFrame(u32 frame, s32 locked);        /* 80049334 */
void VMForEachWritten(void (*function)(u32 page));              /* 8004968C */

#endif
