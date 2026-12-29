#include "Game/ItemLists.h"

/* What Snake can't have in his hands at the same time. For each weapon and item there is a list: how many, then their numbers. */

enum { kWeapons = 22, kItems = 41 };

static const s32* sWeaponsWithWeapon[kWeapons] = {NULL};

static s32 sBoxesAndGoggles[] = {8, 14, 15, 21, 16, 22, 23, 26, 27};        /* a guess */

static const s32* sItemsWithWeapon[kWeapons] = {
    NULL, NULL, NULL, NULL, sBoxesAndGoggles, NULL, sBoxesAndGoggles, sBoxesAndGoggles, NULL, NULL, NULL, NULL, sBoxesAndGoggles, NULL,
    sBoxesAndGoggles, NULL, NULL, NULL, NULL, sBoxesAndGoggles, sBoxesAndGoggles
};

static s32 sAimedWeapons[] = {7, 4, 19, 7, 14, 12, 6, 20};                  /* a guess */

static const s32* sWeaponsWithItem[kItems] = {
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    sAimedWeapons, sAimedWeapons, sAimedWeapons, NULL, NULL, NULL, NULL, sAimedWeapons, sAimedWeapons, sAimedWeapons,
    NULL, NULL, sAimedWeapons, sAimedWeapons
};

static const s32* sItemsWithItem[kItems] = {NULL};

static s32 ListHas(const s32* list, s32 number) {
    s32 i;

    if (list == NULL) {
        return 0;
    }
    for (i = 1; i < list[0] + 1; i++) {
        if (number == list[i]) {
            return 1;
        }
    }
    return 0;
}

s32 WeaponBarsWeapon(s32 held, s32 weapon) {
    return ListHas(sWeaponsWithWeapon[held], weapon);
}

s32 ItemBarsWeapon(s32 held, s32 weapon) {
    return ListHas(sWeaponsWithItem[held], weapon);
}

s32 WeaponBarsItem(s32 held, s32 item) {
    return ListHas(sItemsWithWeapon[held], item);
}

s32 ItemBarsItem(s32 held, s32 item) {
    return ListHas(sItemsWithItem[held], item);
}
