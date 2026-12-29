#ifndef GAME_AXISTURN_H
#define GAME_AXISTURN_H

#include "Engine/Math.h"

/* Matrices that turn about any axis, for a few effects. Angles are radians. */

void fn_7F2D2EE0(void);                                                 /* clears something that nobody reads */
void AngleToCircle(f32* to, f32 angle);                                 /* 7F2D2EF0  its sine and its cosine */
void MatrixAboutAxis(Matrix* to, const Vec4* axis, f32 angle);          /* 7F2D2F38  the axis has the length 1 */
void MatrixAbout(Matrix* to, f32 x, f32 y, f32 z, f32 angle);           /* 7F2D307C  any length */

#endif
