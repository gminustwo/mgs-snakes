#include "Runtime/String.h"

/* Copies a block that may overlap itself */
void* memmove(void* to, const void* from, u32 size) {
    s32 backward = (u32)from < (u32)to;
    if (size >= 32) {
        if (((u32)to ^ (u32)from) & 3) {
            if (!backward) {
                MemoryCopyForward(to, from, size);
            } else {
                MemoryCopyBackward(to, from, size);
            }
        } else {
            if (!backward) {
                MemoryCopyWordsForward(to, from, size);
            } else {
                MemoryCopyWordsBackward(to, from, size);
            }
        }
        return to;
    }
    if (!backward) {
        const u8* in = (const u8*)from - 1;
        u8* out = (u8*)to - 1;
        for (size++; --size;) *++out = *++in;
    } else {
        const u8* in = (const u8*)from + size;
        u8* out = (u8*)to + size;
        for (size++; --size;) *--out = *--in;
    }
    return to;
}

void* memchr(const void* data, s32 value, u32 size) {
    u32 wanted = (u8)value;
    const u8* at = (const u8*)data - 1;
    for (size++; --size;) {
        if (*++at == wanted) return (void*)at;
    }
    return NULL;
}

void* memrchr(const void* data, s32 value, u32 size) {
    u32 wanted = (u8)value;
    const u8* at = (const u8*)data + size;
    for (size++; --size;) {
        if (*--at == wanted) return (void*)at;
    }
    return NULL;
}

s32 memcmp(const void* a, const void* b, u32 size) {
    const u8* one = (const u8*)a - 1;
    const u8* two = (const u8*)b - 1;
    for (size++; --size;) {
        if (*++one != *++two) return *one < *two ? -1 : 1;
    }
    return 0;
}
