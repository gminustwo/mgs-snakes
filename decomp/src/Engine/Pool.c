#include "Engine/Pool.h"

void PoolInit(Pool* pool, const char* name, void* start, void* end, s32 unit) {
    PoolBlock* block = start;

    pool->mName = name;
    pool->mStart = start;
    pool->mEnd = end;
    pool->x0c_ = end;
    pool->mFree.mNext = NULL;
    pool->mFree.mSize = 0;
    pool->mUnit = unit;
    block->mNext = NULL;
    block->mSize = (u8*)end - (u8*)start;
    pool->x0c_ = start;
    pool->mFree.mNext = block;
    pool->mFree.mSize = 0;
}

/* The first block that is large enough gives its end. Less than one unit is not left over. */
void* PoolAlloc(Pool* pool, s32 size) {
    PoolBlock* block;
    u32 least;
    s32 left;
    s32 have;
    PoolBlock* before;
    s32 unit = pool->mUnit;

    least = 16;
    size = (size + unit - 1) / unit * unit;
    if (unit >= 16) {
        least = unit;
    }
    block = &pool->mFree;
    before = block;
    for (; block != NULL; block = block->mNext) {
        have = block->mSize;
        if (have == size || (u32)(left = have - size) < least) {
            before->mNext = block->mNext;
            *(s32*)block = have;
            return block;
        }
        if ((s32)(have - least) > size) {
            block->mSize = left;
            block = (PoolBlock*)((u8*)block + have - size);
            *(s32*)block = size;
            return block;
        }
        before = block;
    }
    return NULL;
}

void PoolFree(Pool* pool, void* p, s32 size) {
    PoolBlock* block = p;
    PoolBlock* next;
    PoolBlock* before;
    PoolBlock* after;

    after = &pool->mFree;
    next = after;
    before = after;
    while (next != NULL) {
        if ((u8*)block + size == (u8*)next) {
            block->mNext = next->mNext;
            block->mSize = next->mSize + size;
            before->mNext = block;
            next = block->mNext;
            if (next == NULL) {
                return;
            }
            if ((u8*)next + next->mSize != (u8*)block) {
                return;
            }
            next->mSize += block->mSize;
            before->mNext = block->mNext;
            return;
        }
        if ((u8*)next + next->mSize == (u8*)block) {
            next->mSize += size;
            return;
        }
        if (block < next) {
            after = before;
        }
        before = next;
        next = next->mNext;
    }
    for (next = &pool->mFree; next != NULL; next = next->mNext) {
        if (next->mNext < block) {
            after = next;
            break;
        }
    }
    block->mSize = size;
    block->mNext = after->mNext;
    after->mNext = block;
}
