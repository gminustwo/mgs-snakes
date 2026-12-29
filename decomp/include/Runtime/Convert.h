#ifndef RUNTIME_CONVERT_H
#define RUNTIME_CONVERT_H

#include "types.h"

/* A float made a u32. The game's compiler calls __cvt_fp2unsigned for it by itself: 0 for what is below 0, 0xFFFFFFFF for what is too
   much or no number. C leaves both open, and clang does something else: it has to call the function by its name. */
#ifdef __MWERKS__
#define TO_U32(x) ((u32)(x))
#else
u32 __cvt_fp2unsigned(f64 x);
#define TO_U32(x) __cvt_fp2unsigned(x)
#endif

#endif
