#include "Sdk/OS.h"

/* A block of a heap, free or not, with its header in front. */
typedef struct HeapCell {
    struct HeapCell* mPrev;
    struct HeapCell* mNext;
    s32 mSize;                      /* with the header */
} HeapCell;

typedef struct HeapDescriptor {
    s32 mSize;                      /* -1 while the heap doesn't exist */
    HeapCell* mFree;                /* sorted by address */
    HeapCell* mUsed;
} HeapDescriptor;
CHECK_SIZEOF(HeapDescriptor, 0xC);

enum { kCellHeader = 32 };

static HeapDescriptor* sHeaps;
static s32 sHeapCount;
static void* sArenaStart;
static void* sArenaEnd;
volatile s32 gOSCurrentHeap = -1;

#define ALIGN_UP(x) (((x) + 31) & ~31)
#define ALIGN_DOWN(x) ((x) & ~31)
#define IS_ALIGNED(x) (((x) & 31) == 0)

static inline HeapCell* CellPush(HeapCell* list, HeapCell* cell) {
    cell->mNext = list;
    cell->mPrev = NULL;
    if (list != NULL) list->mPrev = cell;
    return cell;
}

static inline HeapCell* CellRemove(HeapCell* list, HeapCell* cell) {
    if (cell->mNext != NULL) cell->mNext->mPrev = cell->mPrev;
    if (cell->mPrev == NULL) return cell->mNext;
    cell->mPrev->mNext = cell->mNext;
    return list;
}

/* Joins it with the free blocks right before and behind it. */
static HeapCell* CellInsert(HeapCell* list, HeapCell* cell) {
    HeapCell* prev;
    HeapCell* next;
    for (next = list, prev = NULL; next != NULL; prev = next, next = next->mNext) {
        if (cell <= next) break;
    }
    cell->mNext = next;
    cell->mPrev = prev;
    if (next != NULL) {
        next->mPrev = cell;
        if ((u8*)cell + cell->mSize == (u8*)next) {
            cell->mSize += next->mSize;
            next = next->mNext;
            cell->mNext = next;
            if (next != NULL) next->mPrev = cell;
        }
    }
    if (prev != NULL) {
        prev->mNext = cell;
        if ((u8*)prev + prev->mSize == (u8*)cell) {
            prev->mSize += cell->mSize;
            prev->mNext = next;
            if (next != NULL) next->mPrev = prev;
        }
        return list;
    }
    return cell;
}

void* OSAllocFromHeap(s32 heap, u32 size) {
    HeapDescriptor* descriptor = &sHeaps[heap];
    s32 needed = ALIGN_UP(size + kCellHeader);
    HeapCell* cell;
    HeapCell* left;
    u32 rest;

    for (cell = descriptor->mFree; cell != NULL; cell = cell->mNext) {
        if (needed <= cell->mSize) break;
    }
    if (cell == NULL) return NULL;

    rest = cell->mSize - needed;
    if (rest < 64) {
        descriptor->mFree = CellRemove(descriptor->mFree, cell);
    } else {
        cell->mSize = needed;
        left = (HeapCell*)((u8*)cell + needed);
        left->mSize = rest;
        left->mPrev = cell->mPrev;
        left->mNext = cell->mNext;
        if (left->mNext != NULL) left->mNext->mPrev = left;
        if (left->mPrev != NULL) {
            left->mPrev->mNext = left;
        } else {
            descriptor->mFree = left;
        }
    }
    descriptor->mUsed = CellPush(descriptor->mUsed, cell);
    return (u8*)cell + kCellHeader;
}

void OSFreeToHeap(s32 heap, void* memory) {
    HeapCell* cell = (HeapCell*)((u8*)memory - kCellHeader);
    HeapDescriptor* descriptor = &sHeaps[heap];
    descriptor->mUsed = CellRemove(descriptor->mUsed, cell);
    descriptor->mFree = CellInsert(descriptor->mFree, cell);
}

s32 OSSetCurrentHeap(s32 heap) {
    s32 old = gOSCurrentHeap;
    gOSCurrentHeap = heap;
    return old;
}

void* OSInitAlloc(void* lo, void* hi, s32 heaps) {
    u32 size = heaps * sizeof(HeapDescriptor);
    s32 i;
    sHeaps = lo;
    sHeapCount = heaps;
    for (i = 0; i < sHeapCount; i++) {
        HeapDescriptor* descriptor = &sHeaps[i];
        descriptor->mSize = -1;
        descriptor->mFree = descriptor->mUsed = NULL;
    }
    gOSCurrentHeap = -1;
    lo = (u8*)sHeaps + size;
    lo = (void*)ALIGN_UP((u32)lo);
    sArenaStart = lo;
    sArenaEnd = (void*)ALIGN_DOWN((u32)hi);
    return lo;
}

s32 OSCreateHeap(void* lo, void* hi) {
    HeapCell* cell = (HeapCell*)ALIGN_UP((u32)lo);
    s32 i;
    hi = (void*)ALIGN_DOWN((u32)hi);
    for (i = 0; i < sHeapCount; i++) {
        HeapDescriptor* descriptor = &sHeaps[i];
        if (descriptor->mSize < 0) {
            descriptor->mSize = (u8*)hi - (u8*)cell;
            cell->mPrev = NULL;
            cell->mNext = NULL;
            cell->mSize = descriptor->mSize;
            descriptor->mFree = cell;
            descriptor->mUsed = NULL;
            return i;
        }
    }
    return -1;
}

#define CHECK_HEAP(condition, text, line)                       \
    if (!(condition)) {                                         \
        OSReport("OSCheckHeap: Failed " text " in %d", line);   \
        return -1;                                              \
    }

#define CHECK_CELL(line)                                                                                                       \
    CHECK_HEAP(sArenaStart <= (void*)cell && (void*)cell < sArenaEnd, "InRange(cell, ArenaStart, ArenaEnd)", line)             \
    CHECK_HEAP(IS_ALIGNED((u32)cell), "OFFSET(cell, ALIGNMENT) == 0", line + 1)                                                \
    CHECK_HEAP(cell->mNext == NULL || cell->mNext->mPrev == cell, "cell->next == NULL || cell->next->prev == cell", line + 2)  \
    CHECK_HEAP(64 <= cell->mSize, "MINOBJSIZE <= cell->size", line + 3)                                                        \
    CHECK_HEAP(IS_ALIGNED(cell->mSize), "OFFSET(cell->size, ALIGNMENT) == 0", line + 4)

/* The bytes that are free, or -1. The game has only its texts: nobody calls it and the linker left it out. The line numbers are
   Red Two's. */
s32 OSCheckHeap(s32 heap) {
    HeapDescriptor* descriptor;
    HeapCell* cell;
    s32 total = 0;
    s32 free = 0;
    CHECK_HEAP(sHeaps, "HeapArray", 0x37D)
    CHECK_HEAP(0 <= heap && heap < sHeapCount, "0 <= heap && heap < NumHeaps", 0x37E)
    descriptor = &sHeaps[heap];
    CHECK_HEAP(0 <= descriptor->mSize, "0 <= hd->size", 0x381)

    CHECK_HEAP(descriptor->mUsed == NULL || descriptor->mUsed->mPrev == NULL, "hd->allocated == NULL || hd->allocated->prev == NULL", 0x383)
    for (cell = descriptor->mUsed; cell != NULL; cell = cell->mNext) {
        CHECK_CELL(0x386)
        total += cell->mSize;
        CHECK_HEAP(0 < total && total <= descriptor->mSize, "0 < total && total <= hd->size", 0x38D)
    }

    CHECK_HEAP(descriptor->mFree == NULL || descriptor->mFree->mPrev == NULL, "hd->free == NULL || hd->free->prev == NULL", 0x395)
    for (cell = descriptor->mFree; cell != NULL; cell = cell->mNext) {
        CHECK_CELL(0x398)
        CHECK_HEAP(cell->mNext == NULL || (char*)cell + cell->mSize < (char*)cell->mNext,
                   "cell->next == NULL || (char*) cell + cell->size < (char*) cell->next", 0x39D)
        total += cell->mSize;
        free += cell->mSize - kCellHeader;
        CHECK_HEAP(0 < total && total <= descriptor->mSize, "0 < total && total <= hd->size", 0x3A1)
    }
    CHECK_HEAP(total == descriptor->mSize, "total == hd->size", 0x3A8)
    return free;
}

void OSDumpHeap(s32 heap) {
    HeapDescriptor* descriptor;
    HeapCell* cell;
    OSReport("\nOSDumpHeap(%d):\n", heap);
    descriptor = &sHeaps[heap];
    if (descriptor->mSize < 0) {
        OSReport("--------Inactive\n");
        return;
    }
    OSReport("addr\tsize\t\tend\tprev\tnext\n");
    OSReport("--------Allocated\n");
    for (cell = descriptor->mUsed; cell != NULL; cell = cell->mNext) {
        OSReport("%x\t%d\t%x\t%x\t%x\n", cell, cell->mSize, (u8*)cell + cell->mSize, cell->mPrev, cell->mNext);
    }
    OSReport("--------Free\n");
    for (cell = descriptor->mFree; cell != NULL; cell = cell->mNext) {
        OSReport("%x\t%d\t%x\t%x\t%x\n", cell, cell->mSize, (u8*)cell + cell->mSize, cell->mPrev, cell->mNext);
    }
}
