#ifndef GAME_RAT_H
#define GAME_RAT_H

#include "Engine/Math.h"

/* The rats that run about in a stage, each along a patrol of the stage's map (Game/Ground.h). */

enum { kRatMostPoints = 80, kRatMotionSits = 0, kRatMotionRuns = 1 };

enum {                              /* sounds */
    kRatSoundDies = 0x6AB,
    kRatSoundBursts = 0x6FC,        /* a guess */
    kRatSoundSqueaks = 0x726,
    kRatSoundStarts = 0x765,
    kRatSoundSteps = 0x82E
};

enum { kRatName = 0x1D494, kRatModel = 0x713A4F };          /* "rat": its motions */

#define kRatStuns 2LL                                       /* Target.mKind: it lies there for a while, */
#define kRatStuns2 0x400000000800LL                         /* and so with these, with another mark */
#define kRatHalf 183.0f                                     /* its marks are that much lower than its matrix */

/* Game/Rat.c: goes round forever. It comes back a few times when it was killed. */
void* NewRat(s32 name, s32 where);                          /* 7F210480  made from a script */

/* Game/RatFlees.c: sits there until Snake comes, then runs on to the next point; gone at the last one. */
void* NewRatFlees(s32 name, s32 where);                     /* 7F21127C  made from a script */

/* Game/RatThief.c: may have something that Snake needs. isThief: it falls out when the rat is killed, and the camera shows it; function:
   the script's, told where. route: which patrol; map: for what it drops */
void* NewRatThief(s32 name, s32 map, s32 route, s32 isThief, s32 function);     /* 7F212BE0 */

#endif
