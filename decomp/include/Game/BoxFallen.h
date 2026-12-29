#ifndef GAME_BOXFALLEN_H
#define GAME_BOXFALLEN_H

#include "Game/BloodTrails.h"
#include "Game/MeshStain.h"

/* What becomes of the cardboard box: it falls off Snake and its flaps open, or a piece is torn off. Both return actors. */
void* NewBoxFallen(s32 model, Matrix* place, Vec4* turns, s32 parts, s32 shown, s32 maps);     /* 7F1EEA9C  turns: each part's; shown: a bit for each part */
void* NewBoxPiece(Matrix* place, Vec4* turn, s32 model, s32 maps, s32 isStained, s32 x40);      /* 7F1EEEC4 */

extern s32 lbl_80573028;            /* 1: Snake stood on the electric floor with the status 0x4000 (set by Game/ElectricFloor.c) */

/* The turn of something that lies down on the ground: part of the way from how it is turned to the ground's slope.
 * The function has two Angles for it, now and turn. */
#define BOX_LIES_DOWN(matrix, slope, part)      \
    fn_7F22F408(&now, matrix);                  \
    turn.x = (slope)->x;                        \
    turn.y = (slope)->y;                        \
    turn.z = (slope)->z;                        \
    fn_7F1C6D5C(&turn, &now, part);             \
    turn.x = -turn.x;                           \
    turn.y = 0;                                 \
    turn.z = -turn.z;                           \
    TransformTurn(&turn);                       \
    TransformGet2(matrix)

#endif
