#ifndef RUNTIME_DOUBLEBITS_H
#define RUNTIME_DOUBLEBITS_H

#include "types.h"

/* For the library's math functions, which work on the two halves of a double: sign, 11 bits of exponent (1023 is 2 to the power 0) and
   the upper 20 bits of the fraction in the first, the lower 32 in the second. Compared as integers, the first halves of positive numbers
   are in the order of the numbers. */
#define HIGH(x) (*(s32*)&(x))
#define LOW(x) (*((s32*)&(x) + 1))
#define ULOW(x) (*((u32*)&(x) + 1))

#define SIGN_BIT 0x80000000
#define ALL_BUT_SIGN 0x7FFFFFFF
#define INFINITE_HIGH 0x7FF00000            /* infinity, above it what is not a number */
#define ONE_HIGH 0x3FF00000
#define FRACTION_HIGH 0x000FFFFF

extern const s32 __float_nan[];             /* 8027DDD0  a float that is not a number */
extern const s32 __float_huge[];            /* 8027DDD4  infinity */
#define NOT_A_NUMBER (*(const f32*)__float_nan)
#define INFINITE (*(const f32*)__float_huge)

#ifndef __MWERKS__
#define __frsqrte __builtin_ppc_frsqrte
#endif

/* The library's fabs, a function of its own: with __fabs directly pow gets other registers. */
static inline f64 Size(f64 x) { return __fabs(x); }

/* The library's square root: four steps of Newton's from the processor's estimate of 1 / root. */
static inline f64 SquareRoot(f64 x) {
    if (x > 0.0) {
        f64 guess = __frsqrte(x);

        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        return x * guess;
    } else if (x == 0.0) {
        return 0.0;
    } else if (x) {
        return NOT_A_NUMBER;
    }
    return INFINITE;
}

#endif
