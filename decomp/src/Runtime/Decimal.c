#include "Runtime/Decimal.h"

#include "Runtime/DoubleBits.h"
#include "Runtime/Math.h"

/* A large double to 64 bits: the compiler's own way (CompilerMath.c). */
#ifdef __MWERKS__
#define TO_INTEGER(x) ((u64)(x))
#else
s64 __cvt_dbl_usll(f64 x);
#define TO_INTEGER(x) ((u64)__cvt_dbl_usll(x))
#endif

enum { kNotANumber = 1, kInfinite, kZero, kNormal, kSmall };
enum { kDigits = 36 };

static inline s32 Classify(f64 x) {
    switch (HIGH(x) & 0x7FF00000) {
    case 0x7FF00000:
        if (HIGH(x) & 0xFFFFF || LOW(x)) return kNotANumber;
        return kInfinite;
    case 0:
        if (HIGH(x) & 0xFFFFF || LOW(x)) return kSmall;
        return kZero;
    }
    return kNormal;
}

static inline s32 TrailingZeros(u32 x) {
    s32 zeros = 0;
    s32 left = 32;
    s32 half = 16;
    s32 size = half;
    u32 mask = 0xFFFF;
    while (left) {
        if (!(x & mask)) {
            zeros += size;
            x >>= size;
            left -= size;
        } else if (mask == 1) {
            break;
        }
        if (half > 1) half /= 2;
        if (mask > 1) {
            mask >>= half;
            size -= half;
        }
    }
    return zeros;
}

/* How many bits of a number between 0.5 and 1 are not in use, from the right. */
static inline s32 UnusedBits(f64 x) {
    if (ULOW(x)) return TrailingZeros(ULOW(x));
    return TrailingZeros(HIGH(x) | 0x100000) + 32;
}

/* Adds one to the last digit. */
static inline void RoundUp(Decimal* d, s32 digits) {
    u8* first = d->mDigits;
    u8* at = first + digits - 1;
    for (;;) {
        if (*at < 9) {
            (*at)++;
            break;
        }
        if (at == first) {
            *at = 1;
            d->mExponent++;
            break;
        }
        *at-- = 0;
    }
}

/* Whether what comes behind the first `digits` ones is more than a half (1) or less (-1); a half goes to the even digit. */
static inline s32 CompareRest(const Decimal* d, s32 digits) {
    const u8* at = d->mDigits + digits;
    const u8* end;
    if (*at > 5) return 1;
    if (*at < 5) return -1;
    end = d->mDigits + d->mLength;
    for (at++; at < end; at++) {
        if (*at != 0) return 1;
    }
    if (d->mDigits[digits - 1] & 1) return 1;
    return -1;
}

static inline void Shorten(Decimal* d, s32 digits) {
    s32 rest;
    if (digits <= 0 || digits >= d->mLength) return;
    rest = CompareRest(d, digits);
    d->mLength = digits;
    if (rest >= 0) RoundUp(d, digits);
}

static inline void FromInteger(Decimal* d, u64 x) {
    u8* one;
    u8* two;
    d->mSign = 0;
    if (x == 0) {
        d->mExponent = 0;
        d->mLength = 1;
        d->mDigits[0] = 0;
        return;
    }
    d->mLength = 0;
    for (; x != 0; x /= 10) d->mDigits[d->mLength++] = x % 10;
    one = d->mDigits;
    two = &d->mDigits[d->mLength];
    while (one < --two) {
        u8 digit = *one;
        *one++ = *two;
        *two = digit;
    }
    d->mExponent = d->mLength - 1;
}

/* a * b */
void DecimalMultiply(Decimal* to, const Decimal* a, const Decimal* b) {
    u8 digits[2 * kDigits];
    u32 sum;
    s32 place, i;
    u8* at;
    u8* end;
    sum = 0;
    place = a->mLength + b->mLength - 1;
    at = digits + place + 1;
    end = at;
    to->mSign = 0;
    for (; place > 0; place--) {
        const u8* one;
        s32 left;
        const u8* two;
        s32 k, j, count, most;
        k = b->mLength - 1;
        j = place - k - 1;
        if (j < 0) {
            j = 0;
            k = place - 1;
        }
        one = a->mDigits + j;
        two = b->mDigits + k;
        count = k + 1;
        most = a->mLength - j;
        if (count > most) count = most;
        for (left = count; left > 0; left--, one++, two--) sum += *one * *two;
        *--at = sum % 10;
        sum /= 10;
    }
    to->mExponent = a->mExponent + b->mExponent;
    if (sum) {
        *--at = sum;
        to->mExponent++;
    }
    for (i = 0; i < kDigits && at < end; i++) to->mDigits[i] = *at++;
    to->mLength = i;
    if (at < end && *at >= 5) {
        if (*at == 5) {
            const u8* rest;
            for (rest = at + 1; rest < end; rest++) {
                if (*rest != 0) goto up;
            }
            if (!(at[-1] & 1)) return;
        }
    up:
        RoundUp(to, to->mLength);
    }
}

/* From a text of digits. More than fit are rounded, but the comparison with 5 takes a character for a digit: always up. */
static inline void FromText(Decimal* d, const char* text, s16 exponent) {
    s32 i;
    d->mExponent = exponent;
    d->mSign = 0;
    for (i = 0; i < kDigits && *text;) d->mDigits[i++] = *text++ - '0';
    d->mLength = i;
    if (*text) {
        if (*text < 5) return;
        if (*text > 5) goto up;
        {
            const char* rest;
            for (rest = text + 1; *rest; rest++) {
                if (*rest != '0') goto up;
            }
        }
        if (d->mDigits[i - 1] & 1) goto up;
        return;
    up:
        RoundUp(d, d->mLength);
    }
}

/* 2 to this power. */
void DecimalPowerOfTwo(Decimal* d, s32 power) {
    switch (power) {
    case -64: FromText(d, "542101086242752217003726400434970855712890625", -20); return;
    case -53: FromText(d, "11102230246251565404236316680908203125", -16); return;
    case -32: FromText(d, "23283064365386962890625", -10); return;
    case -16: FromText(d, "152587890625", -5); return;
    case -8: FromText(d, "390625", -3); return;
    case -7: FromText(d, "78125", -3); return;
    case -6: FromText(d, "15625", -2); return;
    case -5: FromText(d, "3125", -2); return;
    case -4: FromText(d, "625", -2); return;
    case -3: FromText(d, "125", -1); return;
    case -2: FromText(d, "25", -1); return;
    case -1: FromText(d, "5", -1); return;
    case 0: FromText(d, "1", 0); return;
    case 1: FromText(d, "2", 0); return;
    case 2: FromText(d, "4", 0); return;
    case 3: FromText(d, "8", 0); return;
    case 4: FromText(d, "16", 1); return;
    case 5: FromText(d, "32", 1); return;
    case 6: FromText(d, "64", 1); return;
    case 7: FromText(d, "128", 2); return;
    case 8: FromText(d, "256", 2); return;
    }
    {
        Decimal half, before;
        DecimalPowerOfTwo(&half, power / 2);
        DecimalMultiply(d, &half, &half);
        if (power & 1) {
            before = *d;
            if (power > 0) {
                FromText(&half, "2", 0);
            } else {
                FromText(&half, "5", -1);
            }
            DecimalMultiply(d, &before, &half);
        }
    }
}

void DecimalFrom(Decimal* d, f64 x) {
    char negative = (u32)HIGH(x) >> 31;
    Decimal whole, scale;
    f64 part;
    f64 integer;
    s32 exponent, bits;
    if (0.0 == x) {
        d->mSign = negative;
        d->mExponent = 0;
        d->mLength = 1;
        d->mDigits[0] = 0;
        return;
    }
    if (Classify(x) <= kInfinite) {
        d->mSign = negative;
        d->mExponent = 0;
        d->mLength = 1;
        d->mDigits[0] = Classify(x) == kNotANumber ? 'N' : 'I';
        return;
    }
    if (negative) x = -x;
    part = frexp(x, &exponent);
    bits = 53 - UnusedBits(part);
    DecimalPowerOfTwo(&scale, exponent - bits);
    modf(ldexp(part, bits), &integer);
    FromInteger(&whole, TO_INTEGER(integer));
    DecimalMultiply(d, &whole, &scale);
    d->mSign = negative;
}

/* A number as text of so many digits, without the point. */
void fn_8000F5CC(const DecimalForm* form, f64 number, Decimal* out) {
    s16 digits = form->mDigits;
    s32 i;
    DecimalFrom(out, number);
    if (out->mDigits[0] > 9) return;            /* "I" or "N" */
    if (digits > kDigits) digits = kDigits;
    Shorten(out, digits);
    while (out->mLength < digits) out->mDigits[out->mLength++] = 0;
    out->mExponent -= out->mLength - 1;
    for (i = 0; i < out->mLength; i++) out->mDigits[i] += '0';
}

/* The linker left this one out, only its text is still in front of the others': the largest double (what it was for is a guess). */
void DecimalLargest(Decimal* d) { FromText(d, "179769313486231580793729011405303420", 308); }
