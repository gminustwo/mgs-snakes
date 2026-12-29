#ifndef GAME_CLOTHSTRIP_H
#define GAME_CLOTHSTRIP_H

#include "Game/Body.h"

/* A strip of cloth that hangs from a part of a figure: the ends of Snake's bandana. An actor; its messages: 0 shows it, 1 hides it, 2 has
   it begin anew. kind: how it moves (BoneChain.h). at, turn: where it begins, seen from the part; NULL: there. isShown: even when the body
   isn't. model: whose parts the cloth stays out of, 0: the body's own. NULL: no memory. */
void* NewClothStrip(s32 name, s32 kind, Body* body, s32 part, Vec4* at, Angles* turn, s32 x78, s32 isShown, s32 x80, s32 model,
                    f32 size);                                                  /* 7F303188 */
void* StripScript(s32 name);                                                    /* 7F302CA0  the same from a stage's script */
void RefractionCopy(Object* from, Object* to);                                  /* 7F301BC8  bent like the first one, or not (Engine/Refraction.h) */

#endif
