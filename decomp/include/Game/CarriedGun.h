#ifndef GAME_CARRIEDGUN_H
#define GAME_CARRIEDGUN_H

#include "Game/Body.h"
#include "Game/WeaponAction.h"

/* What a guard's word says about his gun (GuardWork.mGunFlags). */
enum {
    kGunShown = 1,
    kGunOtherHand = 2,
    kGunToBack = 4,                 /* he puts it there, slowly, */
    kGunOnBack = 8,                 /* or at once */
    kGunPlain = 0x40                /* made without a WeaponAction */
};

void GunPlace(Body* owner, Body* gun, s32 flags, s32 model);    /* 7F11DBDC  puts it where the flags say, for one frame */
/* 7F11E790  The actor that carries it. gun is set up here. kind 1, 2: it hangs elsewhere on his back. */
void* NewCarriedGun(Body* owner, Body* gun, s32 model, s32* flags, WeaponAction* action, s32 kind);

#endif
