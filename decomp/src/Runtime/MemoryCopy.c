#include "Runtime/String.h"

/* The copies behind memmove, for 32 bytes and more. "Words": both blocks are off a word by the same amount. */

#define NEXT_WORD(at) (*(u32*)((at) += 4))
#define NEXT_WORD_OF(at) (*(const u32*)((at) += 4))
#define LAST_WORD(at) (*(u32*)((at) -= 4))
#define LAST_WORD_OF(at) (*(const u32*)((at) -= 4))

void MemoryCopyWordsForward(u8* to, const u8* from, u32 size) {
    u32 count = -(u32)to & 3;
    u8* out;
    from--;
    to--;
    if (count) {
        size -= count;
        do {
            *++to = *++from;
        } while (--count);
    }
    from -= 3;
    out = to - 3;
    count = size >> 5;
    if (count) {
        do {
            NEXT_WORD(out) = NEXT_WORD_OF(from);
            NEXT_WORD(out) = NEXT_WORD_OF(from);
            NEXT_WORD(out) = NEXT_WORD_OF(from);
            NEXT_WORD(out) = NEXT_WORD_OF(from);
            NEXT_WORD(out) = NEXT_WORD_OF(from);
            NEXT_WORD(out) = NEXT_WORD_OF(from);
            NEXT_WORD(out) = NEXT_WORD_OF(from);
            NEXT_WORD(out) = NEXT_WORD_OF(from);
        } while (--count);
    }
    count = size >> 2 & 7;
    if (count) {
        do {
            NEXT_WORD(out) = NEXT_WORD_OF(from);
        } while (--count);
    }
    from += 3;
    to = out + 3;
    size &= 3;
    if (size) {
        do {
            *++to = *++from;
        } while (--size);
    }
}

void MemoryCopyWordsBackward(u8* to, const u8* from, u32 size) {
    u32 count;
    from += size;
    to += size;
    count = (u32)to & 3;
    if (count) {
        size -= count;
        do {
            *--to = *--from;
        } while (--count);
    }
    count = size >> 5;
    if (count) {
        do {
            LAST_WORD(to) = LAST_WORD_OF(from);
            LAST_WORD(to) = LAST_WORD_OF(from);
            LAST_WORD(to) = LAST_WORD_OF(from);
            LAST_WORD(to) = LAST_WORD_OF(from);
            LAST_WORD(to) = LAST_WORD_OF(from);
            LAST_WORD(to) = LAST_WORD_OF(from);
            LAST_WORD(to) = LAST_WORD_OF(from);
            LAST_WORD(to) = LAST_WORD_OF(from);
        } while (--count);
    }
    count = size >> 2 & 7;
    if (count) {
        do {
            LAST_WORD(to) = LAST_WORD_OF(from);
        } while (--count);
    }
    size &= 3;
    if (size) {
        do {
            *--to = *--from;
        } while (--size);
    }
}

/* Not aligned to each other: words put together from two */
void MemoryCopyForward(u8* to, const u8* from, u32 size) {
    u8* outWords;
    u32 count;
    u32 pairs;
    const u8* inWords;
    u8* out;
    const u8* in;
    u32 off, left, right, one, two;
    count = -(u32)to & 3;
    from--;
    to--;
    if (count) {
        size -= count;
        do {
            *++to = *++from;
        } while (--count);
    }
    off = (u32)(from + 1) & 3;
    left = (u32)(from + 1) << 3 & 0x18;
    right = 32 - left;
    from -= off;
    inWords = from - 3;
    outWords = to - 3;
    pairs = size >> 3;
    one = NEXT_WORD_OF(inWords);
    do {
        two = NEXT_WORD_OF(inWords);
        NEXT_WORD(outWords) = one << left | two >> right;
        one = NEXT_WORD_OF(inWords);
        NEXT_WORD(outWords) = two << left | one >> right;
    } while (--pairs);
    if (size & 4) {
        two = NEXT_WORD_OF(inWords);
        NEXT_WORD(outWords) = one << left | two >> right;
    }
    in = inWords + 3;
    out = outWords + 3;
    size &= 3;
    if (size) {
        in -= 4 - off;
        do {
            *++out = *++in;
        } while (--size);
    }
}

void MemoryCopyBackward(u8* to, const u8* from, u32 size) {
    u32 count;
    u32 off, left, right, one, two;
    from += size;
    to += size;
    count = (u32)to & 3;
    if (count) {
        size -= count;
        do {
            *--to = *--from;
        } while (--count);
    }
    left = (u32)from << 3 & 0x18;
    off = (u32)from & 3;
    right = 32 - left;
    from += 4 - off;
    two = LAST_WORD_OF(from);
    count = size >> 3;
    do {
        one = LAST_WORD_OF(from);
        LAST_WORD(to) = one << left | two >> right;
        two = LAST_WORD_OF(from);
        LAST_WORD(to) = two << left | one >> right;
    } while (--count);
    if (size & 4) {
        one = LAST_WORD_OF(from);
        LAST_WORD(to) = one << left | two >> right;
    }
    size &= 3;
    if (size) {
        from += off;
        do {
            *--to = *--from;
        } while (--size);
    }
}
