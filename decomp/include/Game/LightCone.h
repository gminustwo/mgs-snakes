#ifndef GAME_LIGHTCONE_H
#define GAME_LIGHTCONE_H

#include "Engine/Math.h"

/* An actor: the light in the air in front of a lamp. name: for messages that switch it; parent: what it hangs on, or NULL: then it
 * looks to a place. rise: mm a sprite; isHidden: a number of its owner's, or NULL. */
void* NewLightCone(s32 name, s32 maps, Matrix* parent, Vec4* place, Vec4* to, f32 rise, s32 length, s32 lastSize, s32 shown, s32 size,
                   s32 alpha, s32 byView, s32* isHidden);           /* 7F1EFA70 */

#endif
