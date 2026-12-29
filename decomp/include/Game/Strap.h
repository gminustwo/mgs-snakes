#ifndef GAME_STRAP_H
#define GAME_STRAP_H

#include "Game/Body.h"

/* An actor for a band between a part of somebody and what he carries. light: gives the band its color */
void* NewStrap(Body* holder, Body* weapon, Lighting* light);        /* 7F118270 */

#endif
