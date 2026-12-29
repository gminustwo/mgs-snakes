#ifndef GAME_SCENECOLOR_H
#define GAME_SCENECOLOR_H

#include "types.h"

/* Colors of the cutscenes' effects: red in the lowest byte, alpha in the highest. */

/* Put together in the field itself, byte by byte. */
#define SCENE_COLOR_SET(color, r, g, b, a) \
    color = 0;                             \
    color += (r) & 0xFF;                   \
    color += (g) << 8 & 0xFF00;            \
    color += (b) << 16 & 0xFF0000;         \
    color += (a) << 24

#define SCENE_COLOR_CLAMP(x) \
    if (x > 255) {           \
        x = 255;             \
    } else if (x < 0) {      \
        x = 0;               \
    }

/* A message's color: four numbers behind the first one, the alpha is up to 128 there. */
#define SCENE_COLOR_READ(color, words)  \
    {                                   \
        s32 r = (words)[1];             \
        s32 g = (words)[2];             \
        s32 b = (words)[3];             \
        s32 a = (words)[4] * 2;         \
                                        \
        SCENE_COLOR_CLAMP(r)            \
        SCENE_COLOR_CLAMP(g)            \
        SCENE_COLOR_CLAMP(b)            \
        SCENE_COLOR_CLAMP(a)            \
        SCENE_COLOR_SET(color, r, g, b, a); \
    }

#endif
