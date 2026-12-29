#ifndef GAME_PAIRSINE_H
#define GAME_PAIRSINE_H

#include "Game/PairMath.h"

/* Two helpers of the effects around Game/PairMath.h; each file that uses them has its own copy, the numbers as well. */

#define PAIR_PI 3.1415937f                  /* the game's */

/* a sine: these times x, x^3, x^5, x^7 and x^9 */
static const f32 kPairSine[6] = {1.0f, -0.16666657f, 0.0083330255f, -0.00019807414f, 2.601887e-6f, 0.0f};

/* Of an angle from minus a half turn to a half turn. */
INLINE void PairSineAndCosine(register f32* to, f32 angle) {
    const register f32* parts = kPairSine;
    f32 pair[2];
    register f32* folded = pair;
#ifdef __MWERKS__
    register f32 first, second, third, x7, x, square, x3, x5, sum, x9;
#endif

    if (angle < -PAIR_PI / 2.0f) {
        pair[0] = -PAIR_PI - angle;
        pair[1] = PAIR_PI / 2.0f + angle;
    } else if (angle < 0.0f) {
        pair[0] = angle;
        pair[1] = PAIR_PI / 2.0f + angle;
    } else if (angle < PAIR_PI / 2.0f) {
        pair[0] = angle;
        pair[1] = PAIR_PI / 2.0f - angle;
    } else {
        pair[0] = PAIR_PI - angle;
        pair[1] = PAIR_PI / 2.0f - angle;
    }
#ifdef __MWERKS__
    asm {
        psq_l x, 0(folded), 0, 0
        psq_l first, 0(parts), 0, 0
        ps_mul square, x, x
        psq_l second, 8(parts), 0, 0
        ps_muls0 sum, x, first
        psq_l third, 16(parts), 1, 0
        ps_mul x3, square, x
        ps_mul x5, x3, square
        ps_madds1 sum, x3, first, sum
        ps_mul x7, x5, square
        ps_madds0 sum, x5, second, sum
        ps_mul x9, x7, square
        ps_madds1 sum, x7, second, sum
        ps_madds0 sum, x9, third, sum
        psq_st sum, 0(to), 0, 0
    }
#else
    {
        s32 i;

        for (i = 0; i < 2; i++) {
            f32 x = pair[i], square = x * x;
            f32 x3 = square * x, x5 = x3 * square, x7 = x5 * square, x9 = x7 * square;

            to[i] = __builtin_fmaf(x9, parts[4], __builtin_fmaf(x7, parts[3], __builtin_fmaf(x5, parts[2], __builtin_fmaf(x3, parts[1], x * parts[0]))));
        }
    }
#endif
}

/* a random place on a ball */
INLINE void PairRandomOnBall(register Vec4* to, register f32 radius) {
    f32 turn[4], rise[4];
    register f32* turnAt = turn;
    register f32* riseAt = rise;
#ifdef __MWERKS__
    register f32 sines, across, up;
#endif

    PairSineAndCosine(turn, PAIR_PI * PairRandomBothWays());
    PairSineAndCosine(rise, PAIR_PI * PairRandomBothWays());
#ifdef __MWERKS__
    asm {
        psq_l sines, 0(turnAt), 0, 0
        psq_l across, 0(riseAt), 0, 0
        ps_merge10 up, sines, sines
        ps_muls0 across, across, sines
        ps_muls0 up, up, radius
        ps_muls0 across, across, radius
        psq_st up, 8(to), 1, 0
        psq_st across, 0(to), 0, 0
    }
#else
    to->z = turn[1] * radius;
    to->x = rise[0] * turn[0] * radius;
    to->y = rise[1] * turn[0] * radius;
#endif
    to->w = 0.0f;
}

#endif
