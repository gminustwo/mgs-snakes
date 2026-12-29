#include "Engine/GameState.h"
#include "Engine/Script.h"
#include "Game/ItemLists.h"
#include "Game/Items.h"
#include "Game/QuickChange.h"
#include "Game/SnakeActor.h"

/* What Snake can't take into his hands or wear now: because of what he has there already, or because somebody has barred it. */

s32 fn_7F28F1FC(s32 weapon) {
    s32 item = SnakeItemInUse();
    s32 flags;

    if (WeaponBarsWeapon(SnakeStance(), weapon)) {
        return 1;
    }
    if (ItemBarsWeapon(item, weapon)) {
        return 1;
    }
    if (WeaponBarsWeapon(gState->mWeapon, weapon)) {
        return 1;
    }
    if (ItemBarsWeapon(gState->mItem, weapon)) {
        return 1;
    }
    flags = gWeaponFlags[weapon];
    {
        u64 bit = 1LL << weapon;

        if (gWeaponsBarred & bit) {
            return 1;
        }
        if (gWeaponsBarred2 & bit) {
            return 1;
        }
    }
    return (flags & gWeaponFlagsBarred) != 0;
}

s32 fn_7F28F344(s32 item) {
    s32 worn = SnakeItemInUse();
    s32 flags;

    if (WeaponBarsItem(SnakeStance(), item)) {
        return 1;
    }
    if (ItemBarsItem(worn, item)) {
        return 1;
    }
    if (WeaponBarsItem(gState->mWeapon, item)) {
        return 1;
    }
    if (ItemBarsItem(gState->mItem, item)) {
        return 1;
    }
    flags = gItemFlags[item];
    {
        u64 bit = 1LL << item;

        if (gItemsBarred & bit) {
            return 1;
        }
        if (gItemsBarred2 & bit) {
            return 1;
        }
    }
    return (flags & gItemFlagsBarred) != 0;
}

/* The script's command 0x8D0A1E: "c": nothing is barred any more; or "w": the numbers of weapons, "i": of items that are barred too */
s32 UseBarsCommand(void) {
    if (ScriptFind('c')) {
        gWeaponsBarred2 = 0;
        gItemsBarred2 = 0;
        return 0;
    }
    ScriptFind('w');
    while (ScriptMore()) {
        s32 weapon = ScriptNextNumber();

        gWeaponsBarred2 |= 1LL << weapon;
    }
    ScriptFind('i');
    while (ScriptMore()) {
        gItemsBarred2 |= 1LL << ScriptNextNumber();
    }
    return 0;
}
