#ifndef GAME_PLAYCODE_H
#define GAME_PLAYCODE_H

#include "types.h"

/* The codes that the game shows at its end, to be typed in somewhere else (a guess): numbers packed into words are given a checksum,
   scrambled with a random key and written as letters and digits. (The names are guesses.) */
void PlayCodeScramble4(u32* words);                         /* 7F2F841C  four words */
void PlayCodeScramble7(u32* words);                         /* 7F2F84B8  seven */
void PlayCodeToText(const u32* words, char* text, s32 halves, s32 letters);     /* 7F2F8584  a number of so many halfwords, A to Z */
void PlayCodeNoVowels(u8* text, s32 letters);             /* 7F2F8648  digits instead */

#endif
