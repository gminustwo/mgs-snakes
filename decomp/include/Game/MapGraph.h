#ifndef GAME_MAPGRAPH_H
#define GAME_MAPGRAPH_H

#include "types.h"
#include "Game/Picture.h"

/* The map's screen: its frame, and three bars that go up and down at random and with the camera's turns. */

/* 7F2461F8  Game/MapScreen.c; its owner gets messages of what it does. Only which is used. mark: where the part is on the screen; canChoose: see
 * Game/MapModel.c */
void* NewMapScreen(Pair* mark, s32* which, s8 r5, u8* canChoose);
void* NewMapGraph(s32* which);                              /* 7F246CA4  *which: with another number the bars jump high once; NULL: none */

#endif
