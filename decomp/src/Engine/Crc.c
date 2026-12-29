#include "Engine/Crc.h"

/* A 16-bit checksum, for the pictures the renderer keeps. */

s32 CrcByte(s32 crc, s32 byte, s32 polynomial) {
    s32 i, differs;

    byte <<= 8;
    for (i = 0; i < 8; i++) {
        differs = crc ^ byte;
        crc <<= 1;
        if (differs & 0x8000) {
            crc ^= polynomial;
        }
        byte <<= 1;
    }
    return crc;
}

s32 Crc(const u8* data, u32 size) {
    s32 crc = 0;

    while (size != 0) {
        crc = CrcByte(crc, *data, 0xA001);
        data++;
        size--;
    }
    return crc;
}
