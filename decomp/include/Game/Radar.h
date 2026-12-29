#ifndef GAME_RADAR_H
#define GAME_RADAR_H

#include "Engine/Math.h"

/* Somebody the radar shows. It is a part of their own actor. */
typedef struct RadarMark {
    struct RadarMark* mNext;        /* 0x00 */
    u16 mFlags;                     /* 0x04  1: shown, 0x10: with its field of view */
    u16 mAngle;                     /* 0x06  of the field of view */
    u16 mWidth;                     /* 0x08  also of it */
    u16 xa_;                        /* 0x0A  its color: 0 a plain dot, 1 to 5 as in Game/Radar.c */
    s32 mMap;                       /* 0x0C  a guess: its map */
    f32 x10_;                       /* 0x10 */
    f32 mLength;                    /* 0x14 */
    f32 x18_, x1c_;                 /* 0x18  from the heights it sees: offset, scale */
    const Vec4* mPosition;          /* 0x20 */
} RadarMark;
CHECK_OFFSETOF(RadarMark, mPosition, 0x20);

void RadarSetCenter(const volatile Vec4* at);                                   /* 7F012070 */
Vec4* RadarCenter(void);                                                        /* 7F012098 */
void RadarAdd(RadarMark* mark, const Vec4* position, s32 flags, s32 map);       /* 7F0120F4 */
void RadarRemove(RadarMark* mark);                                              /* 7F012144 */
void RadarClear(void);                                                          /* 7F012164 */
RadarMark* RadarFirst(void);                                                    /* 7F012174 */
void fn_7F03C1BC(RadarMark* mark, s32 flags);                                   /* sets these */
void fn_7F03C1CC(RadarMark* mark, s32 flags);                                   /* clears these */
void fn_7F03C1DC(RadarMark* mark, f32 above, f32 below);                        /* a guess: how far up and down it sees */
void fn_7F041A9C(RadarMark* mark, s32 direction, s32 width, f32 length, s32 color);    /* its field of view, 0: none */


#endif
