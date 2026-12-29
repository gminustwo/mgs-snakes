#ifndef GAME_ITEMS_H
#define GAME_ITEMS_H

#include "Engine/GameState.h"

/* How much ammunition and how many items Snake has. */

enum { kWeapons = 22, kItems = 43 };

enum {                              /* gWeaponFlags and gItemFlags, the rest is unknown */
    kGivesNoEnd = 0x200,            /* of an item: with it ammunition doesn't run out */
    kNeedsWeapon = 0x4000,          /* its ammunition can't be taken without the weapon */
    kOnlyOne = 0x8000
};

extern const char* gWeaponNames[kWeapons];      /* 7F46FEF4 */
extern s32 gWeaponFlags[kWeapons];              /* 7F46FF4C */
extern const char* gItemNames[kItems];          /* 7F4700A0 */
extern s32 gItemFlags[kItems];                  /* 7F47014C */
s32 SnakeItemInUse(void);              /* the item in Snake's hand, of gItemNames: 11 the gas mask, 12 and 13 goggles, 17 the cigarettes */

extern s16* WeaponAmmoPtr;          /* 80556C90  Belongings' lists, by weapon */
extern s16* WeaponAmmoMaxPtr;       /* 80556C94 */
extern s16* ItemCountPtr;           /* 80556C98  and by item */
extern s16* ItemCountMaxPtr;        /* 80556C9C */

/* These three: 0: taken, 1: there is no room, 2: Snake hasn't got the weapon. */
s32 ItemTake(s32 item, s32 count);                  /* 7F01E980 */
s32 AmmoTakeKind(s32 kind, s32 weapon, s32 count);  /* 7F01EA40  kind 2: the weapon itself */
s32 AnyTake(s32 kind, s32 which, s32 count);        /* 7F01EB10  kind 0: an item, others: AmmoTakeKind's */
void BelongingsUse(s32 own);                        /* 7F01EB48  0: mUsual, 1: mOwn */
s32 AmmoTake(s32 weapon, s32 count);                /* 7F01EBD8  what AmmoTakeKind says */
void ItemAdd(s32 item, s32 count);                  /* 7F01EC04 */
s32 AmmoUse(s32 weapon, s32 count);                 /* 7F01EC24  what is left */
s32 ItemUse(s32 item, s32 count);                   /* 7F01ECC8  what is left */
s32 ItemSet(s32 item, s32 count);                   /* 7F01ED0C  what he has now */
s32 AmmoCount(s32 weapon);                          /* 7F01ED58 */
s32 ItemCount(s32 item);                            /* 7F01ED70 */
s32 AmmoMost(s32 weapon);                           /* 7F01ED88 */
s32 ItemMost(s32 item);                             /* 7F01EDA0 */

#endif
