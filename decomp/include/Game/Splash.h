#ifndef GAME_SPLASH_H
#define GAME_SPLASH_H

#include "Engine/Math.h"

void* NewSplash(const Vec4* place, const Angles* way, f32 size);        /* 7F1E07CC  a white splash that way, 16 frames */
void* NewLimbSplash(struct Object* object, s32 frames, f32 step);       /* 7F1DFF4C  splashes where its limbs move farther than that in a
                                                                                    frame; frames below 0: without an end */

#endif
