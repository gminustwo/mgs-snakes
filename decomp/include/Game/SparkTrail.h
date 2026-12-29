#ifndef GAME_SPARKTRAIL_H
#define GAME_SPARKTRAIL_H

#include "Engine/Math.h"

/* 7F20A584  what a flying thing leaves behind for that many frames; its matrix is looked at in every one. NULL: no memory */
void* NewSparkTrail(Matrix* owner, s32 frames);

#endif
