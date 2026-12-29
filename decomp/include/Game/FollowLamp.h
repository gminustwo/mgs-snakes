#ifndef GAME_FOLLOWLAMP_H
#define GAME_FOLLOWLAMP_H

#include "Game/Control.h"

/* A lamp with its beam that can turn after Snake (Game/FollowLamp.c). */

struct Object;

/* A lamp on an object, NULL: it has no place of its own and none may be left out. model: its own; light: its name, for messages and for the
 * beam; at, to: where it is and looks; hasCone, length, size, lastSize, shown, alpha: see NewLightCone; start, end: the beam's and the
 * glare's places on the object; hasZone: its glare is only seen from the zone "light"; from: only seen from near there, or NULL. */
void* fn_7F349EDC(s32 model, s32 light, Vec4* at, Vec4* to, s32 hasCone, s32 length, s32 size, s32 lastSize, s32 shown, Vec4* start,
                  Vec4* end, struct Object* object, s32 hasZone, s32 alpha, Control* from);

/* Messages to a lamp of that name. */
void fn_7F349FCC(s32 light);                /* it goes out for good */
void fn_7F34A00C(s32 light);                /* it glares, and turns to Snake from now on */
void fn_7F34A04C(s32 light, s32 value);     /* 0x14: nobody here listens to it */
void fn_7F34A090(s32 light, s32 isOff);     /* its beam and its glare are off, or on again */

#endif
