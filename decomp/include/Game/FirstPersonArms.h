#ifndef GAME_FIRSTPERSONARMS_H
#define GAME_FIRSTPERSONARMS_H

#include "Game/Body.h"
#include "Game/Control.h"

/* Snake's arms as he sees them himself. */

/* They hit something with a line from one of their parts to another and on by more; in this frame only. push, x16, force: TargetSetDamage's */
void fn_7F28DC5C(u64 kind, Vec4* push, s32 from, s32 to, s32 x16, s32 force, f32 more);

/* An actor with a body of its own that takes Snake's place and light. motion: which one of the weapon's, 66: none; blend: times 5 the frames
 * to get there; state: bit 0: hidden, 4: the motion begins again, see FirstPersonArms.c. NULL: no Snake or no memory */
void* fn_7F28ED58(Control* control, Body* owner, s32 r5, s32 model, s32 motions, u8* motion, u8* blend, s16* x18c, s32* state, s32 view);

/* Two sets of motions with weapon 1. */
void fn_7F28EEE0(void);
void fn_7F28EEF8(void);

#endif
