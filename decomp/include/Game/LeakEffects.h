#ifndef GAME_LEAKEFFECTS_H
#define GAME_LEAKEFFECTS_H

#include "Engine/Math.h"
#include "Game/Target.h"

/* What comes out of a thing that leaks when it is shot (Game/LeakyThing.c). More of it is in Game/Effects.h. */
void* fn_7F22B694(Vec4* at);                                                /* drops that splash up again and again (Game/LeakSplash.c) */
void* fn_7F22C4B0(s32 maps, s32 name, Vec4* at, TargetDamage* damage);      /* the jet, on the side the shot came from (Game/LeakStream.c) */
void* fn_7F22CC28(Matrix* at);                                              /* twelve bits that burst out of the hole (Game/LeakBurst.c) */

#endif
