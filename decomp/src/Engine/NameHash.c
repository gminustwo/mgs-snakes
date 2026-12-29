#include "Engine/NameHash.h"

s32 NameHash(const char* name) {
    u8* at = (u8*)name;
    u32 hash = 0;
    u8 c;

    while (c = *at++, c != 0) {
        hash = hash << 5 | hash >> 19;
        hash += c;
        hash &= 0xFFFFFF;
    }
    if (hash == 0) {
        hash = 1;
    }
    return hash;
}
