#ifndef GAME_QUADCORNERS_H
#define GAME_QUADCORNERS_H

#include "Engine/Prim.h"

/* One corner of a square in both copies of a prim's vertices (PrimVertex* vertices, * vertices2), clear at first. */
#define SET_CORNER(n, tu, tv, flags, red, green, blue, alpha) \
    vertices[n].u = vertices2[n].u = tu;                      \
    vertices[n].v = vertices2[n].v = tv;                      \
    vertices[n].q = vertices2[n].q = 0x1000;                  \
    vertices[n].mFlags = vertices2[n].mFlags = flags;         \
    vertices[n].r = vertices2[n].r = red;                     \
    vertices[n].g = vertices2[n].g = green;                   \
    vertices[n].b = vertices2[n].b = blue;                    \
    vertices[n].a = vertices2[n].a = alpha

#endif
