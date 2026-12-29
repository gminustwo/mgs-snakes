#ifndef GAME_NIKITA_H
#define GAME_NIKITA_H

#include "Game/Control.h"
#include "Game/MapDoor.h"

/* Snake's guided missile. The player steers it, and his view goes along with it. */
void* NewNikita(Matrix* from, Control* owner, s32 r5, s32 view);    /* 7F240DF0  from: the launcher's muzzle; r5 isn't used */
s32 NikitaExplode(void);                                            /* 7F240F20  0: none is flying */

enum {                              /* gNikitaState */
    kNikitaNone = 0,
    kNikitaFlies = 1,
    kNikitaExploded = 2,
    kNikitaIsStopped = 3,           /* somebody else wants it to end (a guess) */
    kNikitaIsLost = 4               /* it can't be steered any more */
};

extern s32 gNikitaState[2];         /* 80580A78  by view */
extern Vec4 gNikitaPlace;           /* 80580A64 */
extern s16 gNikitaTime;             /* 80580A74  how many frames one can fly */
extern s16 gNikitaTimeLeft;         /* 80580A76 */
extern MapDoor* gNikitaDoor;                    /* 80580A60  open while it flies, between Snake's map and its own */
extern Vec4 gNikitaMin, gNikitaMax;             /* 80580A40, 80580A30  where it may fly */
extern s32 gMissilesFly;            /* 80580A28  1: a Stinger missile, 4: a Nikita; 0x200: set by the Stinger in his hands (Game/Stinger.c) */
extern s32 lbl_8057F96C;            /* 1: it is hit; whoever it flies at sets this */

typedef void (*BreakFunc)(Matrix* at, s32 r4, Vec4* step, s32 name, s32 r7, f32 f1, f32 f2);
extern BreakFunc lbl_80580968;      /* what a missile that is shot falls to pieces with (a guess), or NULL */

#endif
