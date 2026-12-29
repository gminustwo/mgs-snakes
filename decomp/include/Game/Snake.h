#ifndef GAME_SNAKE_H
#define GAME_SNAKE_H

#include "Engine/Math.h"
#include "Engine/Pad.h"

/* What Snake's actor (Game/Snake.c) shares with others that have no better place for it. */

extern s32 lbl_80580770;            /* not 0: he isn't drawn */
extern s32 lbl_80580774;            /* the same as it was a frame ago */
extern s32 lbl_80580778;            /* frames, counted down to 1, until his bar no longer blinks for gas (a guess), see Game/PoisonGas.c */
extern s32 lbl_8058077C;            /* SnakeActor.mView */
extern s32 lbl_80580790;            /* 0 until his first frame is over */
extern s32 lbl_805808E0;            /* how far he looks for somebody to strike: an angle, */
extern f32 lbl_805808E4;            /* and a distance (Game/SnakeBlows.c) */
extern Vec4 lbl_805808E8;           /* SnakeActor.mLean, w: 1 */
extern Pad lbl_805808F8;            /* the pad he has while his own is off: nothing is pressed */
extern s32 lbl_80580924;            /* frames until snow falls off him again while he crawls */
extern s32 lbl_80580928;            /* more flags for ObjectNew when he is made */
extern f32 lbl_805809BC;            /* how much faster he falls while he rolls (a guess); 0 after each frame */
extern s32 lbl_80580A14;            /* how many shadows of his are seen in this frame (Game/SnakeShadow.c) */
extern u32 lbl_80580A8C;            /* a bit for each part of his body that guards can see */
extern f32 lbl_80580AA0;            /* the ground where he stood last */
extern s16 lbl_7F485758[];          /* the numbers of his motions with nothing in his hands (a guess) */

struct SnakeActor;
s32 SnakeGear(struct SnakeActor* self, s32 name);   /* 7F2B9BD4 */
void SnakeInJeep(void);             /* what the jeep does to his status and buttons */
void* NewSnake(s32 name, s32 where);    /* 7F2BB0B0  the script's command 0xF271B8 */

#endif
