#include "Runtime/DoubleBits.h"
#include "Runtime/Math.h"
#include "Runtime/MathParts.h"
#include "Runtime/String.h"

#define HUGE 1.0e300
#define TINY 1.0e-300
enum { kOutOfRange = 0x21 };                                /* errno: no result for this argument */

/* The logarithm is worked out around the closer one of two numbers. */
static const f64 kNear[2] = {1.0, 1.5};
static const f64 kLogHigh[2] = {0.0, 5.84962487220764160156e-01};   /* their logarithms of base 2 ... */
static const f64 kLogLow[2] = {0.0, 1.35003920212974897128e-08};    /* ... and what those lack */

/* Constants with names, not #defines: the compiler joins multiplication and addition in another order for them. */
/* The series of the logarithm: 3/5, 3/7, 3/9 ... */
static const f64 L1 = 5.99999999999994648725e-01;
static const f64 L2 = 4.28571428578550184252e-01;
static const f64 L3 = 3.33333329818377432918e-01;
static const f64 L4 = 2.72728123808534006489e-01;
static const f64 L5 = 2.30660745775561754067e-01;
static const f64 L6 = 2.06975017800338417784e-01;
/* The one of e to the power x */
static const f64 P1 = 1.66666666666666019037e-01;
static const f64 P2 = -2.77777777770155933842e-03;
static const f64 P3 = 6.61375632143793436117e-05;
static const f64 P4 = -1.65339022054652515390e-06;
static const f64 P5 = 4.13813679705723846039e-08;

static const f64 LOG_2 = 6.93147180559945286227e-01;                    /* the natural logarithm of 2, */
static const f64 LOG_2_HIGH = 6.93147182464599609375e-01;               /* its upper bits */
static const f64 LOG_2_LOW = -1.90465429995776804525e-09;               /* and the rest */
static const f64 TWO_THIRDS_LOG = 9.61796693925975554329e-01;           /* 2 / (3 LOG_2) */
static const f64 TWO_THIRDS_LOG_HIGH = 9.61796700954437255859e-01;
static const f64 TWO_THIRDS_LOG_LOW = -7.02846165095275826516e-09;
static const f64 ONE_LOG = 1.44269504088896338700e+00;                  /* 1 / LOG_2 */
static const f64 ONE_LOG_HIGH = 1.44269502162933349609e+00;
static const f64 ONE_LOG_LOW = 1.92596299112661746887e-08;
static const f64 OVER_1024 = 8.0085662595372944372e-17;                 /* how far below 1024 results still are that round up to it */

/* x to the power y: 2 to the power of y times the logarithm of x, both in two doubles */
f64 PowCore(f64 x, f64 y) {
    f64 z, ax, zHigh, zLow, pHigh, pLow;
    f64 yTop, logTop, logRest, r, sign, t, u, v, w;
    s32 i, j, k, whole, n, positive;
    s32 xHigh, yHigh, xSize, ySize;
    u32 xLow, yLow;

    xHigh = HIGH(x);
    xLow = LOW(x);
    yHigh = HIGH(y);
    yLow = LOW(y);
    xSize = xHigh & ALL_BUT_SIGN;
    ySize = yHigh & ALL_BUT_SIGN;

    if ((ySize | yLow) == 0) return 1.0;
    if (xSize > INFINITE_HIGH || (xSize == INFINITE_HIGH && xLow != 0) || ySize > INFINITE_HIGH || (ySize == INFINITE_HIGH && yLow != 0)) {
        return x + y;
    }

    /* For a negative x: is y a whole number? 1: odd, 2: even */
    whole = 0;
    if (xHigh < 0) {
        if (ySize >= 0x43400000) {                          /* 2 to the power 53 and more */
            whole = 2;
        } else if (ySize >= ONE_HIGH) {
            k = (ySize >> 20) - 1023;
            if (k > 20) {
                j = yLow >> (52 - k);
                if ((j << (52 - k)) == yLow) whole = 2 - (j & 1);
            } else if (yLow == 0) {
                j = ySize >> (20 - k);
                if ((j << (20 - k)) == ySize) whole = 2 - (j & 1);
            }
        }
    }

    if (yLow == 0) {
        if (ySize == INFINITE_HIGH) {
            if (((xSize - ONE_HIGH) | xLow) == 0) {
                return y - y;
            } else if (xSize >= ONE_HIGH) {
                return yHigh >= 0 ? y : 0.0;
            } else {
                return yHigh < 0 ? -y : 0.0;
            }
        }
        if (ySize == ONE_HIGH) {
            if (yHigh < 0) return 1.0 / x;
            return x;
        }
        if (yHigh == 0x40000000) return x * x;              /* 2 */
        if (yHigh == 0x3FE00000) {                          /* 0.5 */
            if (xHigh >= 0) return SquareRoot(x);
        }
    }

    ax = Size(x);
    if (xLow == 0) {
        if (xSize == INFINITE_HIGH || xSize == 0 || xSize == ONE_HIGH) {
            z = ax;
            if (yHigh < 0) z = 1.0 / z;
            if (xHigh < 0) {
                if (((xSize - ONE_HIGH) | whole) == 0) {
                    z = (z - z) / (z - z);
                } else if (whole == 1) {
                    z = -z;
                }
            }
            return z;
        }
    }

    positive = (xHigh >> 31) + 1;
    if ((positive | whole) == 0) {
        lbl_8027DFB8 = kOutOfRange;
        return NOT_A_NUMBER;
    }

    if (ySize > 0x41E00000) {                               /* above 2 to the power 31 */
        if (ySize > 0x43F00000) {
            if (xSize <= 0x3FEFFFFF) return yHigh < 0 ? HUGE * HUGE : TINY * TINY;
            if (xSize >= ONE_HIGH) return yHigh > 0 ? HUGE * HUGE : TINY * TINY;
        }
        if (xSize < 0x3FEFFFFF) return yHigh < 0 ? HUGE * HUGE : TINY * TINY;
        if (xSize > ONE_HIGH) return yHigh > 0 ? HUGE * HUGE : TINY * TINY;
        /* x is almost 1: a short series */
        t = x - 1.0;
        w = (t * t) * (0.5 - t * (0.3333333333333333333333 - t * 0.25));
        u = ONE_LOG_HIGH * t;
        v = t * ONE_LOG_LOW - w * ONE_LOG;
        logTop = u + v;
        LOW(logTop) = 0;
        logRest = v - (logTop - u);
    } else {
        f64 square, s, sHigh, sLow, tHigh, tLow;

        n = 0;
        if (xSize < 0x100000) {                             /* too small for a leading 1 */
            ax *= 9007199254740992.0;                       /* 2 to the power 53 */
            n -= 53;
            xSize = HIGH(ax);
        }
        n += (xSize >> 20) - 1023;
        j = xSize & FRACTION_HIGH;
        xSize = j | ONE_HIGH;
        if (j <= 0x3988E) {                                 /* the root of 1.5 */
            k = 0;
        } else if (j < 0xBB67A) {                           /* the root of 3 */
            k = 1;
        } else {
            k = 0;
            n += 1;
            xSize -= 0x100000;
        }
        HIGH(ax) = xSize;

        /* s = (ax - near) / (ax + near) */
        u = ax - kNear[k];
        v = 1.0 / (ax + kNear[k]);
        s = u * v;
        sHigh = s;
        LOW(sHigh) = 0;
        tHigh = 0.0;
        HIGH(tHigh) = ((xSize >> 1) | 0x20000000) + 0x80000 + (k << 18);
        tLow = ax - (tHigh - kNear[k]);
        sLow = v * ((u - sHigh * tHigh) - sHigh * tLow);

        square = s * s;
        r = square * square * (L1 + square * (L2 + square * (L3 + square * (L4 + square * (L5 + square * L6)))));
        r += sLow * (sHigh + s);
        square = sHigh * sHigh;
        tHigh = 3.0 + square + r;
        LOW(tHigh) = 0;
        tLow = r - ((tHigh - 3.0) - square);
        u = sHigh * tHigh;
        v = sLow * tHigh + tLow * s;
        pHigh = u + v;
        LOW(pHigh) = 0;
        pLow = v - (pHigh - u);
        zHigh = TWO_THIRDS_LOG_HIGH * pHigh;
        zLow = TWO_THIRDS_LOG_LOW * pHigh + pLow * TWO_THIRDS_LOG + kLogLow[k];
        t = (f64)n;
        logTop = ((zHigh + zLow) + kLogHigh[k]) + t;
        LOW(logTop) = 0;
        logRest = zLow - (((logTop - t) - kLogHigh[k]) - zHigh);
    }

    sign = 1.0;
    if ((positive | (whole - 1)) == 0) sign = -1.0;

    /* times y */
    yTop = y;
    LOW(yTop) = 0;
    pLow = (y - yTop) * logTop + y * logRest;
    pHigh = yTop * logTop;
    z = pLow + pHigh;
    j = HIGH(z);
    i = LOW(z);
    if (j >= 0x40900000) {                                  /* 1024: the result is too large */
        if (((j - 0x40900000) | i) != 0) {
            return sign * HUGE * HUGE;
        } else if (pLow + OVER_1024 > z - pHigh) {
            return sign * HUGE * HUGE;
        }
    } else if ((j & ALL_BUT_SIGN) >= 0x4090CC00) {          /* -1075: too small */
        if (((j - 0xC090CC00) | i) != 0) {
            return sign * TINY * TINY;
        } else if (pLow <= z - pHigh) {
            return sign * TINY * TINY;
        }
    }

    /* 2 to the power (pHigh + pLow): the whole part in n */
    i = j & ALL_BUT_SIGN;
    k = (i >> 20) - 1023;
    n = 0;
    if (i > 0x3FE00000) {                                   /* 0.5 */
        n = j + (0x100000 >> (k + 1));
        k = ((n & ALL_BUT_SIGN) >> 20) - 1023;
        t = 0.0;
        HIGH(t) = n & ~(FRACTION_HIGH >> k);
        n = ((n & FRACTION_HIGH) | 0x100000) >> (20 - k);
        if (j < 0) n = -n;
        pHigh -= t;
    }
    t = pLow + pHigh;
    LOW(t) = 0;
    u = t * LOG_2_HIGH;
    v = (pLow - (t - pHigh)) * LOG_2 + t * LOG_2_LOW;
    z = u + v;
    w = v - (z - u);
    t = z * z;
    logTop = z - t * (P1 + t * (P2 + t * (P3 + t * (P4 + t * P5))));
    r = (z * logTop) / (logTop - 2.0) - (w + z * w);
    z = 1.0 - (r - z);
    j = HIGH(z);
    j += n << 20;
    if ((j >> 20) <= 0) {                                   /* too small for a leading 1 */
        z = ldexp(z, n);
    } else {
        HIGH(z) += n << 20;
    }
    return sign * z;
}
