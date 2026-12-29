#ifndef GAME_GAMETASK_H
#define GAME_GAMETASK_H

#include "Engine/GameState.h"
#include "Engine/Script.h"

/* The game's main actor: loads the stages one after the other, stops for the pause and for the end of a play, and passes the motors'
   strengths to the pads. */

enum {                              /* gPlayStop */
    kPlayStopped = 1,
    kPlayIsOver = 2,                /* Snake is dead, or what the script calls that */
    kPlayOverGoesOn = 4,            /* PlayOverContinue was called */
    kPlayEventSent = 0x10,
    kPlayOverShown = 0x20,          /* the "game over" screen was made */
    kPlayStageLoads = 0x40,
    kPlayOverByL = 0x80             /* the command's "l" */
};

/* The date and time as the PlayStation 2's library gives them, a decimal digit in each half of a byte. */
typedef struct ConsoleClock {
    u8 x0_;                         /* 0x0 */
    u8 mSecond, mMinute, mHour;     /* 0x1 */
    u8 x4_;                         /* 0x4 */
    u8 mDay, mMonth, mYear;         /* 0x5  the year since 2000 */
} ConsoleClock;
CHECK_SIZEOF(ConsoleClock, 8);

extern ConsoleClock gClock;         /* 80556CD8  see Game/TagNames.c */
extern s32 gPlayStopWait;           /* 80556CC4  frames until it goes on, -1: somebody else says when */
extern s32 gPlayStop;               /* 80556CC8 */
extern s32 gStageNow;               /* 80556CA8  the stage that runs (a guess) */
extern s32 lbl_80556CAC;            /* flags, cleared with every stage; guards set 8 and 0x10 (Game/GuardActs.c) */
extern s32 gPauseWanted;            /* 80556CCC  by the script, 1: pause, 2: its end */
extern s32 gPauseStays;             /* 80556CD0  frames until the player may end it */

extern s32 gPadMotors[4];           /* 7F4701F8  how strong each pad's motor runs in this frame */
extern s32 gPadMotors2[4];          /* 7F470208  the second motor */

void PadMotorSet(s32 pad, s32 strength);        /* 7F01F3F4  for this frame */
void PadMotor2Set(s32 pad, s32 strength);       /* 7F01F408  the second motor's strength goes nowhere: a GameCube pad has one */
void PadMotorAdd(s32 pad, s32 strength);        /* 7F01F41C */
void PadMotor2Add(s32 pad, s32 strength);       /* 7F01F438 */

void PlayEnd(void* by);                         /* 7F01F4AC  by isn't used */
void PlayEndAfter(s32 frames);                  /* 7F01F538 */
void PlayOver(void* by);                        /* 7F01F5E8  the same */
void PlayOverContinue(void* by);                /* 7F01F644  the "game over" screen may come now (a guess) */
void PlayStopForLoad(void);                     /* 7F01F67C */
void StageReload(s32 returns);                  /* 7F01F6E8  the stage of the last save */
void PlayRetry(s32 title);                      /* 7F01F794  0: again from the last save, 1: back to the title */

/* The script's functions; those with "InPlay" do nothing and return 0 while a stage is about to be loaded. */
s32 GameScriptRun(char* code, ScriptArgs* args);            /* 7F01FA10 */
s32 GameScriptRunInPlay(char* code, ScriptArgs* args);      /* 7F01FA30 */
s32 GameScriptCall(s32 name, ScriptArgs* args);             /* 7F01FA68 */
s32 GameScriptCallInPlay(s32 name, ScriptArgs* args);       /* 7F01FA88 */

void GameTaskInit(void);                        /* 7F020254  the first stage is "init" */

s32 PadOffCommand(void);                    /* 7F0205E8 */
s32 PadOnCommand(void);                     /* 7F020610 */

#endif
