#ifndef GAME_RISINGBUBBLES_H
#define GAME_RISINGBUBBLES_H

#include "Engine/Math.h"

/* 32 bubbles that something leaves behind under water: they slow down and rise to the surface. way: how far it moved in this frame.
   kind 1: another picture and color. slot, or NULL: gets the actor, and NULL when it ends. */
void* NewRisingBubbles(Vec4* at, Vec4* way, s32 frames, s32 kind, void** slot);     /* 7F1D766C */

#endif
