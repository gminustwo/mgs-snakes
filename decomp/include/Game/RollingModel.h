#ifndef GAME_ROLLINGMODEL_H
#define GAME_ROLLINGMODEL_H

#include "Engine/Math.h"

/* The messages of a model whose picture runs over it as it moves. */
enum {
    kRollShow = 0,
    kRollHide = 1,
    kRollPlace = 0x8000             /* a matrix */
};

/* 7F3FA48C  kind: which of three models, 0 to 2. scale: how far the picture runs (1: once in 571 mm) */
void* NewRollingModel(const Matrix* place, s32 kind, u32 color, f32 scale);

#endif
