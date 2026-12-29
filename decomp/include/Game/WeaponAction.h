#ifndef GAME_WEAPONACTION_H
#define GAME_WEAPONACTION_H

#include "Game/Body.h"

/* What a weapon does while it is in use (Game/WeaponAction.c). The names of the fields are guesses. */
typedef struct WeaponAction {
    s32 mCounter;                   /* 0x00 */
    s32 mWait;                      /* 0x04 */
    s32 mKind;                      /* 0x08 */
    Body* mModel;                   /* 0x0C  the figure that holds it */
    Object* mObject;                /* 0x10 */
    s32 mFlags;                     /* 0x14  1: begin, 0x800: without its function */
    s32 x18_;                       /* 0x18 */
    u32 x1c_;                       /* 0x1C  1: it is being loaded with the other hand (Game/WeaponParts.c) */
    f32 x20_;                       /* 0x20  how far that hand was from the part when it began, */
    s32 x24_;                       /* 0x24  and the frames since */
} WeaponAction;
CHECK_SIZEOF(WeaponAction, 0x28);

typedef struct WeaponKind {
    void (*mUpdate)(WeaponAction* action);      /* or NULL */
    s32 mCount;                     /* what the counter begins with */
    s32 mStop;                      /* where it waits, -1: nowhere */
} WeaponKind;

extern WeaponKind gWeaponKinds[11];             /* 7F483DD0  (Game/WeaponParts.c); mKind goes up to 12 */

s32 WeaponActionInit(WeaponAction* action, Body* body, Body* model, s32 part, s32 weapon, s32 name);     /* < 0: no */
void WeaponActionUpdate(WeaponAction* action);                                                          /* its frame */
void fn_7F271338(WeaponAction* action, s8 how);                             /* 0 to 2; these two differ by the gun (a guess) */
void fn_7F271538(WeaponAction* action, s8 how);

#endif
