#include "Runtime/Trk.h"

void TrkFillBytes(void* at, s32 value, u32 size) {
    u8* to = (u8*)at - 1;
    u32 all = (u8)value;
    u32* words;
    u32 count;
    if (size >= 32) {
        count = ~(u32)to & 3;
        if (count) {
            size -= count;
            do *++to = all; while (--count);
        }
        if (all) all |= all << 24 | all << 16 | all << 8;
        words = (u32*)(to - 3);
        count = size >> 5;
        if (count) {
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
        count = size >> 2 & 7;
        if (count) {
            do *++words = all; while (--count);
        }
        to = (u8*)words + 3;
        size &= 3;
    }
    if (size) {
        do *++to = all; while (--size);
    }
}
