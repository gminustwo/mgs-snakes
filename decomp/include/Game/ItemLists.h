#ifndef GAME_ITEMLISTS_H
#define GAME_ITEMLISTS_H

#include "types.h"

/* 1: can't be taken into the hand while Snake has the first one */
s32 WeaponBarsWeapon(s32 held, s32 weapon);     /* 7F019D54 */
s32 ItemBarsWeapon(s32 held, s32 weapon);       /* 7F019D84 */
s32 WeaponBarsItem(s32 held, s32 item);         /* 7F019DB4 */
s32 ItemBarsItem(s32 held, s32 item);           /* 7F019DE4 */

#endif
