#include "Runtime/String.h"

static void Fill(void* at, s32 value, u32 size);

void* memset(void* at, s32 value, u32 size) {
    Fill(at, value, size);
    return at;
}

/* Bytes up to an address that divides by 4, then 32 bytes at a time, then 4, then bytes again. */
static void Fill(void* at, s32 value, u32 size) {
    u8* to = (u8*)at - 1;
    u32 all = (u8)value;
    u32 count;
    u32* words;

    if (size >= 32) {
        count = ~(u32)to & 3;
        if (count) {
            size -= count;
            do *++to = all; while (--count);
        }
        if (all) all |= all << 24 | all << 16 | all << 8;
        words = (u32*)(to - 3);
        if ((count = size >> 5) != 0) {
            do {
                words[1] = all;
                words[2] = all;
                words[3] = all;
                words[4] = all;
                words[5] = all;
                words[6] = all;
                words[7] = all;
                *(words += 8) = all;
            } while (--count);
        }
        if ((count = size >> 2 & 7) != 0) {
            do *++words = all; while (--count);
        }
        to = (u8*)words + 3;
        size &= 3;
    }
    if (size) {
        do *++to = all; while (--size);
    }
}

/* The two may overlap. */
void* memcpy(void* to, const void* from, u32 size) {
    const u8* in;
    u8* out;

    if (from >= to) {
        in = (const u8*)from - 1;
        out = (u8*)to - 1;
        for (size++; --size;) *++out = *++in;
    } else {
        in = (const u8*)from + size;
        out = (u8*)to + size;
        for (size++; --size;) *--out = *--in;
    }
    return to;
}
