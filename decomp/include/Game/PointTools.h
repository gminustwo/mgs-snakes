#ifndef GAME_POINTTOOLS_H
#define GAME_POINTTOOLS_H

#include "Engine/Math.h"

/* Points, ways and matrices, with the result first (Game/PointTools.c). Distances are whole millimeters where they are an s32. */

void PointByMatrix(Vec4* to, const Vec4* from, const Matrix* by);           /* 7F34FD64  all four */
void WayByMatrix(Vec4* to, const Vec4* from, Matrix* by);                   /* 7F34FD90  without the matrix' place */
void PointBetween(Vec4* to, const Vec4* a, const Vec4* b, f32 part);        /* 7F34FDFC  part: 0 is a, 1 is b */
/* 7F34FE74  a point of the curve from one place to another (Hermite's), and how fast it goes there. The ways are its speed at both ends */
void CurvePoint(Vec4* to, Vec4* speed, Vec4* from, Vec4* goal, Vec4* fromWay, Vec4* goalWay, f32 part);
f32 WayLength(const Vec4* way);                                             /* 7F34FF90 */
f32 PlaceDistance(const Vec4* a, const Vec4* b);                            /* 7F34FFD0 */
f32 FloorDistance(const Vec4* a, const Vec4* b);                            /* 7F350018  without y */
/* 7F350054  each result may be NULL; yaw: 0 to 4095 */
void WayTo(Vec4* direction, s32* distance, s32* yaw, const Vec4* from, const Vec4* to);
s32 BoxHasPoint(const Vec4* at, const Vec4* low, const Vec4* high);         /* 7F3500D0  1: in it, or on its sides */
s32 IsNearer(const Vec4* at, Vec4* place, s32 distance);              /* 7F35014C */

#endif
