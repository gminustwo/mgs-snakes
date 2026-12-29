#ifndef GAME_WEAPONUSE_H
#define GAME_WEAPONUSE_H

#include "Game/Body.h"
#include "Game/Camera.h"
#include "Game/Control.h"

/* What the weapons in Snake's hands share. The table at 7F485128 has the function that makes each one's actor. */

enum { kPsg1 = 4, kNikita = 6, kPsg1Tranquilizer = 19 };    /* of gWeaponNames */

extern s32 lbl_80580AA4;                                    /* the view that shows Snake (a guess) */
extern Camera* lbl_80580AF8[2];                             /* each view's camera in the first person (a guess) */
extern s32 lbl_80580B48;                                    /* the model of what he holds */
extern Body* lbl_80580B54;                                  /* it as the first person sees it (a guess), */
extern Body* lbl_80580B58;                                  /* and as the others do */
extern Body* lbl_80580B5C;                                  /* Snake's own body in the first person; its part 10 holds things too */
extern Body* lbl_80580B4C;                                  /* the cardboard box he is in, NULL: none */
extern s32 lbl_80580934;                                    /* what a magazine takes (a guess) */
extern s32 lbl_80580938;                                    /* rounds in the weapon (a guess) */
extern s32 lbl_8057FFF8;                                    /* the last shot's sound */

extern s32 lbl_7F4860C0[];                                   /* the first, 16: how fast the Nikita turns */
extern s32 lbl_7F4860E4[];                                   /* the first: the model of the weapon at hand (a guess) */

/* actors; NULL: no memory */
void* NewPsg1(Control* control, Body* holder, s32 part, s32* state, s32 r7);                    /* 7F253034 */
void* NewPsg1Tranquilizer(Control* control, Body* holder, s32 part, s32* state, s32 r7);        /* 7F253060 */
void* NewNikitaGun(Control* control, Body** holder, s32* part, s32* state, s32 r7);                /* 7F254264 */

/* These aren't written yet. */
void MagazineFill(s32 weapon, s32 most);                     /* fills the magazine; most: what it takes, 0: as before */
s32 MagazineUse(void);                                      /* one round less; what is left */
s32 SnakeSound(s32 sound, const Vec4* at, s32 kind);       /* a sound of the weapon; its voice */
void* fn_7F2565A4(void);                                    /* the Nikita's display (a guess) */

#endif
