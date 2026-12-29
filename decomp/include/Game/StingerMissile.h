#ifndef GAME_STINGERMISSILE_H
#define GAME_STINGERMISSILE_H

#include "Game/Control.h"

/* Snake's Stinger missile: it falls a little, then lights up and flies at what the sight is locked on (Game/StingerSight.h), or straight on. */
void* NewStingerMissile(Matrix* from, Control* owner, s32 r5, s32 r6);      /* 7F242868  owner: or NULL; r5 and r6 aren't used */

extern Vec4 gStingerPlace;          /* 80580A50 */
extern s32 lbl_8057FB78;            /* 1: it is hit; whoever it flies at sets this */

#endif
