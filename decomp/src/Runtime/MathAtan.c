#include "Runtime/DoubleBits.h"
#include "Runtime/Math.h"

#define HUGE 1.0e300

/* The arcs of 0.5, 1, 1.5 and infinity, and what those doubles lack */
static const f64 kArc[4] = {4.63647609000806093515e-01, 7.85398163397448278999e-01, 9.82793723247329054082e-01,
                            1.57079632679489655800e+00};
static const f64 kArcRest[4] = {2.26987774529616870924e-17, 3.06161699786838301793e-17, 1.39033110312309984516e-17,
                                6.12323399573676603587e-17};
/* The factors of the series, close to 1/3, -1/5, 1/7 ... */
static const f64 kFactors[11] = {
    3.33333333333329318027e-01,  -1.99999999998764832476e-01, 1.42857142725034663711e-01,  -1.11111104054623557880e-01,
    9.09088713343650656196e-02,  -7.69187620504482999495e-02, 6.66107313738753120669e-02,  -5.83357013379057348645e-02,
    4.97687799461593236017e-02,  -3.65315727442169155270e-02, 1.62858201153657823623e-02,
};

f64 atan(f64 x) {
    f64 fourth, even, odd, square;
    s32 at, size, high;

    high = HIGH(x);
    size = high & ALL_BUT_SIGN;
    if (size >= 0x44100000) {                               /* 2 to the power 66 and more */
        if (size > INFINITE_HIGH || (size == INFINITE_HIGH && LOW(x) != 0)) return x + x;
        if (high > 0) return kArc[3] + kArcRest[3];
        return -kArc[3] - kArcRest[3];
    }
    if (size < 0x3FDC0000) {                                /* 7 / 16 */
        if (size < 0x3E200000) {                            /* below 2 to the power -29 */
            if (HUGE + x > 1.0) return x;
        }
        at = -1;
    } else {
        x = __fabs(x);
        if (size < 0x3FF30000) {                            /* 19 / 16 */
            if (size < 0x3FE60000) {                        /* 11 / 16 */
                at = 0;
                x = (2.0 * x - 1.0) / (2.0 + x);
            } else {
                at = 1;
                x = (x - 1.0) / (x + 1.0);
            }
        } else {
            if (size < 0x40038000) {                        /* 39 / 16 */
                at = 2;
                x = (x - 1.5) / (1.0 + 1.5 * x);
            } else {
                at = 3;
                x = -1.0 / x;
            }
        }
    }

    square = x * x;
    fourth = square * square;
    even = square * (kFactors[0] + fourth * (kFactors[2] + fourth * (kFactors[4] + fourth * (kFactors[6] + fourth * (kFactors[8] + fourth * kFactors[10])))));
    odd = fourth * (kFactors[1] + fourth * (kFactors[3] + fourth * (kFactors[5] + fourth * (kFactors[7] + fourth * kFactors[9]))));
    if (at < 0) {
        return x - x * (even + odd);
    } else {
        square = kArc[at] - ((x * (even + odd) - kArcRest[at]) - x);
        return high < 0 ? -square : square;
    }
}
