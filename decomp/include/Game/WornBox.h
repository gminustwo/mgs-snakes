#ifndef GAME_WORNBOX_H
#define GAME_WORNBOX_H

#include "Game/Body.h"
#include "Game/Control.h"

/* The cardboard box that Snake is in. Its model has kBoxParts parts; as it wears out others of them are shown, a bit for each. */

enum { kBoxParts = 19 };

extern Vec4 lbl_8058025C[kBoxParts];        /* the turns that Game/BoxLost.c gives to the fallen box; nothing is known to write them */

void fn_7F273234(s32 count, s32* bits);                     /* the parts to show when that much is left of it */
void fn_7F274A3C(Object* object, s32 bits);                 /* shows those alone */

/* Actors; NULL: no memory. The first three: items for Snake; pitch: how far he looks up or down (a guess). */
void* NewWornBoxA(Control* control, Body** holder, s32* part, s32* pitch);      /* 7F274934 */
void* NewWornBoxB(Control* control, Body** holder, s32* part, s32* pitch);      /* 7F27498C */
void* NewWornBoxC(Control* control, Body** holder, s32* part, s32* pitch);      /* 7F2749E4 */
void* fn_7F275108(Control* control, Body* body, s32 part, Vec4* at, s32* state);    /* a guard holds it, until *state isn't 0 */

#endif
