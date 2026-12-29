#ifndef GAME_HUNGCLOTH_H
#define GAME_HUNGCLOTH_H

#include "Engine/Actor.h"
#include "Game/Body.h"

/* A cloth (Game/Cloth.h) that hangs on a part of a figure, or alone at a place. "models": as many as "count", the first is the one that
   is drawn, all of them are poses; a message {0, pose} for "name" chooses one, {1, on} says that only the body's first 13 parts push it.
   "kind" is one of four settings. NULL: no memory, or a model is missing. */
Actor* fn_7F306668(s32 name, const s32* models, s32 count, s32 kind, Body* body, s32 part, Vec4* at, Angles* turn,
                   s32 pushModel, s32 isShown, f32 size);

#endif
