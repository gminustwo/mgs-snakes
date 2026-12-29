#ifndef GAME_SCENEPANEL_H
#define GAME_SCENEPANEL_H

#include "Engine/Actor.h"
#include "Engine/Math.h"

/* Flat pictures that stand in a cutscene's room: a corner is at the matrix's place, the width goes along its z and the height along its x.
   The message 0x8000 gives them another matrix. */
void* NewScenePanel(const Matrix* at, s32 width, s32 height, s32 texture);      /* 7F1B0D44 */
void* NewPanelSource(const Matrix* at);                     /* 7F1B0ED0  makes one when it is told to */
/* 7F1B1AE8  a picture that drifts across its panel; where to is chosen anew every so many frames. color: 0 to 255, alpha to 128.
   repeat: how many times the picture fits. */
void* NewDriftPanel(const Matrix* at, const Vec4* color, s32 width, s32 height, s32 repeat, f32 uMin, f32 uMax, f32 vMin, f32 vMax, s32 frames);

#endif
