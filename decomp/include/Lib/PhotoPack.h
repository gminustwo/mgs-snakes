#ifndef LIB_PHOTOPACK_H
#define LIB_PHOTOPACK_H

#include "types.h"

/* Packs a photo into size bytes, as a wavelet picture (Lib/WaveCoder.h). */
void PhotoPack(u8* pixels, s32 width, s32 height, u8* to, s32 size);        /* 7F42757C */

#endif
