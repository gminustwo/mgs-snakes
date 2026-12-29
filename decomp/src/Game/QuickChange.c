#include "Engine/GameState.h"
#include "Game/ItemPanels.h"
#include "Game/Items.h"
#include "Game/QuickChange.h"
#include "Game/Texts.h"

enum {                              /* GameState.mFlags */
    kSwapsLast = 0x200              /* the button swaps the last two (an option, a guess); else it puts one away */
};

/* It is there: it has ammunition, or can be held without. */
#define HAS_WEAPON(weapon) (AmmoCount(weapon) > 0 || AmmoCount(weapon) == 0 && gWeaponFlags[weapon] & kNeedsWeapon)

s32 WeaponQuickChange(void) {
    s32 hasChanged = 0;

    if (!(gState->mFlags & kSwapsLast)) {
        if (gState->mWeapon == 0) {
            if (gState->mLastWeapon != 0 && HAS_WEAPON(gState->mLastWeapon)) {
                gState->mWeapon = gState->mLastWeapon;
                gWeaponChanged = 1;
                hasChanged = 1;
            }
        } else {
            gState->mLastWeapon = gState->mWeapon;
            gState->mWeapon = 0;
            gWeaponChanged = 1;
            hasChanged = 1;
        }
    } else {
        if (gState->mLastWeapon == gState->mWeapon) {
            gState->mLastWeapon = 0;
        }
        if (gState->mLastWeapon != gState->mWeapon && (gState->mLastWeapon == 0 || HAS_WEAPON(gState->mLastWeapon)) &&
            !fn_7F28F1FC(gState->mLastWeapon)) {
            s16 weapon = gState->mWeapon;

            gState->mWeapon = gState->mLastWeapon;
            gState->mLastWeapon = weapon;
            gWeaponChanged = 1;
            hasChanged = 1;
        }
    }
    return hasChanged;
}

s32 ItemQuickChange(void) {
    s32 hasChanged = 0;

    if (!(gState->mFlags & kSwapsLast)) {
        if (gState->mItem == 0) {
            if (gState->mLastItem != 0 && ItemCount(gState->mLastItem) > 0) {
                gState->mItem = gState->mLastItem;
                gItemChanged = 1;
                hasChanged = 1;
            }
        } else {
            gState->mLastItem = gState->mItem;
            gState->mItem = 0;
            gItemChanged = 1;
            hasChanged = 1;
        }
    } else {
        if (gState->mLastItem == gState->mItem) {
            gState->mLastItem = 0;
        }
        if (gState->mLastItem != gState->mItem && (gState->mLastItem == 0 || ItemCount(gState->mLastItem) > 0) &&
            !fn_7F28F344(gState->mLastItem)) {
            s16 item = gState->mItem;

            gState->mItem = gState->mLastItem;
            gState->mLastItem = item;
            gItemChanged = 1;
            hasChanged = 1;
        }
    }
    return hasChanged;
}

void WeaponSelect(s32 weapon) {
    if (!(gState->mFlags & kSwapsLast)) {
        if (gState->mWeapon != 0) {
            gState->mLastWeapon = gState->mWeapon;
        }
        gState->mWeapon = weapon;
        gWeaponChanged = 1;
    } else {
        gState->mLastWeapon = gState->mWeapon;
        gState->mWeapon = weapon;
        gWeaponChanged = 1;
    }
}

void ItemSelect(s32 item) {
    if (!(gState->mFlags & kSwapsLast)) {
        if (gState->mItem != 0) {
            gState->mLastItem = gState->mItem;
        }
        gState->mItem = item;
        gItemChanged = 1;
    } else {
        gState->mLastItem = gState->mItem;
        gState->mItem = item;
        gItemChanged = 1;
    }
}

s32 WeaponCheck(void) {
    s32 hasChanged = 0;
    s32 flags;

    if (gState->mWeapon != 0 &&
        (AmmoCount(gState->mWeapon) < 0 || AmmoCount(gState->mWeapon) == 0 && !(gWeaponFlags[gState->mWeapon] & kNeedsWeapon))) {
        gState->mWeapon = 0;
        gWeaponChanged = 1;
        hasChanged = 1;
    }
    flags = gWeaponFlags[gState->mWeapon];
    if (1ULL << gState->mWeapon & (gWeaponsBarred2 | gWeaponsBarred) || flags & gWeaponFlagsBarred) {
        gState->mLastWeapon = gState->mWeapon;
        gState->mWeapon = 0;
        gWeaponChanged = 1;
        hasChanged = 1;
    }
    return hasChanged;
}

s32 ItemCheck(void) {
    s32 hasChanged = 0;
    s32 flags;

    if (gState->mItem != 0 && ItemCount(gState->mItem) <= 0) {
        gState->mItem = 0;
        gItemChanged = 1;
        hasChanged = 1;
    }
    flags = gItemFlags[gState->mItem];
    if (1ULL << gState->mItem & (gItemsBarred2 | gItemsBarred) || flags & gItemFlagsBarred) {
        gState->mLastItem = gState->mItem;
        gState->mItem = 0;
        gItemChanged = 1;
        hasChanged = 1;
    }
    return hasChanged;
}

void ItemShowHelp(s32 item) {
    char* text;

    if (item == 1 && fn_7F19A93C() & kPanelRationFrozen) {
        item = 43;
    }
    text = TextGet(2, item);
    if (text != NULL) {
        fn_7F19B814((u8*)text);
    }
}

void WeaponShowHelp(s32 weapon) {
    char* text;

    if (weapon == 3 && gState->x138_ & 0x10) {
        weapon = 24;
    }
    text = TextGet(1, weapon);
    if (text != NULL) {
        fn_7F19B814((u8*)text);
    }
}
