#ifndef GAME_SCENEIMPACT_H
#define GAME_SCENEIMPACT_H

#include "Engine/Math.h"

/* Makes a NewCloudImpact (Game/CloudImpact.h) with each message 0, along the matrix's y. Messages 1 to 4 are its colors, 5 its sizes in
   percent, 7 to 10 its counts and isAsLong, 6 is handed on to those there are, 0x8000 is another matrix. at NULL or no memory: NULL. */
void* NewSceneImpact(Matrix* at);                       /* 7F41820C */

#endif
