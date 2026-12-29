#ifndef GAME_WIND_H
#define GAME_WIND_H

#include "Game/SmokePlume.h"

/* The stage's wind. Game/SmokePlume.h has where it blows and how strongly (lbl_7F47ED28, lbl_7F47ED38, lbl_80575900, lbl_7F47ED40). */
extern s32 lbl_80575904;            /* 1 during a gust */
extern Matrix lbl_80575908;         /* the wind's direction */
extern f32 lbl_80575D68;            /* 1 at a stage's start; the greater, the sooner things go with the wind (a guess) */

/* 7F20BAB0  the script's command, in the table of actors. Options, all with one number but 'r': 'i' how strong it is, 'j' how strong its
   gusts, 'r' its angles, 'a' how far it wavers about them, 'b' a gust begins in one of so many frames, 'c' how long it lasts.
   Messages: 0 stops it, 2 lets it be, others start it. NULL: no memory */
void* NewWind(s32 name, s32 script);

#endif
