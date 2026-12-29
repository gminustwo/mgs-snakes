#ifndef GAME_MATERIALSOUNDS_H
#define GAME_MATERIALSOUNDS_H

#include "Game/HitEffects.h"

/* The sounds that a stage's materials make when something steps on them or hits them, from its script. MaterialSoundGet is fn_7F114248 in
   Game/HitEffects.h. */
void MaterialSoundsClear(void);                     /* 7F114160 */
s32 MaterialSoundsCommand(char* at);                /* 7F114318  the script's command: "c" clears, "i" set, "t" which, "s" material, "d" sounds */

/* The same for eight things with numbers of their own. */
s32 NumberedSoundsCommand(char* at);                /* 7F114458  the script's command: "d" sounds */
u16 NumberedSoundGet(s32 number, u8* result);       /* 7F1144C8  0x1000001 to 0x1000008; result may be NULL */

#endif
