#include "Game/PlayCode.h"
#include "Engine/Math.h"

static u32 sKey;

/* Where each bit goes: the first 122 change places among themselves, and so do the first 197. */
static const u8 kPlaces[] = {
    0x00, 0x01, 0x6A, 0x3F, 0x59, 0x76, 0x20, 0x45, 0x19, 0x6D, 0x42, 0x40, 0x50, 0x3E, 0x6E, 0x24,
    0x72, 0x35, 0x28, 0x27, 0x1F, 0x2A, 0x10, 0x1B, 0x12, 0x1A, 0x78, 0x48, 0x6C, 0x33, 0x06, 0x54,
    0x4F, 0x41, 0x3C, 0x2F, 0x58, 0x4D, 0x0E, 0x29, 0x74, 0x49, 0x79, 0x61, 0x18, 0x44, 0x14, 0x52,
    0x5D, 0x69, 0x3A, 0x2D, 0x38, 0x71, 0x32, 0x15, 0x39, 0x03, 0x31, 0x5B, 0x4E, 0x65, 0x5F, 0x47,
    0x66, 0x75, 0x4C, 0x3B, 0x4A, 0x0F, 0x60, 0x0A, 0x04, 0x17, 0x3D, 0x68, 0x13, 0x73, 0x1D, 0x23,
    0x57, 0x6B, 0x51, 0x63, 0x64, 0x77, 0x62, 0x5A, 0x09, 0x0D, 0x07, 0x2E, 0x0C, 0x34, 0x0B, 0x46,
    0x67, 0x11, 0x16, 0x36, 0x6F, 0x56, 0x26, 0x55, 0x2C, 0x5E, 0x25, 0x05, 0x1E, 0x43, 0x70, 0x22,
    0x08, 0x21, 0x2B, 0x37, 0x1C, 0x30, 0x4B, 0x02, 0x5C, 0x53, 0xB0, 0xBC, 0xAC, 0x94, 0xA7, 0xBA,
    0xC3, 0xA4, 0xB3, 0x83, 0x9B, 0x84, 0x88, 0xC1, 0x89, 0xB2, 0x9C, 0x8B, 0xA8, 0x8E, 0xAD, 0xBB,
    0x90, 0xBD, 0xBF, 0x92, 0xB7, 0x93, 0x95, 0x97, 0x99, 0xAB, 0x9D, 0x7A, 0x9F, 0x81, 0xA0, 0xC0,
    0xA1, 0x85, 0x7B, 0xA2, 0xA3, 0xA5, 0x7F, 0xA6, 0xB8, 0x8F, 0x91, 0x96, 0x7E, 0xAA, 0xAE, 0x98,
    0xB1, 0xC2, 0xA9, 0xB4, 0xC4, 0xB5, 0x87, 0xB6, 0xB9, 0x9A, 0x8A, 0x8C, 0x7D, 0x86, 0x82, 0xBE,
    0x8D, 0x7C, 0x9E, 0x80, 0xAF
};

static s32 Checksum(const s8* bytes, s32 bits) {
    s32 i;
    u32 sum = 0;

    while (bits > 0) {
        sum ^= *bytes++;
        for (i = bits < 8 ? bits : 8; i > 0; i--) {
            if (sum & 1) {
                sum = sum >> 1 ^ 0x74;
            } else {
                sum = sum >> 1;
            }
        }
        bits -= 8;
    }
    return sum & 0x7F;
}

static void CopyBit(u32* to, const u32* from, s32 bit, s32 toBit) {
    to[toBit >> 5] |= (from[bit >> 5] >> (bit & 31) & 1) << (toBit & 31);
}

static u32 NextKey(void) {
    return sKey = sKey * 0x7D2B89DD + 0xCF9;
}

/* data: so many bits have a checksum of 7 bits, bits: all that change places. */
static void Scramble(u32* words, s32 data, s32 bits, s32 count, s32 bytes, s32 sumWord, s32 sumShift, s32 keyWord, s32 keyShift) {
    u32 moved[7];
    u8 text[28];
    s32 i;
    s32 sum;
    s32 key;

    words[sumWord] &= ~(-1 << sumShift);
    for (i = 0; i < bytes; i++) {
        text[i] = words[(u32)i / 4] >> (u32)i % 4 * 8;
    }
    sum = Checksum((s8*)text, data);
    for (i = 0; i < bytes; i++) {
        s32 shift, word;

        word = (u32)i / 4;
        shift = (u32)i % 4 * 8;
        words[word] &= ~(0xFF << shift);
        words[word] |= text[i] << shift;
    }
    words[sumWord] &= ~(0x7F << sumShift);
    words[sumWord] |= sum << sumShift;
    key = Random() >> 16 & 0x1F;
    sKey = (1 << key) - 1;
    for (i = 0; i < count; i++) {
        words[i] ^= NextKey();
    }
    words[keyWord] &= ~(0x1F << keyShift);
    words[keyWord] |= key << keyShift;
    for (i = 0; i < count; i++) {
        moved[i] = 0;
    }
    for (i = 0; i < bits; i++) {
        CopyBit(moved, words, i, kPlaces[i]);
    }
    for (i = 0; i < count; i++) {
        words[i] = moved[i];
    }
}

void PlayCodeScramble4(u32* words) {
    Scramble(words, 110, 122, 4, 16, 3, 14, 3, 21);
    words[0] ^= 0x8634F7AD;
    words[1] ^= 0x19E5CB02;
    words[2] ^= 0x7ED10F24;
    words[3] ^= 0x9A36B8C5;
    words[3] &= 0x3FFFFFF;
}

void PlayCodeScramble7(u32* words) {
    Scramble(words, 185, 197, 7, 25, 5, 25, 6, 0);
    words[0] ^= 0xB8C59A36;
    words[1] ^= 0x0F247ED1;
    words[2] ^= 0xCB0219E5;
    words[3] ^= 0xF7AD8634;
    words[4] ^= 0x2A2E7693;
    words[5] ^= 0xE13A2A31;
    words[6] ^= 0xB3613CB0;
    words[6] &= 0x1F;
}

void PlayCodeToText(const u32* words, char* text, s32 halves, s32 letters) {
    u16 number[16];
    s32 k, n, i;
    u32 rest;

    for (i = 0; i < halves; i++) {
        s32 word = i >> 1;

        if (i & 1) {
            number[i] = words[word] >> 16;
        } else {
            number[i] = words[word];
        }
    }
    for (n = 0; n < letters; n++) {
        rest = 0;
        for (k = halves - 1; k >= 0; k--) {
            rest = rest << 16 | number[k];
            number[k] = rest / 26;
            rest = rest % 26;
        }
        text[n] = rest + 'A';
    }
}

/* So that no words come about. */
void PlayCodeNoVowels(u8* text, s32 letters) {
    s32 i;

    for (i = 0; i < letters; i++) {
        switch (text[i]) {
        case 'A':
            text[i] = '8';
            break;
        case 'E':
            text[i] = '7';
            break;
        case 'I':
            text[i] = '5';
            break;
        case 'O':
            text[i] = '3';
            break;
        case 'U':
            text[i] = '2';
            break;
        case 'Y':
            text[i] = '9';
            break;
        }
    }
}
