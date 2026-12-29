#include "Engine/ByteOrder.h"

/* Turns numbers of files from the other kind of machine around, in place. */

static const union { u16 mWord; u8 mBytes[2]; } sHere = {1};    /* its first byte: 0 on a machine that stores the high byte first */
static union { u16 mWord; u8 mBytes[2]; } sFile = {1};          /* the same for the files being read */

s32 ByteOrderFix(void* p, s32 size) {
    u8* first = p;
    u8* last;
    u8 byte;

    if (sHere.mBytes[0] != sFile.mBytes[0]) {
        last = first + size - 1;
        while (first < last) {
            byte = *first;
            *first++ = *last;
            *last-- = byte;
        }
    }
    return size;
}

s32 ByteOrderFix4(void* p) {
    return ByteOrderFix(p, 4);
}

s32 ByteOrderSet(s32 order) {
    u8 before = sFile.mBytes[0];

    sFile.mBytes[0] = order;
    return before;
}

s32 ByteOrderFixS16(void* p) {
    return ByteOrderFix(p, 2);
}

s32 ByteOrderFixS32(void* p) {
    return ByteOrderFix(p, 4);
}
