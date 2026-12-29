#include "Runtime/String.h"

/* One character as UTF-8: 1 to 3 bytes. Returns how many. */
static inline s32 Encode(char* out, u16 c) {
    u8 marks[4] = {0x00, 0x00, 0xC0, 0xE0};             /* what the first byte begins with, by the number */
    s32 count;
    char* at;
    count = c < 0x80 ? 1 : c < 0x800 ? 2 : 3;
    at = out + count;
    switch (count) {
    case 3:
        *--at = (c & 0x3F) | 0x80;
        c >>= 6;
    case 2:
        *--at = (c & 0x3F) | 0x80;
        c >>= 6;
    case 1:
        *--at = c | marks[count];
    }
    return count;
}

u32 wcstombs(char* out, const u16* text, u32 size) {
    u32 length = 0;
    const u16* at;
    char bytes[3];
    s32 count;
    if (out == NULL || text == NULL) return 0;
    at = text;
    while (length <= size) {
        if (*at == 0) {
            out[length] = '\0';
            break;
        }
        count = Encode(bytes, *at++);
        if (length + count > size) break;
        strncpy(out + length, bytes, count);
        length += count;
    }
    return length;
}
