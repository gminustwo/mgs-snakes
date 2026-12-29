#include "Runtime/String.h"
#include "Sdk/OS.h"
#include "Sound/StreamMemory.h"

/* sd_mem.c, the name from the game's own messages: the heap of the streams and the decoder. */

enum { kBlockFree = 1, kBlockUsed, kBlockEnd };

#define FILE_NAME "sd_mem.c"         /* __FILE__ in the game, as the lines are its __LINE__ */
#define kBlockMark 0x6666BABE

/* In front of every block, 32 bytes so that the memory behind it begins a line of the cache. */
typedef struct HeapBlock {
    u32 mMark;                      /* 0x00  kBlockMark; nothing checks it */
    struct HeapBlock* mNext;        /* 0x04 */
    struct HeapBlock* mPrevious;    /* 0x08 */
    u32 mSize;                      /* 0x0C  without this head */
    s32 mState;                     /* 0x10 */
    u8 x14_[0xB];
    u8 mOwner;                      /* 0x1F */
} HeapBlock;
CHECK_SIZEOF(HeapBlock, 0x20);

static HeapBlock* sFirst;
static HeapBlock* sLast;
static u8* sScratch;                /* one block of the heap */
static u32 sScratchSize;
static u8* sScratchAt;              /* what comes next */
static u8* sScratchMost;            /* the furthest that ever came */

#define ROUND_UP(size) (((size) + 31) & ~31)

void SoundHeapInit(void* memory, u32 size, const char* file, s32 line) {
    s32 enabled;
    if (memory != NULL && size != 0) {
        enabled = OSDisableInterrupts();
        sFirst = memory;
        sLast = (HeapBlock*)((u8*)memory + size - 32);
        sScratch = NULL;
        memset(memory, 0, 4);
        memset(sLast, 0, 4);

        sFirst->mMark = kBlockMark;
        sFirst->mNext = sLast;
        sFirst->mPrevious = NULL;
        sFirst->mSize = size - 2 * sizeof(HeapBlock);
        sFirst->mState = kBlockFree;
        DCFlushRangeNoSync(sFirst, sizeof(HeapBlock));

        sLast->mMark = kBlockMark;
        sLast->mNext = NULL;
        sLast->mPrevious = sFirst;
        sLast->mSize = 0;
        sLast->mState = kBlockEnd;
        DCFlushRange(sLast, sizeof(HeapBlock));
        OSRestoreInterrupts(enabled);
    }
}

/* Takes the first `size` bytes of a block, and makes a free block of the rest if that is worth it. */
static void TakeBlock(HeapBlock* block, u32 size, u8 owner) {
    HeapBlock* rest;
    if (block->mSize > size + 2 * sizeof(HeapBlock)) {
        rest = (HeapBlock*)((u8*)(block + 1) + size);
        rest->mMark = kBlockMark;
        rest->mSize = block->mSize - size - sizeof(HeapBlock);
        rest->mPrevious = block;
        rest->mNext = block->mNext;
        rest->mNext->mPrevious = rest;
        rest->mState = kBlockFree;
        rest->mOwner = 0;
        DCFlushRangeNoSync(rest, sizeof(HeapBlock));
        DCFlushRangeNoSync(rest->mNext, sizeof(HeapBlock));
        block->mMark = kBlockMark;
        block->mSize = size;
        block->mNext = rest;
    }
    block->mOwner = owner;
    block->mState = kBlockUsed;
    DCFlushRange(block, sizeof(HeapBlock));
}

static HeapBlock* FindFree(u32 size) {
    HeapBlock* block;
    HeapBlock* best;
    best = NULL;
    block = sFirst;
    while (block->mState != kBlockEnd) {
        if (block->mState == kBlockFree && block->mSize >= size && (best == NULL || best->mSize > block->mSize)) {
            best = block;
        }
        block = block->mNext;
    }
    return best;
}

void* SoundAlloc(u32 size, const char* file, s32 line, u8 owner) {
    HeapBlock* block;
    void* result = NULL;
    s32 enabled;
    size = ROUND_UP(size);
    enabled = OSDisableInterrupts();
    block = FindFree(size);
    if (block != NULL) {
        TakeBlock(block, size, owner);
        result = block + 1;
    }
    OSRestoreInterrupts(enabled);
    return result;
}

void* SoundAllocClear(u32 count, u32 size, const char* file, s32 line, u8 owner) {
    u32 bytes = count * size;
    void* result = SoundAlloc(bytes, FILE_NAME, 272, owner);
    if (result != NULL) memset(result, 0, bytes);
    return result;
}

void* SoundRealloc(void* old, u32 size, const char* file, s32 line, u8 owner) {
    void* result = NULL;
    s32 enabled = OSDisableInterrupts();
    HeapBlock* block = (HeapBlock*)old - 1;
    HeapBlock* other;
    u32 had = block->mSize;
    size = ROUND_UP(size);
    if (old != NULL) {
        if (had < size) {
            SoundFree(old, FILE_NAME, 319);
            other = FindFree(size);
            if (other != NULL) {
                result = other + 1;
                if (old != result) memcpy(result, old, block->mSize);
                TakeBlock(other, size, owner);
            }
        } else {
            TakeBlock(block, size, owner);
            result = block + 1;
        }
    }
    OSRestoreInterrupts(enabled);
    return result;
}

void SoundFree(void* at, const char* file, s32 line) {
    s32 enabled;
    HeapBlock* first;
    HeapBlock* next;
    if (at != NULL) {
        enabled = OSDisableInterrupts();
        next = (HeapBlock*)at - 1;
        next->mState = kBlockFree;
        first = next;
        for (; first->mPrevious != NULL && first->mPrevious->mState == kBlockFree; first = first->mPrevious) {}
        do {
            next = next->mNext;
        } while (next->mState == kBlockFree);
        if (first->mNext != next) {
            first->mNext = next;
            first->mSize = (u8*)next - (u8*)first - sizeof(HeapBlock);
            next->mPrevious = first;
        }
        DCFlushRangeNoSync(next, sizeof(HeapBlock));
        DCFlushRange(first, sizeof(HeapBlock));
        OSRestoreInterrupts(enabled);
    }
}

void ScratchInit(u32 size) {
    sScratch = SoundAlloc(size, FILE_NAME, 571, 1);
    sScratchSize = size;
    sScratchAt = sScratch;
    sScratchMost = NULL;
}

void ScratchEnd(void) {
    if (sScratch != NULL) {
        SoundFree(sScratch, FILE_NAME, 607);
        sScratch = NULL;
        sScratchAt = NULL;
    }
}

s32 ScratchIsOpen(void) {
    return (s32)sScratch;
}

void* ScratchAlloc(u32 size) {
    u8* result = NULL;
    if (sScratchAt != NULL && sScratchSize - (sScratchAt - sScratch) >= size) {
        result = sScratchAt;
        sScratchAt += size;
        sScratchMost = sScratchMost > sScratchAt ? sScratchMost : sScratchAt;
    }
    return result;
}

void ScratchRelease(void* to) {
    if (sScratch != NULL && to != NULL) {
        sScratchAt = to;
        if ((u8*)to < sScratch || (u8*)to > sScratch + sScratchSize) sScratchAt = sScratch;
    }
}

void SoundFreeOwned(u8 owner) {
    HeapBlock* found;
    HeapBlock* block;
    do {
        found = NULL;
        for (block = sFirst; block->mState != kBlockEnd; block = block->mNext) {
            if (block->mState == kBlockUsed && block->mOwner == owner) {
                found = block;
                break;
            }
        }
        if (found != NULL) SoundFree(found + 1, FILE_NAME, 744);
    } while (found != NULL);
}
