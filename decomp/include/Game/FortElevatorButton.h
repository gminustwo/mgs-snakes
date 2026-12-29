#ifndef GAME_FORTELEVATORBUTTON_H
#define GAME_FORTELEVATORBUTTON_H

#include "Engine/Math.h"

/* 7F33F398  the lit button of an elevator, 0.4 m wide, that goes from one place to the other. Messages to the name: 0 to "on", 1 to "off", 2 blue,
   3 orange, 4 and 5 the same as 1 and 0 with one blink. NULL: no memory */
void* NewFortElevatorButton(s32 name, const Vec4* on, const Vec4* off, s32 isOn);

#endif
