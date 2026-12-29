#ifndef ENGINE_MEMORY_H
#define ENGINE_MEMORY_H

#include "types.h"

/* The heaps. Memory is cut into blocks, each with a header before it; they know their neighbors, and the free ones are on a list in the
 * order of their addresses. Everything is rounded to 32 bytes, a line of the cache. */

enum { kHeaps = 6 };

enum {
    kHeapMain = 2,                          /* GV_AllocMemory */
    kHeapStage = 4                          /* files of the stage */
};

enum {
    kBlockSize = 0x07FFFFFF,                /* the size's bits in mSize, the header included */
    kBlockAligned = 0x40000000,             /* in the word before the memory: the low half is how far that is from the block's own */
    kBlockFree = 0x80000000,
    kBlockMagic = 0xC001C01D
};

typedef struct MemoryBlock {
    struct MemoryBlock* mPrev;              /* 0x00  the neighbors in memory */
    struct MemoryBlock* mNext;              /* 0x04 */
    struct MemoryBlock* mNextFree;          /* 0x08  or the next one to be freed */
    u8 x0c_[4];
    u32 mMagic;                             /* 0x10 */
    struct Heap* mHeap;                     /* 0x14 */
    u8 mGuard[4];                           /* 0x18  0xA1 */
    s32 mSize;                              /* 0x1C */
} MemoryBlock;
CHECK_SIZEOF(MemoryBlock, 0x20);

typedef struct Heap {
    MemoryBlock mBlock;                     /* 0x00  empty; the lists begin here */
    MemoryBlock* mLater;                    /* 0x20  freed at the end of the frame */
    s32 mSize;                              /* 0x24 */
    s32 mFree;                              /* 0x28 */
} Heap;
CHECK_SIZEOF(Heap, 0x2C);

void HeapInit(s32 heap, s32 r4, void* start, s32 size);     /* 7F3C8C34 */
void HeapsClear(void);                                      /* 7F3C8CB4 */
void* HeapAlloc(s32 heap, void** out, s32 size, s32 align); /* 7F3C8D04  NULL: no room; the address goes to out as well */
void HeapFree(s32 heap, void* p);                           /* 7F3C8EC8 */
void HeapShrink(s32 heap, void* p, s32 size);               /* 7F3C9004  gives back what is behind the first bytes */
s32 HeapLargest(s32 heap);                                  /* 7F3C90C0  the largest piece that can be had */
s32 HeapFreeSize(s32 heap);                                 /* 7F3C9108 */
void HeapFreeLater(s32 heap, void* p);                      /* 7F3C927C */
void HeapsFreeNow(void);                                    /* 7F3C91FC  what HeapFreeLater was asked to */

void MemClear(void* at, s32 size);                          /* 7F3C9120 */
void* GV_AllocMemory(s32 size);                             /* 7F3C9148  stops the game when there is none */
void GV_FreeMemory(void* p);                                /* 7F3C91A8 */
void MemoryShrink(void* p, s32 size);                       /* 7F3C91D0 */
void MemoryFreeLater(void* p);                              /* 7F3C92C4  what is drawn may still be needed in this frame */

#endif
