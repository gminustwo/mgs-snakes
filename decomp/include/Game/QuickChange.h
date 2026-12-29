#ifndef GAME_QUICKCHANGE_H
#define GAME_QUICKCHANGE_H

#include "types.h"

/* What Snake takes into his hands and wears: a button puts it away and gets the last one out again. Those that return s32: 1: something has
   changed. */
s32 WeaponQuickChange(void);                    /* 7F1A0ED8 */
s32 ItemQuickChange(void);                      /* 7F1A10A0 */
void WeaponSelect(s32 weapon);                  /* 7F1A11E0  the one before is remembered */
void ItemSelect(s32 item);                      /* 7F1A1248 */
s32 WeaponCheck(void);                          /* 7F1A12B0  puts it away when it is used up or not allowed now */
s32 ItemCheck(void);                            /* 7F1A1410 */
void ItemShowHelp(s32 item);                    /* 7F1A152C  its text in the window */
void WeaponShowHelp(s32 weapon);                /* 7F1A1584 */

extern s32 gWeaponChanged;                      /* 8058092C  1: Snake has to look at gState->mWeapon again (a guess) */
extern s32 gItemChanged;                        /* 80580930 */
s32 fn_7F28F1FC(s32 weapon);                    /* these two: 1: Snake can't take it now */
s32 fn_7F28F344(s32 item);
/* What Snake can't use now: bits by number, and flags that they have in common. */
extern u64 gWeaponsBarred;                      /* 80580978 */
extern u64 gItemsBarred;                        /* 80580980 */
extern s32 gWeaponFlagsBarred;                  /* 80580988 */
extern s32 gItemFlagsBarred;                    /* 8058098C */
extern u64 gWeaponsBarred2;                     /* 80580990  the same, set by 7F28F48C */
extern u64 gItemsBarred2;                       /* 80580998 */

#endif
