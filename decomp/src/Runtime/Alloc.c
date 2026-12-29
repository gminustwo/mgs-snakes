#include "Runtime/Memory.h"

#include "Runtime/Files.h"
#include "Runtime/Stdio.h"
#include "Runtime/String.h"

/* malloc's memory. A heap is a big piece from the console, cut into blocks; the free ones are in a ring. What asks for 68 bytes or
   less gets a cell of a chunk, a block divided into cells of one size. */

enum { kLockMemory = 1 };
enum { kBlockUsed = 2, kPreviousUsed = 4, kBlockFlags = 7 };        /* in a block's mSize; sizes are multiples of 8 */
enum { kSmallestBlock = 0x50, kSmallestHeap = 0x10000, kLargestCell = 68, kCellHead = 4, kCellsAtMost = 256, kCellsAtLeast = 10 };
enum { kUsualChunk = 0xFEC };

typedef struct Block {
    u32 mSize;                      /* 0x0  with this header; also the last word of a free block */
    u32 mHeap;                      /* 0x4  the lowest bit is set: a cell has its chunk there */
    struct Block* mPrevious;        /* 0x8  in the ring; from here on the memory of a used one */
    struct Block* mNext;            /* 0xC */
} Block;
CHECK_SIZEOF(Block, 0x10);

typedef struct Heap {
    struct Heap* mPrevious;
    struct Heap* mNext;
    u32 mLargest;                   /* 0x8  no free block is larger */
    u32 mSize;                      /* 0xC  the last word of the heap is where the ring begins, null when it's empty */
} Heap;
CHECK_SIZEOF(Heap, 0x10);

struct Chunk;
typedef struct Cell {
    struct Chunk* mChunk;
    struct Cell* mNext;             /* the next free one; the memory of a used one */
} Cell;

typedef struct Chunk {
    struct Chunk* mPrevious;
    struct Chunk* mNext;
    u32 mCellSize;                  /* 0x08 */
    Cell* mFree;                    /* 0x0C */
    u32 mUsed;                      /* 0x10  cells */
} Chunk;
CHECK_SIZEOF(Chunk, 0x14);

typedef struct ChunkRing {          /* those with free cells come first */
    Chunk* mLast;
    Chunk* mFirst;
} ChunkRing;

typedef struct Pool {
    Heap* mHeaps;
    ChunkRing mChunks[6];
} Pool;
CHECK_SIZEOF(Pool, 0x34);

static const u32 sCellSizes[6] = { 4, 12, 20, 36, 52, 68 };
static Pool sPool;
static u8 sPoolReady;

#define BLOCK_SIZE(block) ((block)->mSize & ~kBlockFlags)
#define RING(heap) (*(Block**)((char*)(heap) + BLOCK_SIZE(heap) - 4))
#define AFTER(block, size) ((Block*)((char*)(block) + (size)))
#define LAST_WORD(block, size) (*(u32*)((char*)(block) + (size) - 4))
#define BLOCK_OF(memory) ((Block*)((char*)(memory) - 8))
#define HEAP_OF(block) ((Heap*)((block)->mHeap & ~1))

static inline void SetBlock(Block* block, u32 size, Heap* heap, s32 previousUsed, s32 used) {
    block->mHeap = (u32)heap | 1;
    block->mSize = size;
    if (previousUsed) block->mSize |= kPreviousUsed;
    if (used) {
        block->mSize |= kBlockUsed;
        AFTER(block, size)->mSize |= kPreviousUsed;
    } else {
        LAST_WORD(block, size) = size;
    }
}

/* Cuts a block in two. */
static inline Block* Divide(Block* block, u32 size) {
    u32 whole = BLOCK_SIZE(block);
    s32 isFree = !(block->mSize & kBlockUsed);
    s32 used = !isFree;
    Block* rest = AFTER(block, size);
    Heap* owner = HEAP_OF(block);
    SetBlock(block, size, owner, block->mSize & kPreviousUsed, used);
    SetBlock(rest, whole - size, owner, used, used);
    if (isFree) {
        rest->mNext = block->mNext;
        rest->mNext->mPrevious = rest;
        rest->mPrevious = block;
        block->mNext = rest;
    }
    return rest;
}

static inline void Take(Heap* heap, Block* block) {
    Block** ring;
    AFTER(block, BLOCK_SIZE(block));
    {
        u32 flags = block->mSize;
        block->mSize = flags | kBlockUsed;
        AFTER(block, flags & ~kBlockFlags)->mSize |= kPreviousUsed;
    }
    ring = &RING(heap);
    if (*ring == block) *ring = block->mNext;
    if (*ring == block) {
        *ring = NULL;
        heap->mLargest = 0;
    } else {
        block->mNext->mPrevious = block->mPrevious;
        block->mPrevious->mNext = block->mNext;
    }
}

/* Joins a free block with the one in front of it, if that is free too. */
static inline Block* JoinPrevious(Block* block, Block** ring) {
    if (!(block->mSize & kPreviousUsed)) {
        u32 size = LAST_WORD(block, 0);
        Block* previous;
        if (size & kBlockUsed) return block;
        previous = (Block*)((char*)block - size);
        previous->mSize &= kBlockFlags;
        previous->mSize |= (size + BLOCK_SIZE(block)) & ~kBlockFlags;
        if (!(previous->mSize & kBlockUsed)) LAST_WORD(previous, size + BLOCK_SIZE(block)) = size + BLOCK_SIZE(block);
        if (*ring == block) *ring = (*ring)->mNext;
        block->mNext->mPrevious = block->mPrevious;
        block->mNext->mPrevious->mNext = block->mNext;
        return previous;
    }
    return block;
}

/* Joins a free block with the one behind it, if that is free too. */
static inline void JoinNext(Block* block, Block** ring) {
    Block* next = AFTER(block, BLOCK_SIZE(block));
    u32 whole;
    if (next->mSize & kBlockUsed) return;

    whole = BLOCK_SIZE(block) + BLOCK_SIZE(next);
    block->mSize &= kBlockFlags;
    block->mSize |= whole & ~kBlockFlags;
    if (!(block->mSize & kBlockUsed)) LAST_WORD(block, whole) = whole;
    if (!(block->mSize & kBlockUsed)) {
        AFTER(block, whole)->mSize &= ~kPreviousUsed;
    } else {
        AFTER(block, whole)->mSize |= kPreviousUsed;
    }
    if (*ring == next) *ring = (*ring)->mNext;
    if (*ring == next) *ring = NULL;
    next->mNext->mPrevious = next->mPrevious;
    next->mPrevious->mNext = next->mNext;
}

/* Frees a block: it goes to the front of the ring, together with free neighbors. */
static inline void FreeBlock(Heap* heap, Block* block) {
    Block** ring;
    u32 size = BLOCK_SIZE(block);
    block->mSize &= ~kBlockUsed;
    AFTER(block, size)->mSize &= ~kPreviousUsed;
    LAST_WORD(block, size) = size;

    ring = &RING(heap);
    if (*ring) {
        block->mPrevious = (*ring)->mPrevious;
        block->mPrevious->mNext = block;
        block->mNext = *ring;
        (*ring)->mPrevious = block;
        *ring = block;
        *ring = JoinPrevious(*ring, ring);
        JoinNext(*ring, ring);
    } else {
        *ring = block;
        block->mPrevious = block;
        block->mNext = block;
    }
    if (heap->mLargest < BLOCK_SIZE(*ring)) heap->mLargest = BLOCK_SIZE(*ring);
}

/* One free block, over all of it. */
static void HeapPrepare(Heap* heap, u32 size) {
    Block* block;
    heap->mSize = size | 3;
    *(u32*)((char*)heap + size - 8) = heap->mSize;
    block = (Block*)(heap + 1);
    SetBlock(block, size - 0x18, heap, 0, 0);
    heap->mLargest = size - 0x18;
    RING(heap) = NULL;
    FreeBlock(heap, block);
}

/* Takes the first free block with enough room and gives back what it doesn't need of it. */
static Block* HeapTake(Heap* heap, u32 size) {
    Block* first = RING(heap);
    Block* block;
    u32 blockSize, largest;
    if (first == NULL) {
        heap->mLargest = 0;
        return NULL;
    }
    block = first;
    blockSize = BLOCK_SIZE(block);
    largest = blockSize;
    while (blockSize < size) {
        block = block->mNext;
        blockSize = BLOCK_SIZE(block);
        if (largest < blockSize) largest = blockSize;
        if (block == first) {
            heap->mLargest = largest;
            return NULL;
        }
    }
    if (blockSize - size >= kSmallestBlock) Divide(block, size);
    RING(heap) = block->mNext;
    Take(heap, block);
    return block;
}

static inline void LinkHeap(Pool* pool, Heap* heap) {
    if (pool->mHeaps != NULL) {
        heap->mPrevious = pool->mHeaps->mPrevious;
        heap->mPrevious->mNext = heap;
        heap->mNext = pool->mHeaps;
        pool->mHeaps->mPrevious = heap;
        pool->mHeaps = heap;
    } else {
        pool->mHeaps = heap;
        heap->mPrevious = heap;
        heap->mNext = heap;
    }
}

/* One more heap, with room for a block of this size. */
static Heap* PoolAddHeap(Pool* pool, u32 size) {
    Heap* heap;
    size = (size + 0x18 + 7) & ~7;
    if (size < kSmallestHeap) size = kSmallestHeap;
    heap = (Heap*)SystemAlloc(size);
    if (heap == NULL) return NULL;
    HeapPrepare(heap, size);
    LinkHeap(pool, heap);
    return heap;
}

static void* PoolAllocLarge(Pool* pool, u32 size) {
    Heap* heap;
    Block* block;
    size = (size + 8 + 7) & ~7;
    if (size < kSmallestBlock) size = kSmallestBlock;
    heap = pool->mHeaps != NULL ? pool->mHeaps : PoolAddHeap(pool, size);
    if (heap == NULL) return NULL;
    for (;;) {
        if (size <= heap->mLargest) {
            block = HeapTake(heap, size);
            if (block != NULL) {
                pool->mHeaps = heap;
                break;
            }
        }
        heap = heap->mNext;
        if (heap == pool->mHeaps) {
            heap = PoolAddHeap(pool, size);
            if (heap == NULL) return NULL;
            block = HeapTake(heap, size);
            break;
        }
    }
    return (char*)block + 8;
}

/* The same without a new heap. most: where it fails, about how much it could have given. */
static void* PoolAllocThere(Pool* pool, u32 size, u32* most) {
    Heap* heap;
    Block* block;
    size = (size + 8 + 7) & ~7;
    if (size < kSmallestBlock) size = kSmallestBlock;
    *most = 0;
    heap = pool->mHeaps;
    if (heap == NULL) return NULL;
    for (;;) {
        if (size <= heap->mLargest) {
            block = HeapTake(heap, size);
            if (block != NULL) {
                pool->mHeaps = heap;
                break;
            }
        }
        if (heap->mLargest > 8 && *most < heap->mLargest - 8) *most = heap->mLargest - 8;
        heap = heap->mNext;
        if (heap == pool->mHeaps) return NULL;
    }
    return (char*)block + 8;
}

static inline void UnlinkHeap(Pool* pool, Heap* heap) {
    Heap* next = heap->mNext;
    if (next == heap) next = NULL;
    if (pool->mHeaps == heap) pool->mHeaps = next;
    if (next != NULL) {
        next->mPrevious = heap->mPrevious;
        next->mPrevious->mNext = next;
    }
    heap->mNext = NULL;
    heap->mPrevious = NULL;
}

static inline s32 HeapIsEmpty(Heap* heap) {
    Block* first = (Block*)(heap + 1);
    return !(first->mSize & kBlockUsed) && BLOCK_SIZE(first) == BLOCK_SIZE(heap) - 0x18;
}

static void PoolFreeLarge(Pool* pool, void* memory) {
    Block* block = BLOCK_OF(memory);
    Heap* heap = HEAP_OF(block);
    FreeBlock(heap, block);
    if (HeapIsEmpty(heap)) {
        UnlinkHeap(pool, heap);
        SystemFree(heap);
    }
}

static inline u32 RoomAt(void* memory) {
    u32 owner = ((u32*)memory)[-1];
    return !(owner & 1) ? ((Chunk*)owner)->mCellSize : BLOCK_SIZE(BLOCK_OF(memory)) - 8;
}

/* Divides a new chunk into cells. */
static inline void PrepareChunk(Chunk* chunk, Chunk* previous, Chunk* next, u32 kind, Cell* cells, u32 room) {
    u32 step, count, i;
    char* at;
    chunk->mPrevious = previous;
    chunk->mNext = next;
    previous->mNext = chunk;
    next->mPrevious = chunk;
    chunk->mCellSize = sCellSizes[kind];
    step = sCellSizes[kind] + kCellHead;
    count = room / step;
    at = (char*)cells;
    for (i = 0; i < count - 1; i++) {
        char* next = at + step;
        ((Cell*)at)->mChunk = chunk;
        ((Cell*)at)->mNext = (Cell*)next;
        at = next;
    }
    ((Cell*)at)->mChunk = chunk;
    ((Cell*)at)->mNext = NULL;
    chunk->mFree = (Cell*)(chunk + 1);
    chunk->mUsed = 0;
}

static void* PoolAllocSmall(Pool* pool, u32 size) {
    u32 kind = 0;
    Cell* cell;
    ChunkRing* ring;
    while (size > sCellSizes[kind]) kind++;
    ring = &pool->mChunks[kind];
    if (ring->mFirst == NULL || ring->mFirst->mFree == NULL) {
        u32 most;
        Chunk* chunk;
        u32 count = kUsualChunk / (sCellSizes[kind] + kCellHead);
        u32 wanted, room;
        if (count > kCellsAtMost) count = kCellsAtMost;
        wanted = count;
        while (count >= kCellsAtLeast) {
            chunk = PoolAllocThere(pool, count * (sCellSizes[kind] + kCellHead) + sizeof(Chunk), &most);
            if (chunk != NULL) break;
            if (most > sizeof(Chunk)) {
                count = (most - sizeof(Chunk)) / (sCellSizes[kind] + kCellHead);
            } else {
                count = 0;
            }
        }
        if (chunk == NULL && count < wanted) {
            chunk = PoolAllocLarge(pool, wanted * (sCellSizes[kind] + kCellHead) + sizeof(Chunk));
            if (chunk == NULL) return NULL;
        }
        room = RoomAt(chunk);
        if (ring->mFirst == NULL) {
            ring->mFirst = chunk;
            ring->mLast = chunk;
        }
        PrepareChunk(chunk, ring->mLast, ring->mFirst, kind, (Cell*)(chunk + 1), room - sizeof(Chunk));
        ring->mFirst = chunk;
    }
    cell = ring->mFirst->mFree;
    ring->mFirst->mFree = cell->mNext;
    ring->mFirst->mUsed++;
    if (ring->mFirst->mFree == NULL) {
        ring->mFirst = ring->mFirst->mNext;
        ring->mLast = ring->mLast->mNext;
    }
    return &cell->mNext;
}

static void PoolFreeSmall(Pool* pool, void* memory, u32 size) {
    u32 kind = 0;
    Cell* cell;
    Chunk* chunk;
    ChunkRing* ring;
    while (size > sCellSizes[kind]) kind++;
    ring = &pool->mChunks[kind];
    cell = (Cell*)((char*)memory - kCellHead);
    chunk = cell->mChunk;
    if (chunk->mFree == NULL && ring->mFirst != chunk) {
        if (ring->mLast == chunk) {
            ring->mFirst = ring->mFirst->mPrevious;
            ring->mLast = ring->mLast->mPrevious;
        } else {
            chunk->mPrevious->mNext = chunk->mNext;
            chunk->mNext->mPrevious = chunk->mPrevious;
            chunk->mNext = ring->mFirst;
            chunk->mPrevious = chunk->mNext->mPrevious;
            chunk->mPrevious->mNext = chunk;
            chunk->mNext->mPrevious = chunk;
            ring->mFirst = chunk;
        }
    }
    cell->mNext = chunk->mFree;
    chunk->mFree = cell;
    if (--chunk->mUsed == 0) {
        if (ring->mFirst == chunk) ring->mFirst = chunk->mNext;
        if (ring->mLast == chunk) ring->mLast = chunk->mPrevious;
        chunk->mPrevious->mNext = chunk->mNext;
        chunk->mNext->mPrevious = chunk->mPrevious;
        if (ring->mFirst == chunk) ring->mFirst = NULL;
        if (ring->mLast == chunk) ring->mLast = NULL;
        PoolFreeLarge(pool, chunk);
    }
}

static void* PoolAlloc(Pool* pool, u32 size) {
    if (size == 0) return NULL;
    if (size > 0xFFFFFFCF) return NULL;
    if (size <= kLargestCell) return PoolAllocSmall(pool, size);
    return PoolAllocLarge(pool, size);
}

static void PoolFree(Pool* pool, void* memory) {
    u32 size;
    if (memory == NULL) return;
    size = RoomAt(memory);
    if (size <= kLargestCell) {
        PoolFreeSmall(pool, memory, size);
    } else {
        PoolFreeLarge(pool, memory);
    }
}

static inline Pool* ThePool(void) {
    if (!sPoolReady) {
        memset(&sPool, 0, sizeof(Pool));
        sPoolReady = 1;
    }
    return &sPool;
}

void* malloc(u32 size) {
    void* memory;
    LibraryLock(kLockMemory);
    memory = PoolAlloc(ThePool(), size);
    LibraryUnlock(kLockMemory);
    return memory;
}

void free(void* memory) {
    LibraryLock(kLockMemory);
    PoolFree(ThePool(), memory);
    LibraryUnlock(kLockMemory);
}
