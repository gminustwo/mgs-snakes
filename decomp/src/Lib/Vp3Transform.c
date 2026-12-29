#include "Lib/Vp3.h"
#include "Runtime/String.h"

/* The inverse cosine transform, by the usual scheme of 8 numbers at a time: first the rows, then the columns. */

/* cos(n * pi / 16) in 1/65536 */
#define C1 64277
#define C2 60547
#define C3 54491
#define C4 46341
#define C5 36410
#define C6 25080
#define C7 12785

#define TIMES(c, x) ((s32)((c) * (x)) >> 16)

/* What the last step stores: a row as it is, a column divided by 16. */
#define ROW(n, sum)     row[n] = (s16)(sum)
#define COLUMN(n, sum)  to[(n) * 8] = (s16)((sum) >> 4)

/* Only the first coefficient: all pixels are the same. */
void Vp3Transform1(s16* values, s16* table, s16* to) {
    s32 i;
    s16 value = (values[0] * table[0] + 15) >> 5;

    for (i = 0; i < 64; i++) {
        to[i] = value;
    }
}

/* The coefficients come in zigzag order. */
#define SCALE(i)    to[kVp3Zigzag[i]] = values[i] * table[i]
#define SCALE4(i)   SCALE(i); SCALE((i) + 1); SCALE((i) + 2); SCALE((i) + 3)
#define SCALE8(i)   SCALE4(i); SCALE4((i) + 4)

static void Scale(s16* table, s16* values, s32* to) {
    SCALE8(0);
    SCALE8(8);
    SCALE8(16);
    SCALE8(24);
    SCALE8(32);
    SCALE8(40);
    SCALE8(48);
    SCALE8(56);
}

void Vp3TransformAll(s16* values, s16* table, s16* pixels) {
    s32 places[64];
    s32* row = places;
    s16* to = pixels;
    s32 a, b, c, d, ac, bd, cc, dd, e, f, g, h, eg, sum, fa, bh, low, high, t, u, i;

    Scale(table, values, row);
    for (i = 0; i < 8; i++) {
        if (row[0] | row[1] | row[2] | row[3] | row[4] | row[5] | row[6] | row[7]) {
            t = C1 * row[1];
            u = C7 * row[7];
            a = (t >> 16) + (u >> 16);
            t = C7 * row[1];
            u = C1 * row[7];
            b = (t >> 16) - (u >> 16);
            t = C3 * row[3];
            u = C5 * row[5];
            c = (t >> 16) + (u >> 16);
            t = C3 * row[5];
            u = C5 * row[3];
            d = (t >> 16) - (u >> 16);
            t = C4 * (a - c);
            ac = t >> 16;
            t = C4 * (b - d);
            bd = t >> 16;
            cc = a + c;
            dd = b + d;
            t = C4 * (row[0] + row[4]);
            e = t >> 16;
            t = C4 * (row[0] - row[4]);
            f = t >> 16;
            t = C2 * row[2];
            u = C6 * row[6];
            g = (t >> 16) + (u >> 16);
            t = C6 * row[2];
            u = C2 * row[6];
            h = (t >> 16) - (u >> 16);
            eg = e - g;
            sum = e + g;
            fa = f + ac;
            bh = bd - h;
            low = f - ac;
            high = bd + h;
            ROW(0, sum + cc);
            ROW(7, sum - cc);
            ROW(1, fa + high);
            ROW(2, fa - high);
            ROW(3, eg + dd);
            ROW(4, eg - dd);
            ROW(5, low + bh);
            ROW(6, low - bh);
        }
        row += 8;
    }
    row = places;
    for (i = 0; i < 8; i++) {
        if (row[0] | row[8] | row[16] | row[24] | row[32] | row[40] | row[48] | row[56]) {
            t = C1 * row[8];
            u = C7 * row[56];
            a = (t >> 16) + (u >> 16);
            t = C7 * row[8];
            u = C1 * row[56];
            b = (t >> 16) - (u >> 16);
            t = C3 * row[24];
            u = C5 * row[40];
            c = (t >> 16) + (u >> 16);
            t = C3 * row[40];
            u = C5 * row[24];
            d = (t >> 16) - (u >> 16);
            t = C4 * (a - c);
            ac = t >> 16;
            t = C4 * (b - d);
            bd = t >> 16;
            cc = a + c;
            dd = b + d;
            t = C4 * (row[0] + row[32]);
            e = t >> 16;
            t = C4 * (row[0] - row[32]);
            f = t >> 16;
            t = C2 * row[16];
            u = C6 * row[48];
            g = (t >> 16) + (u >> 16);
            t = C6 * row[16];
            u = C2 * row[48];
            h = (t >> 16) - (u >> 16);
            eg = e - g;
            sum = e + g;
            fa = f + ac;
            bh = bd - h;
            low = f - ac;
            high = bd + h;
            COLUMN(0, sum + 8 + cc);
            COLUMN(7, sum + 8 - cc);
            COLUMN(1, fa + 8 + high);
            COLUMN(2, fa + 8 - high);
            COLUMN(3, eg + 8 + dd);
            COLUMN(4, eg + 8 - dd);
            COLUMN(5, low + 8 + bh);
            COLUMN(6, low + 8 - bh);
        } else {
            to[0] = 0;
            to[56] = 0;
            to[8] = 0;
            to[16] = 0;
            to[24] = 0;
            to[32] = 0;
            to[40] = 0;
            to[48] = 0;
        }
        row++;
        to++;
    }
}

static void Scale11(s16* table, s16* values, s32* to) {
    memset(to, 0, 0x80);
    SCALE8(0);
    SCALE(8);
    SCALE(9);
    SCALE(10);
}

void Vp3Transform10(s16* values, s16* table, s16* pixels) {
    s32 places[64];
    s32* row = places;
    s32 c, a;
    s16* to = pixels;
    s32 b, d, ac, bd, cc, e, g, sum, h, dd, eg, fa, bh, low, high, t, i;

    Scale11(table, values, row);
    for (i = 0; i < 4; i++) {
        if (row[0] | row[1] | row[2] | row[3]) {
            t = C1 * row[1];
            t >>= 16;
            a = t;
            t = C7 * row[1];
            t >>= 16;
            b = t;
            t = C3 * row[3];
            t >>= 16;
            c = t;
            d = -TIMES(C5, row[3]);
            ac = TIMES(C4, a - c);
            t = C4 * (b - d);
            t >>= 16;
            bd = t;
            cc = a + c;
            dd = b + d;
            t = C4 * row[0];
            t >>= 16;
            e = t;
            t = C2 * row[2];
            t >>= 16;
            g = t;
            t = C6 * row[2];
            eg = e - g;
            sum = e + g;
            fa = e + ac;
            t >>= 16;
            h = t;
            bh = bd - h;
            low = e - ac;
            high = bd + h;
            ROW(0, sum + cc);
            ROW(7, sum - cc);
            ROW(1, fa + high);
            ROW(2, fa - high);
            ROW(3, eg + dd);
            ROW(4, eg - dd);
            ROW(5, low + bh);
            ROW(6, low - bh);
        }
        row += 8;
    }
    row = places;
    for (i = 0; i < 8; i++) {
        if (row[0] | row[8] | row[16] | row[24]) {
            t = C1 * row[8];
            t >>= 16;
            a = t;
            t = C7 * row[8];
            t >>= 16;
            b = t;
            t = C3 * row[24];
            t >>= 16;
            c = t;
            d = -TIMES(C5, row[24]);
            ac = TIMES(C4, a - c);
            t = C4 * (b - d);
            t >>= 16;
            bd = t;
            cc = a + c;
            dd = b + d;
            t = C4 * row[0];
            t >>= 16;
            e = t;
            t = C2 * row[16];
            t >>= 16;
            g = t;
            t = C6 * row[16];
            eg = e - g;
            sum = e + g;
            fa = e + ac;
            t >>= 16;
            h = t;
            bh = bd - h;
            low = e - ac;
            high = bd + h;
            COLUMN(0, sum + 8 + cc);
            COLUMN(7, sum + 8 - cc);
            COLUMN(1, fa + 8 + high);
            COLUMN(2, fa + 8 - high);
            COLUMN(3, eg + 8 + dd);
            COLUMN(4, eg + 8 - dd);
            COLUMN(5, low + 8 + bh);
            COLUMN(6, low + 8 - bh);
        } else {
            to[0] = 0;
            to[56] = 0;
            to[8] = 0;
            to[16] = 0;
            to[24] = 0;
            to[32] = 0;
            to[40] = 0;
            to[48] = 0;
        }
        row++;
        to++;
    }
}

static void Scale7(s16* table, s16* values, s32* to) {
    memset(to, 0, 0x80);
    SCALE4(0);
    SCALE(4);
    SCALE(5);
    SCALE(6);
}

void Vp3Transform7(s16* values, s16* table, s16* pixels) {
    s32 sum, low, eg;
    s32 places[64];
    s32 t;
    s32* row = places;
    s16* to = pixels;
    s32 a, b, ac, bd, i, e, g, fa, high, h, bh;

    Scale7(table, values, row);
    for (i = 0; i < 3; i++) {
        if (row[0] | row[1] | row[2]) {
            t = C1 * row[1];
            t >>= 16;
            a = t;
            t = C7 * row[1];
            t >>= 16;
            b = t;
            t = C4 * a;
            t >>= 16;
            ac = t;
            t = C4 * b;
            t >>= 16;
            bd = t;
            e = TIMES(C4, row[0]);
            t = C2 * row[2];
            t >>= 16;
            g = t;
            t = C6 * row[2];
            eg = e - g;
            sum = e + g;
            fa = e + ac;
            t >>= 16;
            h = t;
            bh = bd - h;
            low = e - ac;
            high = bd + h;
            ROW(0, sum + a);
            ROW(7, sum - a);
            ROW(1, fa + high);
            ROW(2, fa - high);
            ROW(3, eg + b);
            ROW(4, eg - b);
            ROW(5, low + bh);
            ROW(6, low - bh);
        }
        row += 8;
    }
    row = places;
    for (i = 0; i < 8; i++) {
        if (row[0] | row[8] | row[16]) {
            t = C1 * row[8];
            t >>= 16;
            a = t;
            t = C7 * row[8];
            t >>= 16;
            b = t;
            t = C4 * a;
            t >>= 16;
            ac = t;
            t = C4 * b;
            t >>= 16;
            bd = t;
            t = C4 * row[0];
            t >>= 16;
            e = t;
            t = C2 * row[16];
            t >>= 16;
            g = t;
            t = C6 * row[16];
            eg = e - g;
            sum = e + g;
            fa = e + ac;
            t >>= 16;
            h = t;
            bh = bd - h;
            low = e - ac;
            high = bd + h;
            COLUMN(0, sum + 8 + a);
            COLUMN(7, sum + 8 - a);
            COLUMN(1, fa + 8 + high);
            COLUMN(2, fa + 8 - high);
            COLUMN(3, eg + 8 + b);
            COLUMN(4, eg + 8 - b);
            COLUMN(5, low + 8 + bh);
            COLUMN(6, low + 8 - bh);
        } else {
            to[0] = 0;
            to[56] = 0;
            to[8] = 0;
            to[16] = 0;
            to[24] = 0;
            to[32] = 0;
            to[40] = 0;
            to[48] = 0;
        }
        row++;
        to++;
    }
}

static void Scale4(s16* table, s16* values, s32* to) {
    memset(to, 0, 0x80);
    SCALE4(0);
}

/* In the rows p is the even half of the sum and q the odd one, in the columns the other way round. */
void Vp3Transform4(s16* values, s16* table, s16* pixels) {
    s32 places[64];
    s32* row = places;
    s32 p, q, b, u, ac, bd, i;
    s16* to = pixels;
    s32 t, fa, low;

    Scale4(table, values, row);
    for (i = 0; i < 2; i++) {
        if (row[0] | row[1]) {
            t = C1 * row[1];
            t >>= 16;
            q = t;
            t = C7 * row[1];
            t >>= 16;
            b = t;
            t = C4 * q;
            t >>= 16;
            ac = t;
            t = C4 * b;
            t >>= 16;
            bd = t;
            t = C4 * row[0];
            p = t >> 16;
            fa = p + ac;
            low = p - ac;
            ROW(0, p + q);
            ROW(7, p - q);
            ROW(1, fa + bd);
            ROW(2, fa - bd);
            ROW(3, p + b);
            ROW(4, p - b);
            ROW(5, low + bd);
            ROW(6, low - bd);
        }
        row += 8;
    }
    row = places;
    for (i = 0; i < 8; i++) {
        if (row[0] | row[8]) {
            t = C1 * row[8];
            p = t >> 16;
            t = C7 * row[8];
            t >>= 16;
            b = t;
            u = C4 * p;
            u >>= 16;
            ac = u;
            t = C4 * b;
            bd = t >> 16;
            u = C4 * row[0];
            q = u >> 16;
            fa = q + ac;
            low = q - ac;
            COLUMN(0, q + 8 + p);
            COLUMN(7, q + 8 - p);
            COLUMN(1, fa + 8 + bd);
            COLUMN(2, fa + 8 - bd);
            COLUMN(3, q + 8 + b);
            COLUMN(4, q + 8 - b);
            COLUMN(5, low + 8 + bd);
            COLUMN(6, low + 8 - bd);
        } else {
            to[0] = 0;
            to[56] = 0;
            to[8] = 0;
            to[16] = 0;
            to[24] = 0;
            to[32] = 0;
            to[40] = 0;
            to[48] = 0;
        }
        row++;
        to++;
    }
}
