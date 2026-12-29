#ifndef GAME_ITEMWINDOW_H
#define GAME_ITEMWINDOW_H

#include "types.h"

/* The windows in which the player chooses a weapon or an item, the controller's number. byGroups 0: all in one row; else: a column of
   groups, each with its row. */
void* NewWeaponWindow(s32 pad, s32 byGroups);   /* 7F1C0F24 */
void* NewItemWindow(s32 pad, s32 byGroups);     /* 7F1C10A8 */

#endif
