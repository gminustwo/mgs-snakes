#ifndef SDK_NAMECACHE_H
#define SDK_NAMECACHE_H

#include "types.h"

/* What was loaded under which name, so that it isn't loaded twice. (The names are ours.) */

typedef struct ListLinks {
    void* mNext;
    void* mPrev;
} ListLinks;

/* A list of anything that has ListLinks somewhere in it. */
typedef struct List {
    u32 mOffset;                    /* 0x0  of the links */
    void* mLast;
    void* mFirst;
} List;

typedef struct NameCacheEntry {
    struct NameCacheEntry* mNext;   /* 0x00 */
    struct NameCacheEntry* mPrev;
    void (*mFree)(void** data);     /* 0x08 */
    char* mName;                    /* 0x0C */
    void* mData;                    /* 0x10 */
    u16 mUses;                      /* 0x14 */
} NameCacheEntry;
CHECK_SIZEOF(NameCacheEntry, 0x18);

typedef struct NameCache {
    u32 x00_;
    List mEntries;                  /* 0x04 */
} NameCache;
CHECK_SIZEOF(NameCache, 0x10);
extern NameCache gTplFiles;         /* 8020BB48 */

NameCacheEntry* NameCacheAdd(NameCache* cache, const char* name, void* data, void (*free)(void** data));     /* 80047BF8  NULL: no memory */
void* NameCacheGet(NameCache* cache, const char* name);                 /* 80047D30  its data, and counts one more use; or NULL */
void ListInsert(List* list, void* after, void* object);                 /* 80047E24  NULL: in front */

/* names */
void NameCopy(char* to, const char* from);                              /* 80047EB8  without the zero at the end */
s8 NameCompare(const char* a, const char* b);                           /* 80047ED4  0: the same as far as the shorter one goes */
u32 NameLength(const char* name);                                       /* 80047F24 */

#endif
