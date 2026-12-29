#include "Runtime/DoubleBits.h"
#include "Sdk/MTX.h"

/* The library's sqrtf: three of Newton's steps from the processor's estimate of 1 / root. */
static inline f32 RootFloat(f32 x) {
    volatile f32 root;

    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);

        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        root = (f32)(x * guess);
        return root;
    }
    return x;
}

/* The quaternion of a turn. When w would be small, the largest of the others is worked out first. */
void C_QUATMtx(Vec4* to, Mtx from) {
    s32 next[3] = {1, 2, 0};
    f32 whole, root;
    f32 parts[3];
    s32 i, j, k;

    whole = from[0][0] + from[1][1] + from[2][2];
    if (whole > 0.0f) {
        root = RootFloat(whole + 1.0f);
        to->w = root * 0.5f;
        root = 0.5f / root;
        to->x = (from[2][1] - from[1][2]) * root;
        to->y = (from[0][2] - from[2][0]) * root;
        to->z = (from[1][0] - from[0][1]) * root;
    } else {
        i = 0;
        if (from[1][1] > from[0][0]) i = 1;
        if (from[2][2] > from[i][i]) i = 2;
        j = next[i];
        k = next[j];
        root = RootFloat(from[i][i] - (from[j][j] + from[k][k]) + 1.0f);
        parts[i] = root * 0.5f;
        if (root != 0.0f) root = 0.5f / root;
        to->w = (from[k][j] - from[j][k]) * root;
        parts[j] = (from[i][j] + from[j][i]) * root;
        parts[k] = (from[i][k] + from[k][i]) * root;
        to->x = parts[0];
        to->y = parts[1];
        to->z = parts[2];
    }
}
