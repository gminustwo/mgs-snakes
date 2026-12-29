#ifndef GAME_SPIKEFLASH_H
#define GAME_SPIKEFLASH_H

#include "Engine/Actor.h"
#include "Engine/Math.h"

/* A flash of five frames: a long spike along the matrix's z and six short ones around it. color: red is the lowest byte. NULL: no memory. */
void* NewSpikeFlash(const Matrix* at, u32 color);       /* 7F417620 */
void* NewSpikeFlashSmall(const Matrix* at, u32 color);  /* 7F418BB0  the same a little smaller */

/* Actors of the cutscenes that make one with each message 0. Message 1 is another color, 0x8000 another matrix. */
void* NewSceneSpikes(Matrix* at);                       /* 7F417908 */
void* NewSceneSpikesSmall(Matrix* at);                  /* 7F418E98 */

#endif
