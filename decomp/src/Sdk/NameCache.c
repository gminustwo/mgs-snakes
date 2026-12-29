#include "Sdk/NameCache.h"

#include "Sdk/OS.h"

NameCache gTplFiles;

static u8 EntryCreate(NameCacheEntry** entry, const char* name);
static void EntryFree(NameCacheEntry** entry);

NameCacheEntry* NameCacheAdd(NameCache* cache, const char* name, void* data, void (*free)(void** data)) {
    NameCacheEntry* entry = NULL;
    if (!EntryCreate(&entry, name)) return NULL;
    NameCopy(entry->mName, name);
    entry->mData = data;
    entry->mFree = free;
    entry->mUses = 0;
    ListInsert(&cache->mEntries, NULL, entry);
    return entry;
}

static u8 EntryCreate(NameCacheEntry** entry, const char* name) {
    if (*entry != NULL) EntryFree(entry);
    *entry = OSAllocFromHeap(gOSCurrentHeap, sizeof(NameCacheEntry));
    if (*entry == NULL) return 0;
    (*entry)->mName = OSAllocFromHeap(gOSCurrentHeap, NameLength(name) + 1);
    if ((*entry)->mName == NULL) return 0;
    return 1;
}

static inline NameCacheEntry* Find(NameCache* cache, const char* name) {
    NameCacheEntry* entry = cache->mEntries.mLast;
    if (name != NULL) {
        while (entry != NULL) {
            if (NameCompare(name, entry->mName) == 0) return entry;
            entry = entry->mPrev;
        }
    }
    return NULL;
}

void* NameCacheGet(NameCache* cache, const char* name) {
    NameCacheEntry* entry = Find(cache, name);
    if (entry != NULL) {
        entry->mUses++;
        return entry->mData;
    }
    return NULL;
}

static void EntryFree(NameCacheEntry** entry) {
    if (*entry != NULL) {
        if ((*entry)->mFree != NULL) (*entry)->mFree(&(*entry)->mData);
        OSFreeToHeap(gOSCurrentHeap, (*entry)->mName);
        OSFreeToHeap(gOSCurrentHeap, *entry);
        *entry = NULL;
    }
}

#define LinksOf(object) ((ListLinks*)((u8*)(object) + list->mOffset))

void ListInsert(List* list, void* after, void* object) {
    ListLinks* links = LinksOf(object);
    ListLinks* before;
    ListLinks* behind;
    if (list->mLast != NULL) {
        if (after == NULL) {
            LinksOf(list->mFirst)->mPrev = object;
            links->mNext = list->mFirst;
            links->mPrev = NULL;
            list->mFirst = object;
        } else {
            before = LinksOf(after);
            if (after == list->mLast) {
                list->mLast = object;
                links->mPrev = after;
                before->mNext = object;
            } else {
                behind = LinksOf(before->mNext);
                links->mPrev = after;
                links->mNext = before->mNext;
                before->mNext = object;
                behind->mPrev = object;
            }
        }
    } else {
        list->mFirst = object;
        list->mLast = object;
        links->mNext = NULL;
        links->mPrev = NULL;
    }
}

void NameCopy(char* to, const char* from) {
    do {
        *to++ = *from++;
    } while (*from != 0);
}

s8 NameCompare(const char* a, const char* b) {
    do {
        if ((s8)*a < (s8)*b) return 1;
        if ((s8)*a > (s8)*b) return -1;
        a++;
        b++;
    } while (*a != 0 && *b != 0);
    return 0;
}

u32 NameLength(const char* name) {
    u32 length = 0;
    if (name == NULL) return 0;
    while (*name != 0) {
        name++;
        length++;
    }
    return length;
}
