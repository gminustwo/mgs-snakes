#ifndef GAME_EDGETRAILSOURCE_H
#define GAME_EDGETRAILSOURCE_H

#include "Engine/Math.h"

/* 7F41092C  The trail behind an edge (Game/EdgeTrail.h) that has its own copy of the matrix. Message 0x8000 a matrix: the edge is there now;
 * 0 to 4 go to the trail. */
void* NewEdgeTrailSource(const Matrix* at);

#endif
