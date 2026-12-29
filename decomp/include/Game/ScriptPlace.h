#ifndef GAME_SCRIPTPLACE_H
#define GAME_SCRIPTPLACE_H

#include "Engine/Math.h"

/* Places and angles from a script, and one rule of the controls (Game/SnakeTools.c). */
void fn_7F28F58C(f32* y, s16* angle);           /* turns both round if the player wants up and down exchanged; angle: or NULL */
void ScriptReadPlace(Vec4* to);                     /* the script's next three numbers */
s32 ScriptOptionPlace(char letter, Vec4* to);         /* those of an option, 0: there is none */
void ScriptReadAngles(Angles* to);                   /* the same for angles */
s32 ScriptOptionAngles(char letter, Angles* to);

#endif
