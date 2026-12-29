#ifndef GAME_MANTISTHING_H
#define GAME_MANTISTHING_H

#include "Engine/Math.h"

struct Control;

/* The furniture of a room, thrown about without anybody touching it: Psycho Mantis's room (a guess, from what uses it). Each thing is an
 * actor (Game/MantisThing.c); what others need to find and move it is kept here. */

enum { kThings = 100 };

typedef struct ThingInfo {
    s32 mName;                      /* 0x00  hash; numbered ones follow each other */
    s32 mFlags;                     /* 0x04  kThing... */
    Vec4 mStart;                    /* 0x08  where it belongs */
    Angles mStartRotation;          /* 0x18 */
    struct Control* mControl;       /* 0x20  NULL: it is gone */
    s32 mWasHit;                    /* 0x24 */
    s32 mShakes;                    /* 0x28 */
    s32 mShakeTime;                 /* 0x2C  frames left */
    s32 mWasSmashed;                /* 0x30  its script runs when it ends */
} ThingInfo;
CHECK_SIZEOF(ThingInfo, 0x34);

enum {                              /* ThingInfo.mFlags, as far as they are known */
    kThingFlies = 0x10,             /* somebody moves it: it hurts */
    kThingStands = 0x20,            /* hits don't change it but by what they were */
    kThingWasHit = 0x40,
    kThingTouches = 0x80,           /* Snake is near while it flies */
    kThingBreaks = 0x100,           /* or is broken already */
    kThingTouched = 0x400,
    kThingIsPushed = 0x800,         /* it goes where mStep of the actor says and gives way to others */
    kThingBlows = 0x2000,           /* its touch counts as an explosion (a guess) */
    kThingKeepsLife = 0x8000,
    kThingIsFree = 0x10000          /* no ground, no walls */
};

extern ThingInfo gThings[kThings];                                  /* 80557954 */
extern s32 gThingCount;                                             /* 805578F0 */

ThingInfo* ThingFind(s32 name);                                     /* 7F04E8A4  NULL: there is none */
void* NewMantisThing(s32 name, s32 map);                            /* 7F0512F8  from a script */

/* A sound that isn't started again before "frames" have gone by. Only those of a list (Game/MantisSound.c) are heard at all. */
void SoundPlaySpaced(s32 sound, const Vec4* at, s32 kind, s32 frames);      /* 7F0513A0 */

/* Several things thrown at once (Game/MantisThrow.c). kind 4: all of them fly about, less: one after the other falls on Snake. */
enum { kThrowAll = 4 };
void* NewMantisThrow(s32 group, s32 kind);                          /* 7F053354  group 1 to 5; NULL: it is thrown already */
extern s32 gThrow1Done, gThrow2Done, gThrow3Done, gThrow4Done, gThrow5Done;     /* 80558DCC, DD4, DDC, DE4, DEC */

/* His other attacks. */
void* NewMantisCircle(void);                                        /* 7F043AA4  Game/MantisCircle.c */
extern s32 gMantisCircle;                                           /* 805577D8  1: they are up, 2: they circle; below 0: it shall end */
void* NewMantisSwap(void);                                          /* 7F056D58  Game/MantisSwap.c */
void* NewMantisBall(Matrix* from, s32 yaw);                         /* 7F0560B4  Game/MantisBall.c */

extern Vec4 lbl_805577FC;                                           /* where Mantis is (a guess) */
extern Vec4 lbl_805577C4;                                           /* the same, set later in the frame */
extern s32* lbl_805577F8;                                           /* Mantis's mFlags */
extern s32 lbl_805577B0;
extern s32 lbl_805577B8;                                            /* how often NewMantisOrbit's things were made; odd: they turn the other way */

/* Each attack has a number that is above 0 while it goes on; below 0 it shall end. */
extern s32 gMantisStomp;                                            /* Game/MantisStomp.c */
extern s32 gMantisThrow1, gMantisThrow2, gMantisThrow3;                /* Game/MantisThrow.c, by group */
extern s32 gMantisSwarm;                                            /* Game/MantisSwarm.c */
extern s32 gMantisFell1, gMantisFell2;                              /* Game/MantisSwarm.c  1: these things have fallen */
extern s32 gMantisSwap;                                             /* 80558E08  Game/MantisSwap.c */
extern s32 gMantisSwaps;                                            /* 80558E0C  how often it was done */
extern s32 gMantisSmashedA, gMantisSmashedB;                        /* 805578F4  Game/MantisThing.c  how often each picture was replaced */
extern s32 lbl_805816D0;                                            /* Game/MantisMagazines.c */

/* Three heavy things that rise and fall on Snake by turns (Game/MantisStomp.c). */
void* NewMantisStomp(void);                                         /* 7F0524F8  NULL: they do already */

/* Eleven magazines that shoot at Snake again and again (Game/MantisMagazines.c). kind 0, 2: until they are at one side of the room. */
void* NewMantisMagazines(s32 kind);                                 /* 7F34BD10  NULL: they do already, or there are none */

/* Two groups of five things that shoot at Snake by turns (Game/MantisSwarm.c). which 0: both; 1, 2: that one was hit and falls. */
void* NewMantisSwarm(s32 which);                                    /* 7F054BC4  NULL: they do already */

/* Buttons that don't work while Mantis has a hold of the player (Game/MantisButtons.c; a guess). */
void* NewButtonsOff(void);                                          /* 7F052614 */
void ButtonsTake(s32 buttons);                                      /* 7F0526A4 */
void ButtonsGive(s32 buttons);                                      /* 7F052708 */

#endif
