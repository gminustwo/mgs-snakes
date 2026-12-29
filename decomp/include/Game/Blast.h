#ifndef GAME_BLAST_H
#define GAME_BLAST_H

#include "Engine/Math.h"

/* A blast: smoke and trails of it, a flash over the whole picture, and the pad and the picture shake. quiet: 1: game status 0x20 stays as it is. */
void* NewBlast(Vec4* place, s32 quiet);                             /* 7F1EC308 */
void* NewBlastTimed(Vec4* place, s32 quiet, s32 frames);            /* 7F1EC3DC  how long the flash lasts, and a brighter one */

#endif
