#include "Runtime/String.h"

/* Four bytes at a time: one of them is 0 (or above 0x80) if (word + kLess) & kTop isn't 0. */
#define kLess 0xFEFEFEFF
#define kTop 0x80808080

u32 strlen(const char* text) {
    u32 length = 0xFFFFFFFF;
    const u8* at = (const u8*)text - 1;
    do length++; while (*++at);
    return length;
}

char* strcpy(char* to, const char* from) {
    u8* out = (u8*)to;
    const u8* in = (const u8*)from;
    u32 word;
    u32 odd;
    if (((u32)out & 3) != (odd = (u32)in & 3)) goto bytes;
    if (odd) {
        if (!(*out = *in)) return to;
        for (odd = 3 - odd; odd; odd--) {
            if (!(*++out = *++in)) return to;
        }
        out++;
        in++;
    }
    word = *(const u32*)in;
    if (!((word + kLess) & kTop)) {
        out -= 4;
        do {
            *(u32*)(out += 4) = word;
            word = *(const u32*)(in += 4);
        } while (!((word + kLess) & kTop));
        out += 4;
    }
bytes:
    if (!(*out = *in)) return to;
    while ((*++out = *++in) != 0) {}
    return to;
}

char* strncpy(char* to, const char* from, u32 size) {
    const u8* in = (const u8*)from - 1;
    u8* out = (u8*)to - 1;
    size++;
    while (--size) {
        if (!(*++out = *++in)) {
            while (--size) *++out = 0;
            break;
        }
    }
    return to;
}

char* strcat(char* to, const char* from) {
    const u8* in = (const u8*)from - 1;
    u8* out = (u8*)to - 1;
    while (*++out) {}
    out--;
    while ((*++out = *++in) != 0) {}
    return to;
}

s32 strcmp(const char* a, const char* b) {
    const u8* left;
    const u8* right;
    u32 x;
    u32 y;
    u32 odd;
    s32 way;
    left = (const u8*)a;
    right = (const u8*)b;
    x = *left;
    y = *right;
    if ((way = x - y) != 0) return way;
    if ((odd = (u32)left & 3) != ((u32)right & 3)) goto bytes;
    if (odd) {
        if (!x) return 0;
        for (odd = 3 - odd; odd; odd--) {
            x = *++left;
            y = *++right;
            if ((way = x - y) != 0) return way;
            if (!x) return 0;
        }
        left++;
        right++;
    }
    x = *(const u32*)left;
    y = *(const u32*)right;
    if (!((x + kLess) & kTop)) {
        while (x == y) {
            x = *(const u32*)(left += 4);
            y = *(const u32*)(right += 4);
            if ((x + kLess) & kTop) goto last;
        }
        return x > y ? 1 : -1;
    }
last:
    x = *left;
    y = *right;
    if ((way = x - y) != 0) return way;
bytes:
    if (!x) return 0;
    for (;;) {
        x = *++left;
        if ((way = x - (y = *++right)) != 0) return way;
        if (!x) return 0;
    }
} 

s32 strncmp(const char* a, const char* b, u32 size) {
    const u8* left = (const u8*)a - 1;
    const u8* right = (const u8*)b - 1;
    u32 x, y;
    size++;
    while (--size) {
        if ((x = *++left) != (y = *++right)) return x - y;
        if (!x) break;
    }
    return 0;
}

char* strchr(const char* text, s32 c) {
    const u8* at = (const u8*)text - 1;
    u32 wanted = (u8)c;
    u32 one;
    while ((one = *++at) != 0) {
        if (one == wanted) return (char*)at;
    }
    return wanted ? NULL : (char*)at;
}
