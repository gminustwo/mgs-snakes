#ifndef GAME_WALLS_H
#define GAME_WALLS_H

#include "Engine/Math.h"

/* What moving things and shots can run into: the maps' walls and floors, and those that things like the tank bring along. */

void fn_7F10B7C4(Vec4* to);         /* where the wall is that fn_7F10B744 (Game/Ground.h) met */
void fn_7F10B7A4(Vec4* to);         /* the same, seen from the first point */

/* A wall or a floor that was found. Its places are x, z, y: mind the order. */
typedef struct ControlWall {
    f32 x0, z0;                     /* 0x00  a wall goes from here */
    f32 y0;                         /* 0x08 */
    f32 mNormalX;                   /* 0x0C  a floor's; a wall's height there */
    f32 x1, z1;                     /* 0x10  to here */
    f32 y1;                         /* 0x18 */
    f32 mNormalZ;                   /* 0x1C  the same */
    f32 x2, z2, y2;                 /* 0x20  floors: the other corners */
    f32 mNormalY;                   /* 0x2C */
    f32 x3, z3, y3;                 /* 0x30 */
    f32 mCorners;                   /* 0x3C  3 or 4 */
    void* mMoving;                  /* 0x40  a MovingWall or MovingFloor (Game/Ground.h), NULL: it is the map's */
    s32 mFlags;                     /* 0x44  GroundPart's */
    s32 mIsFloor;                   /* 0x48 */
    s32 x4c_;
} ControlWall;
CHECK_SIZEOF(ControlWall, 0x50);

void fn_7F10B784(ControlWall* wall, s32* kinds);     /* that wall itself */
s32 fn_7F10B7E4(void);              /* what fn_7F10B744 returned, 0 to 3: 1: a wall, 2: a floor (guesses) */
s32 fn_7F10B764(void* wall, const Vec4* from, const Vec4* to);       /* the same as fn_7F10B744 for one wall, a ControlWall */
s32 fn_7F106A30(u32 map, Vec4* at, s32 kinds, s32 mask);    /* looks for the ground at a place. 1: below, 2: above */
void fn_7F106FC0(f32* heights);                             /* what it found: below, above */
void fn_7F106DDC(ControlWall* floors, s32* kinds);          /* those floors, and their flags; kinds: or NULL */
void fn_7F106F54(s32* corners);                             /* how many corners those floors have, 3 or 4 */
f32 fn_7F106FDC(void);                                      /* how high the one below is */
void fn_7F1070C0(f32* height, const Vec4* at, const ControlWall* floor);    /* how high a floor is at a place */
struct GroundCell* fn_7F107124(s32 grounds, const Vec4* at);                /* the cell a point is in, NULL: none */
s32 fn_7F1072F0(void* floor, Vec4* at, s32 mask);           /* the same for one floor that moves */
s32 fn_7F1081A8(u32 map, Vec4* at, s32 radius, s32 kinds, s32 mask, s32 keep);        /* how many walls are near */
void fn_7F108634(ControlWall* walls, s32* flags);           /* the two nearest of them, and their flags; flags: or NULL */
void fn_7F1086D8(Vec4* ways);                               /* the ways to them, */
void fn_7F108724(u8* isEnd);                                /* and whether those lead to one of their ends */
void fn_7F108740(Vec4* to);                                 /* the way that keeps it off them, not longer than needed (a guess) */

struct MovingWall;                  /* Game/Ground.h */
struct MovingFloor;

/* Walls that move. Corners are whole millimeters; a wall's fourth number is its height. */
void* fn_7F10C1C8(s32 map, const s32* from, const s32* to, s32 flags);                   /* a new one, NULL: no memory */
void fn_7F10C3F0(void* wall);                               /* its end */
void fn_7F10BB20(struct MovingWall* wall, s32* from, s32* to);           /* puts it there */
void fn_7F10B9D8(struct MovingWall* wall);                               /* its place now is where it is moved from */
void fn_7F10BF44(struct MovingWall* wall, s32* middle, Matrix* matrix);    /* turns it about a point */
void fn_7F10C154(struct MovingWall* wall, s32* by);                      /* moves it */

/* The same for floors, of four corners. */
void* fn_7F10D22C(s32 map, s32* a, s32* b, s32* c, s32* d, s32 r8, s32 flags);          /* a new one, NULL: no memory */
void fn_7F10D51C(void* floor);                              /* its end */
void fn_7F10C8AC(struct MovingFloor* floor);
void fn_7F10CA3C(struct MovingFloor* floor, s32* a, s32* b, s32* c, s32* d);          /* gives it other corners */
void fn_7F10CF70(struct MovingFloor* floor, s32* middle, Matrix* matrix);
void fn_7F10D198(struct MovingFloor* floor, s32* by);

/* Game/FarWall.c. 1: something is between two places far apart */
struct Maps;
s32 fn_7F0A1994(struct Maps* maps, Vec4* from, Vec4* to, u32 r6, u32 r7, u32 r8);

#endif
