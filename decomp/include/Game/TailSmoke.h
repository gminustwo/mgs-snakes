#ifndef GAME_TAILSMOKE_H
#define GAME_TAILSMOKE_H

#include "Engine/Math.h"

/* A trail of smoke behind something that flies: "at" is the matrix it hangs on, "offset" where the smoke comes out, seen from there. It
 * comes for that many frames; size: how big a puff may be when it begins. */
void* NewTailSmoke(Matrix* at, Vec4* offset, s32 frames, f32 size);     /* 7F26C10C */

#endif
