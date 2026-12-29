#ifndef ENGINE_POOL_H
#define ENGINE_POOL_H

#include "types.h"

/* A piece of memory shared out without headers: whoever takes a block has to remember its size. Free blocks are on a list, the one with
 * the highest address first. */

typedef struct PoolBlock {
    struct PoolBlock* mNext;                /* 0x0 */
    s32 mSize;                              /* 0x4 */
} PoolBlock;

typedef struct Pool {
    const char* mName;                      /* 0x00 */
    void* mStart;                           /* 0x04 */
    void* mEnd;                             /* 0x08 */
    void* x0c_;                             /* 0x0C  the start; not used again */
    s32 mUnit;                              /* 0x10  sizes are rounded up to it */
    PoolBlock mFree;                        /* 0x14  the first one is mFree.mNext */
} Pool;
CHECK_SIZEOF(Pool, 0x1C);

void PoolInit(Pool* pool, const char* name, void* start, void* end, s32 unit);  /* 7F3C8A38 */
void* PoolAlloc(Pool* pool, s32 size);                                          /* 7F3C8A74  NULL: no room */
void PoolFree(Pool* pool, void* p, s32 size);                                   /* 7F3C8B04 */

#endif
