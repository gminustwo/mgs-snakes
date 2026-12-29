#ifndef ENGINE_VIEWCLEAR_H
#define ENGINE_VIEWCLEAR_H

#include "Engine/Channel.h"
#include "Engine/DisplayLists.h"
#include "Sdk/GX.h"

extern s32 gShowAllMaps;            /* 1: objects are drawn whatever their map */

void SetCameraLookAt(Channel* channel, Vec4* eye, Vec4* target, f32 zoom);      /* eye->w: the camera's roll */
void ChannelPassClear(Channel* channel, s32 buffer);                            /* sets the part of the screen as well */
void ScreenClear(s32 width, s32 height, s32 x, s32 y, s32 mode);                /* only mode is used. 2: depth and alpha only */
void ChannelShowGroups(s32 channel, s32 groups);                                /* adds to the maps that it shows */
void MapsShowAll(void);
void MapsShowSome(void);

#endif
