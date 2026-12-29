#ifndef GAME_CHANNELTEXTURES_H
#define GAME_CHANNELTEXTURES_H

#include "types.h"

enum { kDrawnChannels = 4 };

extern s32 gChannelMaps[kDrawnChannels];            /* 805568E4  bits of the maps that each shows */

void ChannelSetMaps(s32 channel, s32 maps);         /* 7F013550  from the next MapsShow on */
void UnusedClear(void);                             /* 7F013564 */

#endif
