#ifndef RUNTIME_DECIMAL_H
#define RUNTIME_DECIMAL_H

#include "types.h"

/* A number in decimal digits, as the C library's formatted output works with it. */

typedef struct DecimalForm {
    char mStyle;                    /* 0: mDigits counts all digits */
    char x1_;
    s16 mDigits;
} DecimalForm;
CHECK_SIZEOF(DecimalForm, 4);

typedef struct Decimal {            /* the digits as a whole number, times 10 to the power mExponent */
    char mSign;                     /* 0x0  1: negative */
    char x1_;
    s16 mExponent;                  /* 0x2 */
    u8 mLength;                     /* 0x4 */
    u8 mDigits[36];                 /* 0x5  characters or, while it calculates, numbers; "I" for infinity, "N" for what is not a number */
    u8 x29_;
} Decimal;
CHECK_OFFSETOF(Decimal, mDigits, 5);
CHECK_SIZEOF(Decimal, 0x2A);

void fn_8000F5CC(const DecimalForm* form, f64 number, Decimal* out);

#endif
