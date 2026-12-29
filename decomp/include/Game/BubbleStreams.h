#ifndef GAME_BUBBLESTREAMS_H
#define GAME_BUBBLESTREAMS_H

#include "Engine/Math.h"

/* 7F35C618  bubbles behind count moving things under water (Game/BubbleStreams.c). places: where they are, looked at in every frame; frames:
 * how long each of them goes on leaving bubbles, counted down by the caller, 0: none. r7 isn't used. blocks: of 16 bubbles for each; each: new
 * ones in a frame. */
void* NewBubbleStreams(s32 name, Vec4* places, s16* frames, s32 count, s32 r7, s32 blocks, s32 each);

#endif
