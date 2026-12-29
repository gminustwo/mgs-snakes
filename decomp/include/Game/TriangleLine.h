#ifndef GAME_TRIANGLELINE_H
#define GAME_TRIANGLELINE_H

#include "Engine/Math.h"

/* Whether a line goes through a triangle (Game/TriangleLine.c); "at" becomes the point in its plane. */
s32 fn_7F33B544(Vec4* at, const Vec4* way, Vec4* corners);                                      /* corners: three */
s32 fn_7F33B6F8(Vec4* at, const Vec4* way, const s16* a, const s16* b, const s16* c);           /* corners as in a model */

#endif
