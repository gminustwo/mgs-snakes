#ifndef GAME_SMOKEPUFFS_H
#define GAME_SMOKEPUFFS_H

#include "Engine/Math.h"

/* Five puffs of smoke that grow and fade for a second, somewhere around this place. */
void* NewSmoke(const Matrix* at);                       /* 7F1D3B04 */
void* fn_7F1D3BDC(const Matrix* at, s32 alpha);         /* as thick as that; NewSmoke has 48 */

#endif
