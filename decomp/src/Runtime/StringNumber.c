#include "Runtime/String.h"

enum { kMostNumber = 0x7FFFFFFF, kTooLarge = 0x22 };            /* the second one for errno */

/* What ReadUnsigned waits for, one bit each: several of them can be asked for at once. */
enum { kBlanks = 1, kZero = 2, kAfterZero = 4, kFirstDigit = 8, kDigits = 0x10, kDone = 0x20, kFailed = 0x40 };

static inline s32 ToUpper(s32 c) { return c == -1 ? -1 : gUpperCase[(u8)c]; }

#define NEXT() next(data, 0, kTextNext)

/* A whole number of at most `most` characters; base 0: as in C, by its beginning. */
u32 ReadUnsigned(s32 base, s32 most, CharSource next, void* data, s32* used, s32* negative, s32* tooLarge) {
    s32 state = kBlanks;
    s32 count = 0;
    s32 blanks = 0;
    u32 value = 0;
    u32 limit = 0;
    s32 c;

    *negative = *tooLarge = 0;
    if (base < 0 || base == 1 || base > 36 || most < 1) {
        state = kFailed;
    } else {
        count++;
        c = NEXT();
    }
    if (base != 0) limit = 0xFFFFFFFF / base;

    while (count <= most && c != -1 && !(state & (kDone | kFailed))) {
        switch (state) {
        case kBlanks:
            if (gCharKinds[(u8)c] & kCharBlank) {
                c = NEXT();
                blanks++;
                break;
            }
            if (c == '+') {
                count++;
                c = NEXT();
            } else if (c == '-') {
                count++;
                c = NEXT();
                *negative = 1;
            }
            state = kZero;
            break;
        case kZero:
            if ((base == 0 || base == 16) && c == '0') {
                state = kAfterZero;
                count++;
                c = NEXT();
                break;
            }
            state = kFirstDigit;
            break;
        case kAfterZero:
            if (c == 'X' || c == 'x') {
                base = 16;
                state = kFirstDigit;
                count++;
                c = NEXT();
                break;
            }
            if (base == 0) base = 8;
            state = kDigits;
            break;
        case kFirstDigit:
        case kDigits:
            if (base == 0) base = 10;
            if (!limit) limit = 0xFFFFFFFF / base;
            if (gCharKinds[(u8)c] & kCharDigit) {
                if ((c -= '0') >= base) {
                    if (state == kDigits) {
                        state = kDone;
                    } else {
                        state = kFailed;
                    }
                    c += '0';
                    break;
                }
            } else if (!(gCharKinds[(u8)c] & kCharLetter) || ToUpper(c) - 'A' + 10 >= base) {
                if (state == kDigits) {
                    state = kDone;
                } else {
                    state = kFailed;
                }
                break;
            } else {
                c = ToUpper(c) - 'A' + 10;
            }
            if (value > limit) *tooLarge = 1;
            value *= base;
            if (c > 0xFFFFFFFF - value) *tooLarge = 1;
            value += c;
            state = kDigits;
            count++;
            c = NEXT();
            break;
        }
    }
    if (!(state & (kAfterZero | kDigits | kDone))) {
        value = 0;
        *used = 0;
    } else {
        *used = count + blanks - 1;
    }
    next(data, c, kTextBack);
    return value;
}

static inline s32 ReadSigned(const char* text, char** end, s32 base) {
    TextSource source;
    u32 value;
    s32 result;
    s32 used, negative, tooLarge;
    source.mAt = text;
    source.mEnded = 0;
    value = ReadUnsigned(base, kMostNumber, TextSourceStep, &source, &used, &negative, &tooLarge);
    if (end != NULL) *end = (char*)text + used;
    if (tooLarge || (!negative && value > kMostNumber) || (negative && value > 0x80000000)) {
        result = negative ? -kMostNumber - 1 : kMostNumber;
        lbl_8027DFB8 = kTooLarge;
    } else {
        result = negative ? -(s32)value : value;
    }
    return result;
}

s32 fn_80014B84(const char* text) { return ReadSigned(text, NULL, 10); }
