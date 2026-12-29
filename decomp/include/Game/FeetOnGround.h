#ifndef GAME_FEETONGROUND_H
#define GAME_FEETONGROUND_H

#include "Game/Body.h"
#include "Game/Control.h"

/* Bends a figure's legs so that both feet stand on the ground, on slopes and stairs. The two are for different shoes or skeletons
   (a guess: Snake's frame chooses between them). */
void FeetOnGroundA(Control* control, Body* body);           /* 7F2FF7A0 */
void FeetOnGroundB(Control* control, Body* body);           /* 7F2FF7C4 */

#endif
