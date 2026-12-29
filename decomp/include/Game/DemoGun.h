#ifndef GAME_DEMOGUN_H
#define GAME_DEMOGUN_H

#include "Engine/Math.h"

/* 7F33E3AC  the gun that a cutscene's figure holds: it does nothing until messages come. part: the matrix of what holds it, listed: the
   number under which others find it (fn_7F1998EC), to say what it shoots at. NULL: no memory, or there are fewer kinds. */
void* NewDemoGun(s32 number, s32 kind, Matrix* part, s32 listed);

#endif
