#include "Game/Items.h"
#include "Runtime/String.h"

/* How much ammunition and how many items Snake has. */

s16* WeaponAmmoPtr;
s16* WeaponAmmoMaxPtr;
s16* ItemCountPtr;
s16* ItemCountMaxPtr;

const char* gWeaponNames[kWeapons] = {
    "None", "M9", "", "SOCOM", "PSG1", "", "NIKITA", "STINGER", "CLAYMORE", "C4", "CHAFF.G", "STUN.G", "", "", "", "",
    "MAGAZINE", "GRENADE", "FAMAS", "PSG1-T", "", "BOOK"
};

s32 gWeaponFlags[kWeapons] = {
    0x8001, 0x431408E, 0x431508E, 0x431508E, 0x406A, 0x834408A, 0x8084682, 0x4060, 0x3820401, 0x3800401, 0x2122103,
    0x2122103, 0x8062, 0x428000, 0x8062, 0x834581E, 0x2122103, 0x2122103, 0x834581E, 0x406A, 0x8062, 0x3820401
};

const char* gItemNames[kItems] = {
    "None", "RATION", "SCOPE", "MEDICINE", "BANDAGE", "PENTAZEM", "", "B.ARMOR", "STEALTH", "MINE.D", "", "GAS MASK",
    "N.V.G", "THERM.G", "SCOPE", "CAMERA", "BOX 1", "CIGS", "CARD", "", "ROPE", "CAMERA", "BOX 2", "BOX 3", "KETCHUP",
    "AP SENSR", "BOX 4", "TIME BOMB", "", "SCM.SUPR", "", "CAMERA", "BANDANA", "DOG TAGS", "MO DISC", "", "", "", "", "",
    "", "HANDKER", "PAL KEY"
};

s32 gItemFlags[kItems] = {
    0, 0, 0, 0, 0, 0, 0, 0x8000, 0, 0, 0, 0x8000, 0x8000, 0x8000, 0x8024, 0x8024, 0x128, 0x8000, 0, 0, 0, 0x8024, 0x128,
    0x128, 0, 0, 0x128, 0, 0, 0x8000, 0x8000, 0, 0x8200, 0, 0, 0x8000, 0x8200, 0x8000, 0x8000, 0x8000, 0x8000, 0, 0
};

s32 ItemTake(s32 item, s32 count) {
    s32 flags = gItemFlags[item];

    if (ItemCountPtr[item] == ItemCountMaxPtr[item]) {
        return 1;
    }
    if (ItemCountPtr[item] < 0) {
        ItemCountPtr[item] = 0;
    }
    if (flags & kOnlyOne) {
        ItemCountPtr[item] = 1;
    } else {
        ItemCountPtr[item] += count;
    }
    if (ItemCountPtr[item] > ItemCountMaxPtr[item]) {
        ItemCountPtr[item] = ItemCountMaxPtr[item];
    }
    return 0;
}

s32 AmmoTakeKind(s32 kind, s32 weapon, s32 count) {
    s32 flags = gWeaponFlags[weapon];

    if (WeaponAmmoPtr[weapon] < 0) {
        if (flags & kNeedsWeapon) {
            if (kind == 2) {
                WeaponAmmoPtr[weapon] = 0;
            } else {
                return 2;
            }
        } else {
            WeaponAmmoPtr[weapon] = 0;
        }
    }
    if (WeaponAmmoPtr[weapon] == WeaponAmmoMaxPtr[weapon]) {
        return 1;
    }
    if (flags & kOnlyOne) {
        WeaponAmmoPtr[weapon] = 1;
    } else {
        WeaponAmmoPtr[weapon] += count;
    }
    if (WeaponAmmoPtr[weapon] > WeaponAmmoMaxPtr[weapon]) {
        WeaponAmmoPtr[weapon] = WeaponAmmoMaxPtr[weapon];
    }
    return 0;
}

s32 AnyTake(s32 kind, s32 which, s32 count) {
    if (kind == 0) {
        return ItemTake(which, count);
    }
    return AmmoTakeKind(kind, which, count);
}

void BelongingsUse(s32 own) {
    if (own == 0) {
        WeaponAmmoPtr = gState->mUsual.mAmmo;
        WeaponAmmoMaxPtr = gState->mUsual.mAmmoMost;
        ItemCountPtr = gState->mUsual.mItems;
        ItemCountMaxPtr = gState->mUsual.mItemsMost;
    } else {
        WeaponAmmoPtr = gState->mOwn.mAmmo;
        WeaponAmmoMaxPtr = gState->mOwn.mAmmoMost;
        ItemCountPtr = gState->mOwn.mItems;
        ItemCountMaxPtr = gState->mOwn.mItemsMost;
    }
}

s32 AmmoTake(s32 weapon, s32 count) {
    return AmmoTakeKind(1, weapon, count);
}

void ItemAdd(s32 item, s32 count) {
    ItemTake(item, count);
}

s32 AmmoUse(s32 weapon, s32 count) {
    if (gItemFlags[SnakeItemInUse()] & kGivesNoEnd) {
        return WeaponAmmoPtr[weapon];
    }
    WeaponAmmoPtr[weapon] -= count;
    if (WeaponAmmoPtr[weapon] < 0) {
        WeaponAmmoPtr[weapon] = 0;
    }
    return WeaponAmmoPtr[weapon];
}

s32 ItemUse(s32 item, s32 count) {
    ItemCountPtr[item] -= count;
    if (ItemCountPtr[item] < 0) {
        ItemCountPtr[item] = 0;
    }
    return ItemCountPtr[item];
}

s32 ItemSet(s32 item, s32 count) {
    ItemCountPtr[item] = count;
    if (ItemCountPtr[item] > ItemCountMaxPtr[item]) {
        ItemCountPtr[item] = ItemCountMaxPtr[item];
    }
    return ItemCountPtr[item];
}

s32 AmmoCount(s32 weapon) {
    return WeaponAmmoPtr[weapon];
}

s32 ItemCount(s32 item) {
    return ItemCountPtr[item];
}

s32 AmmoMost(s32 weapon) {
    return WeaponAmmoMaxPtr[weapon];
}

s32 ItemMost(s32 item) {
    return ItemCountMaxPtr[item];
}

enum { kKeptItem = 33 };            /* the one that the enemy leaves him: the dog tags */

/* Snake is caught: all he has is taken from him */
static s32 BelongingsTakeCommand(char* at) {
    memcpy(gState->mTakenAmmo, gState->mOwn.mAmmo, kWeapons * sizeof(s16));
    memcpy(gState->mTakenItems, gState->mOwn.mItems, kItems * sizeof(s16));
    memset(gState->mOwn.mAmmo, -1, kWeapons * sizeof(s16));
    memset(gState->mOwn.mItems, 0, kItems * sizeof(s16));
    gState->mOwn.mAmmo[0] = 1;
    gState->mOwn.mItems[0] = 1;
    gState->mOwn.mItems[kKeptItem] = gState->mTakenItems[kKeptItem];
    gState->x15b4_ = 0;
    gState->x15b6_ = 0;
    return 0;
}

/* and he finds it again: it is added to what he has got since then */
static s32 BelongingsReturnCommand(char* at) {
    s32 i;
    s16 have;

    for (i = 0; i < kWeapons; i++) {
        have = gState->mOwn.mAmmo[i];
        if (have < 0) {
            gState->mOwn.mAmmo[i] = 0;
        } else if (have >= 0 && gState->mTakenAmmo[i] < 0) {
            gState->mTakenAmmo[i] = 0;
        }
        gState->mOwn.mAmmo[i] += gState->mTakenAmmo[i];
        if (gState->mOwn.mAmmo[i] > gState->mOwn.mAmmoMost[i]) {
            gState->mOwn.mAmmo[i] = gState->mOwn.mAmmoMost[i];
        }
    }
    for (i = 0; i < kItems; i++) {
        if (i == kKeptItem) {
            continue;
        }
        have = gState->mOwn.mItems[i];
        if (have < 0) {
            gState->mOwn.mItems[i] = 0;
        } else if (have >= 0 && gState->mTakenItems[i] < 0) {
            gState->mTakenItems[i] = 0;
        }
        gState->mOwn.mItems[i] += gState->mTakenItems[i];
        if (gState->mOwn.mItems[i] > gState->mOwn.mItemsMost[i]) {
            gState->mOwn.mItems[i] = gState->mOwn.mItemsMost[i];
        }
    }
    return 0;
}
