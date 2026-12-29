#ifndef GAME_FLOWSTRIP_H
#define GAME_FLOWSTRIP_H

#include "Engine/Math.h"

/* A lit strip along a line with a picture that runs through it, seen from every side; for the cutscenes. */
void* NewFlowStrip(Matrix* at, f32 length, f32 width, s32 bright);       /* 7F456734  hidden and dark until its messages; bright: its color, 0 to 255 */

#endif
