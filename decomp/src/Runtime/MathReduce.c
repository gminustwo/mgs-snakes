#include "Runtime/DoubleBits.h"
#include "Runtime/MathParts.h"

/* 2 / pi, 24 bits a piece */
static const s32 kTwoOverPi[66] = {
    0xA2F983, 0x6E4E44, 0x1529FC, 0x2757D1, 0xF534DD, 0xC0DB62, 0x95993C, 0x439041, 0xFE5163, 0xABDEBB, 0xC561B7,
    0x246E3A, 0x424DD2, 0xE00649, 0x2EEA09, 0xD1921C, 0xFE1DEB, 0x1CB129, 0xA73EE8, 0x8235F5, 0x2EBB44, 0x84E99C,
    0x7026B4, 0x5F7E41, 0x3991D6, 0x398353, 0x39F49C, 0x845F8B, 0xBDF928, 0x3B1FF8, 0x97FFDE, 0x05980F, 0xEF2F11,
    0x8B5A0A, 0x6D1F6D, 0x367ECF, 0x27CB09, 0xB74F46, 0x3F669E, 0x5FEA2D, 0x7527BA, 0xC7EBE5, 0xF17B3D, 0x0739F7,
    0x8A5292, 0xEA6BFB, 0x5FB11F, 0x8D5D08, 0x560330, 0x46FC7B, 0x6BABF0, 0xCFBC20, 0x9AF436, 0x1DA9E3, 0x91615E,
    0xE61B08, 0x659985, 0x5F14A0, 0x68408D, 0xFFD880, 0x4D7327, 0x310606, 0x1556CA, 0x73A8C9, 0x60E27B, 0xC08C6B,
};
/* The first halves of 1 to 32 times pi / 2. A number that has one of them is so close that the subtraction takes many of its bits. */
static const s32 kMultiples[32] = {
    0x3FF921FB, 0x400921FB, 0x4012D97C, 0x401921FB, 0x401F6A7A, 0x4022D97C, 0x4025FDBB, 0x402921FB,
    0x402C463A, 0x402F6A7A, 0x4031475C, 0x4032D97C, 0x40346B9C, 0x4035FDBB, 0x40378FDB, 0x403921FB,
    0x403AB41B, 0x403C463A, 0x403DD85A, 0x403F6A7A, 0x40407E4C, 0x4041475C, 0x4042106C, 0x4042D97C,
    0x4043A28C, 0x40446B9C, 0x404534AC, 0x4045FDBB, 0x4046C6CB, 0x40478FDB, 0x404858EB, 0x404921FB,
};

#define TWO_OVER_PI 6.36619772367581382433e-01
/* pi / 2 in parts of 33 bits: each, and all that comes behind it */
#define HALF_PI_1 1.57079632673412561417e+00
#define HALF_PI_1_REST 6.07710050650619224932e-11
#define HALF_PI_2 6.07710050630396597660e-11
#define HALF_PI_2_REST 2.02226624879595063154e-21
#define HALF_PI_3 2.02226624871116645580e-21
#define HALF_PI_3_REST 8.47842766036889956997e-32

#define EXPONENT(x) ((HIGH(x) >> 20) & 0x7FF)

s32 ReduceAngle(f64 x, f64* rest) {
    f64 size, off, before, left, count, remains;
    f64 pieces[3];
    s32 i, n, used, exponent, sizeHigh, high;

    high = HIGH(x);
    sizeHigh = high & ALL_BUT_SIGN;
    if (sizeHigh <= 0x3FE921FB) {                           /* pi / 4 */
        rest[0] = x;
        rest[1] = 0.0;
        return 0;
    }
    if (sizeHigh < 0x4002D97C) {                            /* 3 pi / 4 */
        if (high > 0) {
            left = x - HALF_PI_1;
            if (sizeHigh != 0x3FF921FB) {
                rest[0] = left - HALF_PI_1_REST;
                rest[1] = (left - rest[0]) - HALF_PI_1_REST;
            } else {                                        /* close to pi / 2 */
                left -= HALF_PI_2;
                rest[0] = left - HALF_PI_2_REST;
                rest[1] = (left - rest[0]) - HALF_PI_2_REST;
            }
            return 1;
        } else {
            left = x + HALF_PI_1;
            if (sizeHigh != 0x3FF921FB) {
                rest[0] = left + HALF_PI_1_REST;
                rest[1] = (left - rest[0]) + HALF_PI_1_REST;
            } else {
                left += HALF_PI_2;
                rest[0] = left + HALF_PI_2_REST;
                rest[1] = (left - rest[0]) + HALF_PI_2_REST;
            }
            return -1;
        }
    }
    if (sizeHigh <= 0x413921FB) {                           /* 2 to the power 19 times pi / 2 */
        size = __fabs(x);
        n = (s32)(size * TWO_OVER_PI + 0.5);
        count = (f64)n;
        remains = size - count * HALF_PI_1;
        off = count * HALF_PI_1_REST;
        if (n < 32 && sizeHigh != kMultiples[n - 1]) {
            rest[0] = remains - off;
        } else {
            exponent = sizeHigh >> 20;
            rest[0] = remains - off;
            i = exponent - EXPONENT(rest[0]);
            if (i > 16) {                                   /* more than 16 bits went: the next third */
                before = remains;
                off = count * HALF_PI_2;
                remains = before - off;
                off = count * HALF_PI_2_REST - ((before - remains) - off);
                rest[0] = remains - off;
                i = exponent - EXPONENT(rest[0]);
                if (i > 49) {
                    f64 last, third;

                    last = remains;
                    third = count * HALF_PI_3;
                    remains = last - third;
                    off = count * HALF_PI_3_REST - ((last - remains) - third);
                    rest[0] = remains - off;
                }
            }
        }
        rest[1] = (remains - rest[0]) - off;
        if (high < 0) {
            rest[0] = -rest[0];
            rest[1] = -rest[1];
            return -n;
        } else {
            return n;
        }
    }
    if (sizeHigh >= INFINITE_HIGH) {
        rest[0] = rest[1] = x - x;
        return 0;
    }

    LOW(left) = LOW(x);
    exponent = (sizeHigh >> 20) - 1046;
    HIGH(left) = sizeHigh - (exponent << 20);
    for (i = 0; i < 2; i++) {
        pieces[i] = (f64)(s32)left;
        left = (left - pieces[i]) * 16777216.0;
    }
    pieces[2] = left;
    used = 3;
    while (pieces[used - 1] == 0.0) used--;
    n = ReduceLargeAngle(pieces, rest, exponent, used, 2, kTwoOverPi);
    if (high < 0) {
        rest[0] = -rest[0];
        rest[1] = -rest[1];
        return -n;
    }
    return n;
}
