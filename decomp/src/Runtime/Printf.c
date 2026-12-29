#include "Runtime/Decimal.h"
#include "Runtime/Files.h"
#include "Runtime/Stdio.h"
#include "Runtime/String.h"

typedef unsigned long ulong;

/* How one conversion ("%-08.3lf") is to be done */
typedef struct Conversion {
    u8 mAlign;                      /* 0x0 */
    u8 mSign;                       /* 0x1 */
    u8 mHasPrecision;               /* 0x2  0 or 1, the next too */
    u8 mAlternate;                  /* 0x3  '#' */
    u8 mSize;                       /* 0x4 */
    u8 mKind;                       /* 0x5  the letter */
    s32 mWidth;                     /* 0x8 */
    s32 mPrecision;                 /* 0xC */
} Conversion;
CHECK_SIZEOF(Conversion, 0x10);

enum { kLeft, kRight, kZeros };                                             /* mAlign */
enum { kMinusOnly, kPlus, kSpace };                                         /* mSign */
enum { kPlain, kByte, kShort, kLong, kLongLong, kLongDouble, kWide };       /* mSize */
enum { kGeneral = 'g', kOctal = 'o', kHex = 'x', kUpperExact = 'A', kExact = 'a', kUnknown = 0xFF };             /* mKind */

enum { kMostText = 512, kMostDigits = 509, kExponentBias = 1023 };

/* Where the text goes: returns NULL when it couldn't be written */
typedef void* (*TextWriter)(void* to, const char* text, u32 size);

typedef struct TextBuffer {
    char* mText;
    u32 mRoom;
    u32 mLength;
} TextBuffer;

#define IS_DIGIT(c) (gCharKinds[(u8)(c)] & kCharDigit)
#define IS_UPPER(c) (gCharKinds[(u8)(c)] & kCharUpper)

/* Reads a conversion from its '%' on and returns what stands behind it. */
static const char* ParseConversion(const char* format, va_list* arguments, Conversion* out) {
    const char* at = format;
    s32 flag;
    s32 c;
    Conversion how;
    how.mAlign = kRight;
    how.mSign = kMinusOnly;
    how.mHasPrecision = 0;
    how.mAlternate = 0;
    how.mSize = kPlain;
    how.mWidth = 0;
    how.mPrecision = 0;

    c = *++at;
    if (c == '%') {
        how.mKind = c;
        *out = how;
        return at + 1;
    }

    for (;;) {
        flag = 1;
        switch (c) {
        case '-':
            how.mAlign = kLeft;
            break;
        case '+':
            how.mSign = kPlus;
            break;
        case ' ':
            if (how.mSign != kPlus) how.mSign = kSpace;
            break;
        case '#':
            how.mAlternate = 1;
            break;
        case '0':
            if (how.mAlign != kLeft) how.mAlign = kZeros;
            break;
        default:
            flag = 0;
            break;
        }
        if (!flag) break;
        c = *++at;
    }

    if (c == '*') {
        if ((how.mWidth = VA_WORD(*arguments, s32)) < 0) {
            how.mAlign = kLeft;
            how.mWidth = -how.mWidth;
        }
        c = *++at;
    } else {
        while (IS_DIGIT(c)) {
            how.mWidth = how.mWidth * 10 + (c - '0');
            c = *++at;
        }
    }
    if (how.mWidth > kMostDigits) {
        how.mKind = kUnknown;
        *out = how;
        return at + 1;
    }

    if (c == '.') {
        how.mHasPrecision = 1;
        if ((c = *++at) == '*') {
            if ((how.mPrecision = VA_WORD(*arguments, s32)) < 0) how.mHasPrecision = 0;
            c = *++at;
        } else {
            while (IS_DIGIT(c)) {
                how.mPrecision = how.mPrecision * 10 + (c - '0');
                c = *++at;
            }
        }
    }

    flag = 1;
    switch (c) {
    case 'h':
        how.mSize = kShort;
        if (at[1] == 'h') {
            how.mSize = kByte;
            c = *++at;
        }
        break;
    case 'l':
        how.mSize = kLong;
        if (at[1] == 'l') {
            how.mSize = kLongLong;
            c = *++at;
        }
        break;
    case 'L':
        how.mSize = kLongDouble;
        break;
    default:
        flag = 0;
        break;
    }
    if (flag) c = *++at;

    how.mKind = c;
    switch (c) {
    case 'd':
    case 'i':
    case 'u':
    case 'o':
    case 'x':
    case 'X':
        if (how.mSize == kLongDouble) {
            how.mKind = kUnknown;
            break;
        }
        if (!how.mHasPrecision) {
            how.mPrecision = 1;
        } else if (how.mAlign == kZeros) {
            how.mAlign = kRight;
        }
        break;
    case 'f':
    case 'F':
        if (how.mSize == kShort || how.mSize == kLongLong) {
            how.mKind = kUnknown;
            break;
        }
        if (!how.mHasPrecision) how.mPrecision = 6;
        break;
    case 'a':
    case 'A':
        if (!how.mHasPrecision) how.mPrecision = 13;
        if (how.mSize == kShort || how.mSize == kLongLong || how.mSize == kByte) how.mKind = kUnknown;
        break;
    case 'g':
    case 'G':
        if (!how.mPrecision) how.mPrecision = 1;
    case 'e':
    case 'E':
        if (how.mSize == kShort || how.mSize == kLongLong || how.mSize == kByte) {
            how.mKind = kUnknown;
            break;
        }
        if (!how.mHasPrecision) how.mPrecision = 6;
        break;
    case 'p':
        how.mKind = 'x';
        how.mAlternate = 1;
        how.mSize = kLong;
        how.mPrecision = 8;
        break;
    case 'c':
        if (how.mSize == kLong) {
            how.mSize = kWide;
        } else if (how.mHasPrecision || how.mSize != kPlain) {
            how.mKind = kUnknown;
        }
        break;
    case 's':
        if (how.mSize == kLong) {
            how.mSize = kWide;
        } else if (how.mSize != kPlain) {
            how.mKind = kUnknown;
        }
        break;
    case 'n':
        if (how.mSize == kLongDouble) how.mKind = kUnknown;
        break;
    default:
        how.mKind = kUnknown;
        break;
    }
    *out = how;
    return at + 1;
}

/* The numbers are written from the end of their buffer back to the front; NULL when one gets too long. */
static char* FormatLong(long number, char* end, Conversion how) {
    ulong rest = number;
    ulong base;
    char* at = end;
    s32 digits;
    s32 negative;
    *--at = '\0';
    negative = 0;
    digits = 0;
    if (!number && !how.mPrecision && !(how.mAlternate && how.mKind == kOctal)) return at;

    switch (how.mKind) {
    case 'd':
    case 'i':
        base = 10;
        if (number < 0) {
            rest = -rest;
            negative = 1;
        }
        break;
    case 'o':
        how.mSign = kMinusOnly;
        base = 8;
        break;
    case 'u':
        how.mSign = kMinusOnly;
        base = 10;
        break;
    case 'x':
    case 'X':
        how.mSign = kMinusOnly;
        base = 16;
        break;
    }

    do {
        s32 digit = rest % base;
        rest /= base;
        if (digit < 10) {
            digit += '0';
        } else if (how.mKind == kHex) {
            digit += 'a' - 10;
        } else {
            digit += 'A' - 10;
        }
        *--at = digit;
        digits++;
    } while (rest);

    if (base == 8 && how.mAlternate && *at != '0') {
        *--at = '0';
        digits++;
    }
    if (how.mAlign == kZeros) {
        how.mPrecision = how.mWidth;
        if (negative || how.mSign) how.mPrecision--;
        if (base == 16 && how.mAlternate) how.mPrecision -= 2;
    }
    if (how.mPrecision + (end - at) > kMostDigits) return NULL;
    while (digits < how.mPrecision) {
        *--at = '0';
        digits++;
    }
    if (base == 16 && how.mAlternate) {
        *--at = how.mKind;
        *--at = '0';
    }
    if (negative) {
        *--at = '-';
    } else if (how.mSign == kPlus) {
        *--at = '+';
    } else if (how.mSign == kSpace) {
        *--at = ' ';
    }
    return at;
}

static char* FormatLongLong(s64 number, char* end, Conversion how) {
    u64 rest = number;
    u64 base;
    char* at = end;
    s32 digits;
    s32 negative;
    *--at = '\0';
    negative = 0;
    digits = 0;
    if (!number && !how.mPrecision && !(how.mAlternate && how.mKind == kOctal)) return at;

    switch (how.mKind) {
    case 'd':
    case 'i':
        base = 10;
        if (number < 0) {
            rest = -rest;
            negative = 1;
        }
        break;
    case 'o':
        how.mSign = kMinusOnly;
        base = 8;
        break;
    case 'u':
        how.mSign = kMinusOnly;
        base = 10;
        break;
    case 'x':
    case 'X':
        how.mSign = kMinusOnly;
        base = 16;
        break;
    }

    do {
        s32 digit = rest % base;
        rest /= base;
        if (digit < 10) {
            digit += '0';
        } else if (how.mKind == kHex) {
            digit += 'a' - 10;
        } else {
            digit += 'A' - 10;
        }
        *--at = digit;
        digits++;
    } while (rest != 0);

    if (base == 8 && how.mAlternate && *at != '0') {
        *--at = '0';
        digits++;
    }
    if (how.mAlign == kZeros) {
        how.mPrecision = how.mWidth;
        if (negative || how.mSign) how.mPrecision--;
        if (base == 16 && how.mAlternate) how.mPrecision -= 2;
    }
    if (how.mPrecision + (end - at) > kMostDigits) return NULL;
    while (digits < how.mPrecision) {
        *--at = '0';
        digits++;
    }
    if (base == 16 && how.mAlternate) {
        *--at = how.mKind;
        *--at = '0';
    }
    if (negative) {
        *--at = '-';
    } else if (how.mSign == kPlus) {
        *--at = '+';
    } else if (how.mSign == kSpace) {
        *--at = ' ';
    }
    return at;
}

/* Keeps the first `digits` digits. A 5 with nothing behind it goes to the even digit. */
static void RoundDecimal(Decimal* decimal, s32 digits) {
    s32 carry;
    char* at;
    const char* last;
    char digit;
    if (digits < 0) {
    zero:
        decimal->mExponent = 0;
        decimal->mLength = 1;
        decimal->mDigits[0] = '0';
        return;
    }
    if (digits >= decimal->mLength) return;

    at = (char*)decimal->mDigits + digits + 1;
    digit = *--at - '0';
    if (digit == 5) {
        last = (char*)decimal->mDigits + decimal->mLength;
        while (--last > at && *last == '0') {}
        carry = last == at ? at[-1] & 1 : 1;
    } else {
        carry = digit > 5;
    }
    while (digits) {
        digit = *--at - '0' + carry;
        if ((carry = digit > 9) != 0 || digit == 0) {
            digits--;
        } else {
            *at = digit + '0';
            break;
        }
    }
    if (carry) {
        decimal->mExponent++;
        decimal->mLength = 1;
        decimal->mDigits[0] = '1';
        return;
    }
    if (!digits) goto zero;
    decimal->mLength = digits;
}

static char* FormatDouble(f64 number, char* end, Conversion how) {
    Decimal decimal;
    DecimalForm form;
    s32 inFront;
    s32 exponent;
    s32 n;
    s32 sign;
    char* at;
    const char* digit;
    const char* from;
    s32 behind;

    if (how.mPrecision > kMostDigits) return NULL;

    form.mStyle = 0;
    form.mDigits = 32;
    fn_8000F5CC(&form, number, &decimal);
    digit = (char*)decimal.mDigits + decimal.mLength;
    while (decimal.mLength > 1 && *--digit == '0') {
        decimal.mLength--;
        decimal.mExponent++;
    }

    switch (decimal.mDigits[0]) {
    case '0':
        decimal.mExponent = 0;
        break;
    case 'I':
        if (number < 0) {
            at = end - 5;
            if (IS_UPPER(how.mKind)) {
                strcpy(at, "-INF");
            } else {
                strcpy(at, "-inf");
            }
        } else {
            at = end - 4;
            if (IS_UPPER(how.mKind)) {
                strcpy(at, "INF");
            } else {
                strcpy(at, "inf");
            }
        }
        return at;
    case 'N':
        if (decimal.mSign) {
            at = end - 5;
            if (IS_UPPER(how.mKind)) {
                strcpy(at, "-NAN");
            } else {
                strcpy(at, "-nan");
            }
        } else {
            at = end - 4;
            if (IS_UPPER(how.mKind)) {
                strcpy(at, "NAN");
            } else {
                strcpy(at, "nan");
            }
        }
        return at;
    }

    decimal.mExponent += decimal.mLength - 1;
    at = end;
    *--at = '\0';
    switch (how.mKind) {
    case 'g':
    case 'G':
        if (decimal.mLength > how.mPrecision) RoundDecimal(&decimal, how.mPrecision);
        if (decimal.mExponent < -4 || decimal.mExponent >= how.mPrecision) {
            if (how.mAlternate) {
                how.mPrecision--;
            } else {
                how.mPrecision = decimal.mLength - 1;
            }
            if (how.mKind == kGeneral) {
                how.mKind = 'e';
            } else {
                how.mKind = 'E';
            }
            goto exponentially;
        }
        if (how.mAlternate) {
            how.mPrecision -= decimal.mExponent + 1;
        } else if ((how.mPrecision = decimal.mLength - (decimal.mExponent + 1)) < 0) {
            how.mPrecision = 0;
        }
        goto fixed;

    case 'e':
    case 'E':
    exponentially:
        if (decimal.mLength > how.mPrecision + 1) RoundDecimal(&decimal, how.mPrecision + 1);
        exponent = decimal.mExponent;
        sign = '+';
        if (exponent < 0) {
            exponent = -exponent;
            sign = '-';
        }
        for (n = 0; exponent || n < 2; n++) {
            *--at = exponent % 10 + '0';
            exponent /= 10;
        }
        *--at = sign;
        *--at = how.mKind;
        if (how.mPrecision + (end - at) > kMostDigits) return NULL;
        if (decimal.mLength < how.mPrecision + 1) {
            for (n = how.mPrecision + 1 - decimal.mLength + 1; --n;) *--at = '0';
        }
        for (n = decimal.mLength, from = (char*)decimal.mDigits + decimal.mLength; --n;) *--at = *--from;
        if (how.mPrecision || how.mAlternate) *--at = '.';
        *--at = decimal.mDigits[0];
        if (decimal.mSign) {
            *--at = '-';
        } else if (how.mSign == kPlus) {
            *--at = '+';
        } else if (how.mSign == kSpace) {
            *--at = ' ';
        }
        break;

    case 'f':
    case 'F':
    fixed:
        if ((behind = decimal.mLength - decimal.mExponent - 1) < 0) behind = 0;
        if (behind > how.mPrecision) {
            RoundDecimal(&decimal, decimal.mLength - (behind - how.mPrecision));
            if ((behind = decimal.mLength - decimal.mExponent - 1) < 0) behind = 0;
        }
        if ((inFront = decimal.mExponent + 1) < 0) inFront = 0;
        if (inFront + behind > kMostDigits) return NULL;
        digit = (char*)decimal.mDigits + decimal.mLength;
        for (n = 0; n < how.mPrecision - behind; n++) *--at = '0';
        for (n = 0; n < behind && n < decimal.mLength; n++) *--at = *--digit;
        for (; n < behind; n++) *--at = '0';
        if (how.mPrecision || how.mAlternate) *--at = '.';
        if (inFront) {
            for (n = 0; n < inFront - decimal.mLength; n++) *--at = '0';
            for (; n < inFront; n++) *--at = *--digit;
        } else {
            *--at = '0';
        }
        if (decimal.mSign) {
            *--at = '-';
        } else if (how.mSign == kPlus) {
            *--at = '+';
        } else if (how.mSign == kSpace) {
            *--at = ' ';
        }
        break;
    }
    return at;
}

/* The bits themselves: a fraction in hexadecimal and the power of 2. */
static char* FormatExactly(f64 number, char* end, Conversion how) {
    char digit;
    u8* bits;
    u8 byte;
    s16 exponent;
    s32 n;
    f64 copy = number;
    char* at;
    Conversion plain;
    DecimalForm form;
    Decimal decimal;

    if (how.mPrecision > kMostDigits) return NULL;

    form.mStyle = 0;
    form.mDigits = 32;
    fn_8000F5CC(&form, number, &decimal);
    if (decimal.mDigits[0] == 'I') {
        if (*(s16*)&copy & 0x8000) {
            at = end - 5;
            if (how.mKind == kUpperExact) {
                strcpy(at, "-INF");
            } else {
                strcpy(at, "-inf");
            }
        } else {
            at = end - 4;
            if (how.mKind == kUpperExact) {
                strcpy(at, "INF");
            } else {
                strcpy(at, "inf");
            }
        }
        return at;
    } else if (decimal.mDigits[0] == 'N') {
        if (*(u8*)&number & 0x80) {
            at = end - 5;
            if (how.mKind == kUpperExact) {
                strcpy(at, "-NAN");
            } else {
                strcpy(at, "-nan");
            }
        } else {
            at = end - 4;
            if (how.mKind == kUpperExact) {
                strcpy(at, "NAN");
            } else {
                strcpy(at, "nan");
            }
        }
        return at;
    }

    plain.mAlign = kRight;
    plain.mSign = kPlus;
    plain.mHasPrecision = 0;
    plain.mAlternate = 0;
    plain.mSize = kPlain;
    plain.mKind = 'd';
    plain.mWidth = 0;
    plain.mPrecision = 1;
    exponent = *(s16*)&copy >> 4 & 0x7FF;
    at = FormatLong(exponent - kExponentBias, end, plain);
    if (how.mKind == kExact) {
        *--at = 'p';
    } else {
        *--at = 'P';
    }
    bits = (u8*)&number;
    for (n = how.mPrecision; n >= 1; n--) {
        byte = bits[n / 2 + 1];
        if (n % 2) {
            digit = byte & 0xF;
        } else {
            digit = byte >> 4 & 0xF;
        }
        if (digit < 10) {
            digit += '0';
        } else if (how.mKind == kExact) {
            digit += 'a' - 10;
        } else {
            digit += 'A' - 10;
        }
        *--at = digit;
    }
    if (how.mPrecision || how.mAlternate) *--at = '.';
    *--at = '1';
    if (how.mKind == kExact) {
        *--at = 'x';
    } else {
        *--at = 'X';
    }
    *--at = '0';
    if (*(s16*)&copy & 0x8000) {
        *--at = '-';
    } else if (how.mSign == kPlus) {
        *--at = '+';
    } else if (how.mSign == kSpace) {
        *--at = ' ';
    }
    return at;
}

/* Returns how many characters it wrote, or -1. */
static s32 Format(TextWriter write, void* to, const char* format, va_list arguments) {
    long number;
    const char* from;
    const char* at = format;
    s32 written = 0;
    s32 count;
    s64 longNumber;
    const char* text;
    s32 length;
    f64 real;
    const u16* wide;
    const char* end;
    void* place;
    Conversion how;
    char buffer[kMostText];
    char fill = ' ';

    while (*at) {
        if (!(from = strchr(at, '%'))) {
            count = strlen(at);
            written += count;
            if (count && !write(to, at, count)) return -1;
            break;
        }
        count = from - at;
        written += count;
        if (count && !write(to, at, count)) return -1;
        at = from;
        at = ParseConversion(at, (va_list*)arguments, &how);

        switch (how.mKind) {
        case 'd':
        case 'i':
            if (how.mSize == kLong)
                number = VA_WORD(arguments, long);
            else if (how.mSize == kLongLong)
                longNumber = VA_LONG_LONG(arguments);
            else
                number = VA_WORD(arguments, s32);
            if (how.mSize == kShort) number = (s16)number;
            if (how.mSize == kByte) number = (s8)number;
            if (how.mSize == kLongLong) {
                if (!(text = FormatLongLong(longNumber, buffer + kMostText, how))) goto unknown;
            } else {
                if (!(text = FormatLong(number, buffer + kMostText, how))) goto unknown;
            }
            count = buffer + kMostText - 1 - text;
            break;
        case 'o':
        case 'u':
        case 'x':
        case 'X':
            if (how.mSize == kLong)
                number = VA_WORD(arguments, ulong);
            else if (how.mSize == kLongLong)
                longNumber = VA_LONG_LONG(arguments);
            else
                number = VA_WORD(arguments, u32);
            if (how.mSize == kShort) number = (u16)number;
            if (how.mSize == kByte) number = (u8)number;
            if (how.mSize == kLongLong) {
                if (!(text = FormatLongLong(longNumber, buffer + kMostText, how))) goto unknown;
            } else {
                if (!(text = FormatLong(number, buffer + kMostText, how))) goto unknown;
            }
            count = buffer + kMostText - 1 - text;
            break;
        case 'f':
        case 'F':
        case 'e':
        case 'E':
        case 'g':
        case 'G':
            if (how.mSize == kLongDouble) {
                real = VA_DOUBLE(arguments);
            } else {
                real = VA_DOUBLE(arguments);
            }
            if (!(text = FormatDouble(real, buffer + kMostText, how))) goto unknown;
            count = buffer + kMostText - 1 - text;
            break;
        case 'a':
        case 'A':
            if (how.mSize == kLongDouble) {
                real = VA_DOUBLE(arguments);
            } else {
                real = VA_DOUBLE(arguments);
            }
            if (!(text = FormatExactly(real, buffer + kMostText, how))) goto unknown;
            count = buffer + kMostText - 1 - text;
            break;
        case 's':
            if (how.mSize == kWide) {
                wide = VA_WORD(arguments, const u16*);
                if (!wide) wide = (const u16*)L"";
                if ((s32)wcstombs(buffer, wide, kMostText) < 0) goto unknown;
                text = buffer;
            } else {
                text = VA_WORD(arguments, const char*);
            }
            if (!text) text = "";
            if (how.mAlternate) {           /* a string that begins with its length */
                count = (u8)*text++;
                if (how.mHasPrecision && count > how.mPrecision) count = how.mPrecision;
            } else if (how.mHasPrecision) {
                count = how.mPrecision;
                end = (const char*)memchr(text, 0, count);
                if (end) count = end - text;
            } else {
                count = strlen(text);
            }
            break;
        case 'n':
            place = VA_WORD(arguments, void*);
            switch (how.mSize) {
            case kPlain:
                *(s32*)place = written;
                break;
            case kShort:
                *(s16*)place = written;
                break;
            case kLong:
                *(long*)place = written;
                break;
            case kLongLong:
                *(s64*)place = written;
                break;
            }
            continue;
        case 'c':
            text = buffer;
            *buffer = VA_WORD(arguments, s32);
            count = 1;
            break;
        case '%':
            buffer[0] = '%';
            text = buffer;
            count = 1;
            break;
        case kUnknown:
        default:
        unknown:
            count = strlen(from);
            written += count;
            if (count && !write(to, from, count)) return -1;
            return written;
        }

        length = count;
        if (how.mAlign != kLeft) {
            fill = how.mAlign == kZeros ? '0' : ' ';
            if ((*text == '+' || *text == '-' || *text == ' ') && fill == '0') {
                if (!write(to, text, 1)) return -1;
                text++;
                count--;
            }
            while (length < how.mWidth) {
                if (!write(to, &fill, 1)) return -1;
                length++;
            }
        }
        if (count && !write(to, text, count)) return -1;
        if (how.mAlign == kLeft) {
            while (length < how.mWidth) {
                char blank = ' ';
                if (!write(to, &blank, 1)) return -1;
                length++;
            }
        }
        written += length;
    }
    return written;
}


static void* WriteToFile(void* file, const char* text, u32 size) {
    return size == fwrite(text, 1, size, (CFile*)file) ? file : NULL;
}

static void* WriteToBuffer(void* to, const char* text, u32 size) {
    TextBuffer* buffer = (TextBuffer*)to;
    u32 count = buffer->mLength + size <= buffer->mRoom ? size : buffer->mRoom - buffer->mLength;
    memcpy(buffer->mText + buffer->mLength, text, count);
    buffer->mLength += count;
    return (void*)1;
}

s32 fprintf(CFile* file, const char* format, ...) {
    va_list arguments;
    s32 written;
    if (fwide(file, -1) >= 0) return -1;
    LibraryLock(kLockFiles);
    va_start(arguments, format);
    written = Format(WriteToFile, file, format, arguments);
    LibraryUnlock(kLockFiles);
    return written;
}

s32 vprintf(const char* format, va_list arguments) {
    s32 written;
    if (fwide(&gStdFiles[1], -1) >= 0) return -1;
    LibraryLock(kLockFiles);
    written = Format(WriteToFile, &gStdFiles[1], format, arguments);
    LibraryUnlock(kLockFiles);
    return written;
}

static inline s32 PrintTo(char* out, u32 room, const char* format, va_list arguments) {
    TextBuffer buffer;
    s32 end;
    buffer.mText = out;
    buffer.mRoom = room;
    buffer.mLength = 0;
    end = Format(WriteToBuffer, &buffer, format, arguments);
    if (out != NULL) out[(u32)end < room ? end : room - 1] = '\0';
    return end;
}

s32 vsprintf(char* out, const char* format, va_list arguments) { return PrintTo(out, 0xFFFFFFFF, format, arguments); }

s32 sprintf(char* out, const char* format, ...) {
    va_list arguments;
    va_start(arguments, format);
    return PrintTo(out, 0xFFFFFFFF, format, arguments);
}
