#ifndef RUNTIME_TRKVECTORS_H
#define RUNTIME_TRKVECTORS_H

#include "types.h"

/* What the debugger's stub needs at a fixed place, at the program's very start: 80003100 up to 800050B4. The block at 80003154 is copied
   over the processor's exception vectors: a text, a jump to fn_80005088 at +0x100, and at +0xNN00 what exception NN00 runs. */
void* fn_80003100(void* at, s32 value, u32 size);           /* memset */
void* fn_80003130(void* to, const void* from, u32 size);    /* memcpy, forward only */
void fn_80003154(void);                                     /* the block of vectors: data, not to be called */
void fn_80005088(void);                                     /* starts the console anew */

#endif
