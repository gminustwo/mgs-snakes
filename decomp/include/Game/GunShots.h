#ifndef GAME_GUNSHOTS_H
#define GAME_GUNSHOTS_H

#include "Game/Effects.h"
#include "Game/SceneBullet.h"

/* What is seen when a gun fires: a function for each kind. gun: the hand's or the gun's matrix, the barrel points to -y.
 * Some more are in Game/Effects.h, and fn_7F2666C8, which calls most of them by number, is in Game/SceneBullet.h. */

enum {                              /* flags */
    kShotLeft = 0x20,               /* the gun in the left hand */
    kShotQuiet = 0x40,              /* with a silencer: no flash */
    kShotNear = 0x100               /* less of it (a guess: seen through his own eyes) */
};

enum {                              /* effects */
    kShotLight = 8,                 /* a point light */
    kShotSparks = 0x10
};

void fn_7F260178(Matrix* gun, s32 flags, s32 effects);
void fn_7F260494(Matrix* gun, s32 flags, s32 effects);      /* the pistol (Game/HeldGun.c; so the next two and others) */
void fn_7F260828(Matrix* gun, s32 flags);                   /* the last one without flags; the flags given are not used */
void fn_7F260850(Matrix* gun, s32 flags, s32 effects);      /* the SOCOM */
void fn_7F260C78(Matrix* gun, s32 flags, s32 effects);      /* the FAMAS */
void fn_7F260D98(Matrix* gun, s32 flags, s32 effects);
void fn_7F260FCC(Matrix* gun, s32 flags, s32 effects);      /* the last one again */
void fn_7F260FEC(Matrix* gun, s32 flags, s32 effects);
void fn_7F261608(Matrix* gun, s32 flags, s32 effects);
void fn_7F261930(Matrix* gun, s32 flags, s32 effects);      /* the last one again */
void fn_7F261950(Matrix* gun, s32 flags, s32 effects);
void fn_7F261C78(Matrix* gun, s32 flags, s32 effects);
void fn_7F261FB4(Matrix* gun, s32 flags, s32 effects);      /* the other FAMAS */
void fn_7F2624EC(Matrix* gun, s32 flags, s32 effects);
void fn_7F26299C(Matrix* gun, s32 flags, s32 effects);
void fn_7F262E20(Matrix* gun, s32 flags, s32 effects);
void fn_7F2630F4(Matrix* gun, s32 flags, s32 effects);      /* the last one again */
void fn_7F263114(Matrix* gun, s32 flags, s32 effects);      /* in either hand */
void fn_7F263584(Matrix* gun, s32 flags, s32 effects);      /* the rifle */
void fn_7F263B24(Matrix* gun, s32 flags, s32 effects);
void fn_7F263FF8(Matrix* gun, s32 flags, s32 effects);
void fn_7F2644CC(Matrix* gun, s32 flags, s32 effects);
void fn_7F2649A0(Matrix* gun, s32 flags, s32 effects);      /* goes with NewLaunchedRocket (7F33DC04) */
void fn_7F264C60(Matrix* gun, s32 flags, s32 effects);
void fn_7F264F20(Matrix* gun, s32 flags, s32 effects);      /* the last one again */
void fn_7F264F40(Matrix* gun, s32 flags, s32 effects);
void fn_7F2651F0(Matrix* gun, s32 flags, s32 effects);
void fn_7F2654A0(Matrix* gun, s32 flags, s32 effects);
void fn_7F265700(Matrix* gun, s32 flags, s32 effects);      /* the last one again */
void fn_7F265720(Matrix* gun, s32 flags, s32 effects);
void fn_7F265940(Matrix* gun, s32 flags, s32 effects);      /* the last one again */
void fn_7F265960(Matrix* gun, s32 flags, s32 effects);
void fn_7F265DD4(Matrix* gun, s32 flags, s32 effects);
void fn_7F266168(Matrix* gun, s32 flags);                   /* the last one without flags, for the laser gun of cutscenes */
void fn_7F2666A8(Matrix* gun, Vec4* muzzle);                /* the watch cameras' gun */

#endif
