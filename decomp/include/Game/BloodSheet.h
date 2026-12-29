#ifndef GAME_BLOODSHEET_H
#define GAME_BLOODSHEET_H

#include "Engine/Math.h"

/* 7F40A450  Waits at a place; message 0 {.., size * 100} makes three of each of the first four kinds of sheets, 0x8000 {a matrix} moves the
 * place. NULL in stages whose flags have bit 3. */
void* NewBloodSheets(const Matrix* place, u32 color);

/* 7F40C22C  A picture that takes color away from what is behind it and grows for 1 to 2 seconds. kind 0: a flat square, 1 to 4: jets of
 * different shapes. matrix: looked at every frame; color: red in the lowest byte, alpha in the highest. */
void* NewBloodSheet(Matrix* matrix, s32 kind, u32 color, f32 size);

#endif
