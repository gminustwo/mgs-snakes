#ifndef ENGINE_BYTEORDER_H
#define ENGINE_BYTEORDER_H

#include "types.h"

/* Each returns the size of the number it turned around. */
s32 ByteOrderFix(void* p, s32 size);
s32 ByteOrderFix4(void* p);
s32 ByteOrderFixS16(void* p);
s32 ByteOrderFixS32(void* p);
s32 ByteOrderSet(s32 order);        /* the first byte of a 16-bit 1 in the files; returns the one before */

#endif
