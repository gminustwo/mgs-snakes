#include "Engine/Memory.h"
#include "Runtime/String.h"
#include "Sdk/OS.h"

/* memory.c by its own message */

static Heap gHeaps[kHeaps];

static void BlockInit(MemoryBlock* block, s32 size) {
    block->mPrev = NULL;
    block->mNext = NULL;
    block->mNextFree = NULL;
    block->mSize = size;
    block->mMagic = kBlockMagic;
    block->mHeap = NULL;
    memset(block->mGuard, 0xA1, sizeof(block->mGuard));
}

void HeapInit(s32 heap, s32 r4, void* start, s32 size) {
    Heap* to = &gHeaps[heap];
    MemoryBlock* block = start;

    BlockInit(block, size);
    block->mSize |= kBlockFree;
    BlockInit(&to->mBlock, r4);
    to->mBlock.mNext = block;
    block->mPrev = &to->mBlock;
    to->mBlock.mNextFree = block;
    to->mLater = NULL;
    to->mSize = size;
    to->mFree = size;
}

void HeapsClear(void) {
    s32 i;

    for (i = 0; i < kHeaps; i++) {
        BlockInit(&gHeaps[i].mBlock, 0);
    }
}

void* HeapAlloc(s32 heap, void** out, s32 size, s32 align) {
    Heap* from = &gHeaps[heap];
    MemoryBlock* block = from->mBlock.mNextFree;
    MemoryBlock* before = &from->mBlock;
    void* result;
    s32 need, at, have, skip;

    need = (((size + 0x1F) & ~0x1F) + sizeof(MemoryBlock) + 0x1F) & ~0x1F;
    result = NULL;
    for (; block != NULL; before = block, block = block->mNextFree) {
        have = block->mSize & kBlockSize;
        if (have < need) {
            continue;
        }
        if (align > 0x20) {
            skip = (s32)(block + 1);
            at = (skip + align - 1) & ~(align - 1);
            skip = at - skip;
            if (have < need + skip) {
                continue;
            }
            need += skip;
            if (skip > 0) {
                ((s32*)at)[-1] = skip | kBlockAligned;
                *(s32*)(block + 1) = skip | kBlockAligned;
            }
            result = (void*)at;
        } else {
            result = block + 1;
        }
        if (have > need + (s32)sizeof(MemoryBlock)) {
            MemoryBlock* rest;
            MemoryBlock* after;

            block->mSize = need;
            rest = (MemoryBlock*)((u8*)block + need);
            after = block->mNext;
            if (after != NULL && (after->mSize & kBlockFree)) {
                if ((rest->mNext = after->mNext) != NULL) {
                    after->mNext->mPrev = rest;
                }
                rest->mSize = (after->mSize & kBlockSize) + (have - need);
                rest->mNextFree = after->mNextFree;
            } else {
                rest->mSize = have - need;
                rest->mNextFree = block->mNextFree;
                rest->mNext = block->mNext;
                if (after != NULL) {
                    after->mPrev = rest;
                }
            }
            rest->mPrev = block;
            block->mNext = rest;
            before->mNextFree = rest;
            rest->mSize |= kBlockFree;
            rest->mMagic = kBlockMagic;
            rest->mHeap = from;
        } else {
            block->mSize &= ~(kBlockFree | 0x20000000);
            before->mNextFree = block->mNextFree;
        }
        from->mFree -= block->mSize & kBlockSize;
        break;
    }
    if (out != NULL) {
        *out = result;
    }
    return result;
}

static MemoryBlock* BlockOf(void* p) {
    s32 word = ((s32*)p)[-1];

    if (word & kBlockAligned) {
        p = (u8*)p - (word & 0xFFFF);
    }
    return (MemoryBlock*)p - 1;
}

void HeapFree(s32 heap, void* p) {
    Heap* to;
    MemoryBlock* block;
    MemoryBlock* near;

    if (p == NULL) {
        return;
    }
    to = &gHeaps[heap];
    block = BlockOf(p);
    near = block->mPrev;
    to->mFree += block->mSize & kBlockSize;
    if (near->mSize & kBlockFree) {
        if ((near->mNext = block->mNext) != NULL) {
            near->mNext->mPrev = near;
        }
        near->mSize = (near->mSize & kBlockSize) + (block->mSize & kBlockSize);
        near->mSize |= kBlockFree;
        block = near;
    } else {
        for (near = &to->mBlock; near != NULL; near = near->mNextFree) {
            if (near->mNextFree > block || near->mNextFree == NULL) {
                block->mNextFree = near->mNextFree;
                near->mNextFree = block;
                break;
            }
        }
    }
    near = block->mNext;
    if (near != NULL && (near->mSize & kBlockFree)) {
        if ((block->mNext = near->mNext) != NULL) {
            near->mNext->mPrev = block;
        }
        block->mSize = (block->mSize & kBlockSize) + (near->mSize & kBlockSize);
        block->mNextFree = near->mNextFree;
    }
    block->mSize |= kBlockFree;
}

void HeapShrink(s32 heap, void* p, s32 size) {
    Heap* to = &gHeaps[heap];
    MemoryBlock* block = BlockOf(p);
    u32 left;

    size = ((u8*)p + ((size + 0x1F) & ~0x1F)) - (u8*)block;
    left = (block->mSize & kBlockSize) - size;
    if (left > sizeof(MemoryBlock)) {
        MemoryBlock* rest = (MemoryBlock*)((u8*)block + size);

        rest->mSize = left;
        rest->mNextFree = NULL;
        rest->mMagic = kBlockMagic;
        rest->mHeap = to;
        rest->mPrev = block;
        if ((rest->mNext = block->mNext) != NULL) {
            block->mNext->mPrev = rest;
        }
        block->mNext = rest;
        block->mSize = size;
        HeapFree(heap, rest + 1);
    }
}

s32 HeapLargest(s32 heap) {
    MemoryBlock* block;
    s32 most = 0;

    for (block = &gHeaps[heap].mBlock; block != NULL; block = block->mNextFree) {
        s32 size = block->mSize & kBlockSize;

        if (most < size) {
            most = size;
        }
    }
    if (most > 0) {
        most -= sizeof(MemoryBlock);
    }
    return most;
}

s32 HeapFreeSize(s32 heap) {
    Heap* of = &gHeaps[heap];

    return of->mFree;
}

void MemClear(void* at, s32 size) {
    memset(at, 0, size);
}

void* GV_AllocMemory(s32 size) {
    void* p = HeapAlloc(kHeapMain, NULL, size, 0x20);

    if (p == NULL) {
        OSPanic("memory.c", 1197, "GV_AllocMemory: no memory");
    }
    return p;
}

void GV_FreeMemory(void* p) {
    HeapFree(kHeapMain, p);
}

void MemoryShrink(void* p, s32 size) {
    HeapShrink(kHeapMain, p, size);
}

void HeapsFreeNow(void) {
    s32 i;
    Heap* heap;
    MemoryBlock* block;
    MemoryBlock* next;

    for (i = 0; i < kHeaps; i++) {
        heap = &gHeaps[i];
        if (heap->mLater != NULL) {
            for (block = heap->mLater; block != NULL; block = next) {
                next = block->mNextFree;
                HeapFree(i, block + 1);
            }
            heap->mLater = NULL;
        }
    }
}

void HeapFreeLater(s32 heap, void* p) {
    Heap* to = &gHeaps[heap];
    MemoryBlock* block = BlockOf(p);

    block->mNextFree = to->mLater;
    to->mLater = block;
}

void MemoryFreeLater(void* p) {
    HeapFreeLater(kHeapMain, p);
}
