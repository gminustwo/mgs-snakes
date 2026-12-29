#ifndef GAME_DEMOHAIR_H
#define GAME_DEMOHAIR_H

#include "Game/Body.h"

/* The swinging parts (hair, coats, straps; HairNew in Game/Effects.h) of the figures in cutscenes. Each is an actor that only owns them;
   parts: bits that say which. NULL: no memory. (The names are guesses.) */
void* NewDemoStraps(s32 name, Body* body, s32 parts);           /* 7F1A6768  Game/DemoStraps.c */
void* NewDemoLiquidCoat(s32 name, Body* body, s32 parts);       /* 7F1A6AEC  Game/DemoLiquidCoat.c */
void* NewDemoOcelotCoat(s32 name, Body* body, s32 parts);       /* 7F1A6CB0  Game/DemoOcelotCoat.c */
void* NewDemoDivingSuit(s32 name, Body* body, s32 parts);       /* 7F1A6F20  Game/DemoDivingSuit.c */

#endif
