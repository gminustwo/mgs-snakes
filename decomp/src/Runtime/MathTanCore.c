#include "Runtime/DoubleBits.h"
#include "Runtime/MathParts.h"

#define QUARTER_PI 7.85398163397448278999e-01
#define QUARTER_PI_REST 3.06161699786838301793e-17          /* what QUARTER_PI lacks */

/* The factors of x^3, x^5 ... x^27: close to 1/3, 2/15, 17/315 ... */
static const f64 kFactors[13] = {
    3.33333333333334091986e-01, 1.33333333333201242699e-01,  5.39682539762260521377e-02, 2.18694882948595424599e-02,
    8.86323982359930005737e-03, 3.59207910759131235356e-03,  1.45620945432529025516e-03, 5.88041240820264096874e-04,
    2.46463134818469906812e-04, 7.81794442939557092300e-05,  7.14072491382608190305e-05, -1.85586374855275456654e-05,
    2.59073051863633712884e-05,
};

f64 TanCore(f64 x, f64 tail, s32 kind) {
    f64 square, r, v, w, s;
    s32 size, high;

    high = HIGH(x);
    size = high & ALL_BUT_SIGN;
    if (size < 0x3E300000) {                                /* below 2 to the power -28 */
        if ((s32)x == 0) {
            if (((size | LOW(x)) | (kind + 1)) == 0) return 1.0 / Size(x);
            return kind == 1 ? x : -1.0 / x;
        }
    }
    if (size >= 0x3FE59428) {                               /* 0.6744: from the angle that is left to pi / 4 */
        if (high < 0) {
            x = -x;
            tail = -tail;
        }
        square = QUARTER_PI - x;
        w = QUARTER_PI_REST - tail;
        x = square + w;
        tail = 0.0;
    }
    square = x * x;
    w = square * square;
    r = kFactors[1] + w * (kFactors[3] + w * (kFactors[5] + w * (kFactors[7] + w * (kFactors[9] + w * kFactors[11]))));
    v = square * (kFactors[2] + w * (kFactors[4] + w * (kFactors[6] + w * (kFactors[8] + w * (kFactors[10] + w * kFactors[12])))));
    s = square * x;
    r = tail + square * (s * (r + v) + tail);
    r += kFactors[0] * s;
    w = x + r;
    if (size >= 0x3FE59428) {
        v = (f64)kind;
        return (f64)(1 - ((high >> 30) & 2)) * (v - 2.0 * (x - (w * w / (w + v) - r)));
    }
    if (kind == 1) {
        return w;
    } else {                                                /* -1 / (x + r), more exactly than by one division */
        f64 inverse, top;

        square = w;
        LOW(square) = 0;
        v = r - (square - x);
        top = inverse = -1.0 / w;
        LOW(top) = 0;
        s = 1.0 + top * square;
        return top + inverse * (s + top * v);
    }
}
