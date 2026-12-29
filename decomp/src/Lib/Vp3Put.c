#include "Lib/Vp3.h"

/* A block of 8 x 8 pixels. The original is written in assembly, four pixels to a word. */

/* The modes with a vector. That the table belongs to this file is a guess: it lies between those of Vp3Map.c and Vp3Codes.c. */
s32 kVp3HasVector[8] = {0, 0, 1, 1, 1, 0, 1, 1};    /* 7F4950E8 */

/* Into 0 to 255; what lies above 0x7FFF, which no picture has, becomes 254. */
#define CLAMP(value) ((value) & 0xFF00 ? (((value) >> 15) ^ 0xFF) & 0xFF : (value))

void Vp3PutWhole(Vp3* self, u8* to, s16* from, u32 pitch) {
    s32 x, y, value;

    for (y = 0; y < 8; y++) {
        for (x = 0; x < 8; x++) {
            value = from[x] + 128;
            to[x] = CLAMP(value);
        }
        from += 8;
        to += pitch;
    }
}

void Vp3PutChange(Vp3* self, u8* to, u8* old, s16* change, u32 pitch) {
    s32 x, y, value;

    for (y = 0; y < 8; y++) {
        for (x = 0; x < 8; x++) {
            value = change[x] + old[x];
            to[x] = CLAMP(value);
        }
        change += 8;
        old += pitch;
        to += pitch;
    }
}

void Vp3PutBetween(Vp3* self, u8* to, u8* old, u8* old2, s16* change, u32 pitch) {
    s32 x, y, value;

    for (y = 0; y < 8; y++) {
        for (x = 0; x < 8; x++) {
            value = change[x] + ((old[x] + old2[x]) >> 1);
            to[x] = CLAMP(value);
        }
        change += 8;
        old += pitch;
        old2 += pitch;
        to += pitch;
    }
}
