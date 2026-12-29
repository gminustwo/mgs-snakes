#ifndef GAME_EFFECTTOOLS_H
#define GAME_EFFECTTOOLS_H

#include "Engine/Math.h"
#include "Game/Effects.h"
#include "Game/Walls.h"
#include "Sdk/GX.h"

/* What several effects share. fn_7F1C6BB4 is declared in Engine/Prim.h, fn_7F1C68BC and fn_7F1C6BF4 in Game/Effects.h. */

void DrawTextAt(Vec4* at, const char* text, const GXColor* color);          /* 7F1C695C  at a place in the world */
void AnglesUpAlong(const Vec4* to, const Vec4* from, Angles* angles);       /* 7F1C6D00  fn_7F1C6BF4 for what points up */
void fn_7F1C6D38(f32* to, f32* other, f32 part);                       /* 7F1C6D38  part: how much of the first stays */
void fn_7F1C6D5C(Angles* to, Angles* other, f32 part);                      /* 7F1C6D5C  the same, the short way round */
void QuadBounds(const Vec4* corners, f32* bounds);                          /* 7F1C6F48  least x, y, greatest x, y */
void BoundsClear(f32* bounds, f32* range);                                  /* 7F1C70BC  range: greatest, least */
s32 fn_7F1C70E8(Vec4* to, Vec4* at, Vec4* way, f32 bounce, f32 radius, s32 grounds);    /* 7F1C70E8  1: it hit a wall or a floor */
s32 IsOverEdge(Vec4* normal, Vec4* at, Vec4* corners, f32 radius);          /* 7F1C72D0  of a quad, seen from above */

/* The angles of what lies flat on a floor. */
INLINE void FloorAngles(ControlWall* floor, Angles* angles) {
    Vec4 normal;

    normal.x = floor->mNormalX;
    normal.y = floor->mNormalY;
    normal.z = floor->mNormalZ;
    fn_7F1C6BF4(&lbl_7F493220, &normal, angles);
}

#endif
