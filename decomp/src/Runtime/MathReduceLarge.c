#include "Runtime/DoubleBits.h"
#include "Runtime/Math.h"
#include "Runtime/MathParts.h"

#define TWO_24 16777216.0
#define TWO_MINUS_24 5.96046447753906250000e-08

/* So many pieces of the product are worked out at first, less one, for each precision */
static const s32 kFirstPieces[4] = {2, 3, 4, 6};
/* pi / 2, 24 bits each */
static const f64 kHalfPi[8] = {
    1.57079625129699707031e+00, 7.54978941586159635335e-08, 5.39030252995776476554e-15, 3.28200341580791294123e-22,
    1.27065575308067607349e-29, 1.22933308981111328932e-36, 2.73370053816464559624e-44, 2.16741683877804819444e-51,
};

s32 ReduceLargeAngle(f64* x, f64* rest, s32 exponent, s32 count, s32 precision, const s32* twoOverPi) {
    s32 last, lastX, start, first, n, scale, half, carry, pieces, i, j, k, m;
    f64 z, sum;
    s32 whole[20];                                          /* the product's pieces of 24 bits as numbers, the lowest first */
    f64 digits[20], parts[20], product[20];

    first = kFirstPieces[precision];
    pieces = first;

    /* Digits of 2 / pi that only give whole circles are left out. */
    lastX = count - 1;
    start = (exponent - 3) / 24;
    if (start < 0) start = 0;
    scale = exponent - 24 * (start + 1);

    j = start - lastX;
    m = lastX + first;
    for (i = 0; i <= m; i++, j++) digits[i] = j < 0 ? 0.0 : (f64)twoOverPi[j];
    for (i = 0; i <= first; i++) {
        for (j = 0, sum = 0.0; j <= lastX; j++) sum += x[j] * digits[lastX + i - j];
        product[i] = sum;
    }

    last = first;
again:
    for (i = 0, j = last, z = product[last]; j > 0; i++, j--) {
        sum = (f64)(s32)(TWO_MINUS_24 * z);
        whole[i] = (s32)(z - TWO_24 * sum);
        z = product[j - 1] + sum;
    }

    /* the quarters in n, what is behind the point in z */
    z = ldexp(z, scale);
    z -= 8.0 * floor(z * 0.125);
    n = (s32)z;
    z -= (f64)n;
    half = 0;
    if (scale > 0) {
        i = whole[last - 1] >> (24 - scale);
        n += i;
        whole[last - 1] -= i << (24 - scale);
        half = whole[last - 1] >> (23 - scale);
    } else if (scale == 0) {
        half = whole[last - 1] >> 23;
    } else if (z >= 0.5) {
        half = 2;
    }

    if (half > 0) {                                         /* above 0.5: 1 less it, from the next quarter */
        n += 1;
        carry = 0;
        for (i = 0; i < last; i++) {
            j = whole[i];
            if (carry == 0) {
                if (j != 0) {
                    carry = 1;
                    whole[i] = 0x1000000 - j;
                }
            } else {
                whole[i] = 0xFFFFFF - j;
            }
        }
        if (scale > 0) {
            switch (scale) {
            case 1:
                whole[last - 1] &= 0x7FFFFF;
                break;
            case 2:
                whole[last - 1] &= 0x3FFFFF;
                break;
            }
        }
        if (half == 2) {
            z = 1.0 - z;
            if (carry != 0) z -= ldexp(1.0, scale);
        }
    }

    if (z == 0.0) {                                         /* nothing left: more digits, if the others are 0 too */
        j = 0;
        for (i = last - 1; i >= first; i--) j |= whole[i];
        if (j == 0) {
            for (k = 1; whole[first - k] == 0; k++) {
            }
            for (i = last + 1; i <= last + k; i++) {
                digits[lastX + i] = (f64)twoOverPi[start + i];
                for (j = 0, sum = 0.0; j <= lastX; j++) sum += x[j] * digits[lastX + i - j];
                product[i] = sum;
            }
            last += k;
            goto again;
        }
    }

    if (z == 0.0) {
        last -= 1;
        scale -= 24;
        while (whole[last] == 0) {
            last--;
            scale -= 24;
        }
    } else {
        z = ldexp(z, -scale);
        if (z >= TWO_24) {
            sum = (f64)(s32)(TWO_MINUS_24 * z);
            whole[last] = (s32)(z - TWO_24 * sum);
            last += 1;
            scale += 24;
            whole[last] = (s32)sum;
        } else {
            whole[last] = (s32)z;
        }
    }

    /* times pi / 2 */
    sum = ldexp(1.0, scale);
    for (i = last; i >= 0; i--) {
        product[i] = sum * (f64)whole[i];
        sum *= TWO_MINUS_24;
    }
    for (i = last; i >= 0; i--) {
        for (sum = 0.0, k = 0; k <= pieces && k <= last - i; k++) sum += kHalfPi[k] * product[i + k];
        parts[last - i] = sum;
    }

    switch (precision) {
    case 0:
        sum = 0.0;
        for (i = last; i >= 0; i--) sum += parts[i];
        rest[0] = half == 0 ? sum : -sum;
        break;
    case 1:
    case 2:
        sum = 0.0;
        for (i = last; i >= 0; i--) sum += parts[i];
        rest[0] = half == 0 ? sum : -sum;
        sum = parts[0] - sum;
        for (i = 1; i <= last; i++) sum += parts[i];
        rest[1] = half == 0 ? sum : -sum;
        break;
    case 3:
        for (i = last; i > 0; i--) {
            sum = parts[i - 1] + parts[i];
            parts[i] += parts[i - 1] - sum;
            parts[i - 1] = sum;
        }
        for (i = last; i > 1; i--) {
            sum = parts[i - 1] + parts[i];
            parts[i] += parts[i - 1] - sum;
            parts[i - 1] = sum;
        }
        for (sum = 0.0, i = last; i >= 2; i--) sum += parts[i];
        if (half == 0) {
            rest[0] = parts[0];
            rest[1] = parts[1];
            rest[2] = sum;
        } else {
            rest[0] = -parts[0];
            rest[1] = -parts[1];
            rest[2] = -sum;
        }
        break;
    }
    return n & 7;
}
