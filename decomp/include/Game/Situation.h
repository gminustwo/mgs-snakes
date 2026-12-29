#ifndef GAME_SITUATION_H
#define GAME_SITUATION_H

#include "Engine/Math.h"

/* What the actors of a stage tell each other about the play: noises, how far it has got, what the display shows. */

extern s32 gNoiseStrength;          /* 80556E18  of the loudest noise, 0: none */
extern Vec4 gNoisePlace;            /* 80556E04 */
extern s32 gNoiseMaps;              /* 80556E00  as it was given */
extern s32 gNoiseMap;               /* 80556DFC  its map's bit */
extern s32 gNoiseZone;              /* 80556DF8  -1: none */
extern s32 gNoiseBy;                /* 80556DF4  0: nobody in particular (a guess) */
extern s32 lbl_80556E14;            /* gNoiseStrength of the last frame */
extern f32 lbl_80556DEC;            /* a height; -1000000: none */
extern s32 lbl_80556DD8, lbl_80556DDC;
extern s32 lbl_80556E20;            /* gWatcherSquad.mCaution of the stage before (a guess) */
extern s32 lbl_80556E28;            /* and of this one */
extern s32 lbl_80556DE8;            /* the sound of what gets into the water at that height, 0: none (a guess) */
extern s32 lbl_80556E1C;            /* the voice that calls when Snake is dead, below 0: none (Game/GameOver.c); a stage's script sets it */
extern s32 lbl_80556DE4;            /* flags, of what isn't known: SituationInit clears them all */

void fn_7F022060(void);             /* counts in lbl_80556DC4 */
void fn_7F022078(void);             /* counts in lbl_80556DC0 */
void NoiseMake(s32 strength, Vec4* at, s32 maps);               /* 7F022090  the loudest one counts */
void NoiseMakeBy(s32 strength, Vec4* at, s32 maps, s32 by);     /* 7F022130 */
void GameStatusPush(void);          /* 7F0221D0  up to eight */
void GameStatusPop(void);           /* 7F02221C */
void HudFlagsPush(void);            /* 7F022260 */
void HudFlagsPop(void);             /* 7F0222AC  all but two bits */
s32 MapIsNormal(s32 bit);           /* 7F022304  1: it is the bit of one of the maps */
void SituationInit(void);           /* 7F022340 */
f32 fn_7F0224C0(f32 height);
s16 fn_7F022504(void);             /* how far the story is (a guess): gState->x15b0_ */

INLINE void SituationFlagsSet(s32 bits) {
    lbl_80556DE4 |= bits;
}

INLINE void SituationFlagsClear(s32 bits) {
    lbl_80556DE4 &= ~bits;
}

INLINE s32 SituationFlagsGet(s32 bits) {
    return lbl_80556DE4 & bits;
}

#endif
