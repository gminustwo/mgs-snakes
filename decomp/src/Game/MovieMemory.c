#include "Game/MovieDecoder.h"
#include "Runtime/String.h"

/* The memory of the movies' decoders: up to three pieces, each a row of blocks. What is freed can be used again only when it is the last block,
   or when everything is free. */

enum {
    kFree = 0xBAADF00D,             /* the rest behind the last block */
    kUsed = 0x0A1BEEF0
};

typedef struct MovieBlock {
    u32 mMark;                      /* 0x0 */
    u32 mSize;                      /* 0x4  with this head */
    struct MoviePool* mPool;             /* 0x8 */
    s32 mIsFree;                    /* 0xC  only for the first one */
} MovieBlock;
CHECK_SIZEOF(MovieBlock, 0x10);

typedef struct MoviePool {
    u32 mFree;                      /* 0x0 */
    u32 mSize;                      /* 0x4 */
    u8* mMemory;                    /* 0x8 */
    u8* mNext;                      /* 0xC  the next block's contents, its head is before it */
} MoviePool;
CHECK_SIZEOF(MoviePool, 0x10);

static MoviePool sPools[3];              /* 805B0E78 */
static s32 sPoolCount;              /* 805B0EA8 */

#define HEAD(at) ((MovieBlock*)(at) - 1)

/* Walks the blocks up to the rest or a broken one, and says nothing. */
static void PoolCheck(MoviePool* pool) {
    u32 mark;
    MovieBlock* block = (MovieBlock*)(pool->mMemory + 0x10);

    while ((mark = block->mMark) == kFree || mark == kUsed) {
        if (mark == kFree) {
            return;
        }
        block = (MovieBlock*)((u8*)block + block->mSize);
    }
}

static u32 PoolMost(MoviePool* pool) {
    return pool->mFree - sizeof(MovieBlock);
}

static void* PoolAlloc(u32 size, MoviePool* pool) {
    u8* at;
    MovieBlock* next;

    PoolCheck(pool);
    size = (size + sizeof(MovieBlock) + 0x1F) & ~0x1F;
    pool->mFree -= size;
    at = pool->mNext;
    pool->mNext = at + size;
    HEAD(at)->mSize = size;
    HEAD(at)->mIsFree = 0;
    HEAD(at)->mMark = kUsed;
    HEAD(at)->mPool = pool;
    next = HEAD(pool->mNext);
    next->mMark = kFree;
    next->mSize = 0;
    next->mPool = pool;
    PoolCheck(pool);
    return at;
}

static void PoolInit(void* memory, u32 size, MoviePool* pool) {
    MovieBlock* next;

    pool->mMemory = memory;
    pool->mSize = size;
    memset(pool->mMemory, 0, size);
    pool->mNext = pool->mMemory + 0x20;
    pool->mFree = size - 0x20;
    next = HEAD(pool->mNext);
    next->mMark = kFree;
    next->mPool = pool;
}

static void PoolFree(void* at) {
    MovieBlock* block = HEAD(at);
    MovieBlock* before;
    MoviePool* pool = block->mPool;
    MovieBlock* next;

    before = (MovieBlock*)(pool->mMemory + 0x10);
    PoolCheck(pool);
    next = (MovieBlock*)((u8*)before + before->mSize);
    if (before == block) {
        before->mIsFree = 1;
        if (next->mMark == kFree) {
            before->mIsFree = 0;
            pool->mFree += before->mSize;
            before->mMark = kFree;
            PoolInit(pool->mMemory, pool->mSize, pool);
        }
        return;
    }
    while (block != next) {
        before = next;
        next = (MovieBlock*)((u8*)next + next->mSize);
    }
    if (((MovieBlock*)((u8*)block + next->mSize))->mMark == kFree) {
        pool->mFree += next->mSize;
        pool->mNext -= next->mSize;
        if (before->mIsFree == 1) {
            PoolInit(pool->mMemory, pool->mSize, pool);
        }
        next->mMark = kFree;
        next->mSize = 0;
    } else {
        before->mSize += next->mSize;
    }
    PoolCheck(pool);
}

void MovieMemoryInit(void** memory, s32* sizes, s32 count) {
    s32 i;

    for (i = 0; i < count; i++) {
        PoolInit(memory[i], sizes[i], &sPools[i]);
    }
    sPoolCount = count;
}

void* MovieAlloc(u32 size) {
    s32 i;
    void* at = NULL;

    for (i = 0; i < sPoolCount; i++) {
        if (PoolMost(&sPools[i]) > size) {
            at = PoolAlloc(size, &sPools[i]);
            break;
        }
    }
    return at;
}

void MovieFree(void* at) {
    PoolFree(at);
}
