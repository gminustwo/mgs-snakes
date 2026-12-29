#ifndef GAME_PARTICLES_H
#define GAME_PARTICLES_H

#include "Engine/Math.h"

/* The effects' own small library: clouds of sprites (Game/SpriteCloud.c), clouds of streaks (Game/StreakCloud.c), clouds of lines, some
   math (Game/ParticleMath.c) and phases (Game/Phases.c). Each cloud is an actor. */

/* What an effect does now: one of a list of phases, each with a function that begins it and one for every frame. */
typedef struct PhaseFuncs {
    void (*mBegin)(void* owner);                            /* 0x0  or NULL */
    u8 (*mUpdate)(void* owner);                             /* 0x4  or NULL; 0: it is over */
} PhaseFuncs;

typedef struct Phases {
    void* mOwner;                                           /* 0x00 */
    s16 mCount;                                             /* 0x04 */
    u16 mPhase;                                             /* 0x06 */
    PhaseFuncs* mFuncs;                                     /* 0x08 */
    s32 mFrames;                                            /* 0x0C  updates since it began */
    f32 mTime;                                              /* 0x10  FrameTime added up */
} Phases;
CHECK_SIZEOF(Phases, 0x14);

void PhasesInit(Phases* phases, void* owner, PhaseFuncs* funcs, s32 count);         /* 7F3F1588  sets it up, in phase 0 */
void PhasesBegin(Phases* phases, s32 phase);                                        /* 7F3F15B0  begins one */
u8 PhasesRun(Phases* phases);                                                       /* 7F3F1608  its frame */
f32 PhasesTime(Phases* phases);                                                     /* 7F3EEDEC  mTime */
u32 PhasesFrames(Phases* phases);                                                   /* 7F3EEE3C  mFrames */
u16 PhasesNow(Phases* phases);                                                      /* 7F3FD2EC  mPhase */

/* What makes a cloud. */
typedef struct CloudSetup {
    s32 mKind;                      /* 0x0 */
    s32 mCount;                     /* 0x4  as many at once */
    s32 mBlend;                     /* 0x8  BlendMode */
} CloudSetup;
CHECK_SIZEOF(CloudSetup, 0xC);

/* A cloud of sprites. Each has a number; the functions that change one return 0 if there is none with it. */
void* NewSpriteCloud(s32 kind, u16 count, s32 blend);                               /* 7F3EF1A4  NULL: no memory */
void SpriteCloudFree(void* cloud);                                                  /* 7F3EF270  its end; NULL may be given */
void SpriteCloudPlace(void* cloud, const Matrix* place);                            /* 7F3EF298  its places are relative to it */
void SpriteCloudClear(void* cloud);                                                 /* 7F3EF2C4  all of them go */
void SpriteCloudRun(void* cloud, s32 on);                                         /* 7F3EF310  1: its frames last as long as FrameTime says */
void SpriteCloudShow(void* cloud, u8 isShown);                                      /* 7F3EF318 */
s32 SpriteCloudAdd(void* cloud, const Vec4* at, const Vec4* size, s16 alpha);       /* 7F3EF348  a new one: its number, -1: all are in use */
s32 SpriteCloudRemove(void* cloud, s32 number);                                     /* 7F3EF450 */
s32 SpriteCloudMove(void* cloud, s32 number, const Vec4* place);                    /* 7F3EF498 */
/* added every frame: the speed to its place, the pull to the speed, the growth to its size, the fade to its alpha, the spin to its turn */
s32 SpriteCloudSetSpeed(void* cloud, s32 number, const Vec4* speed);                /* 7F3EF4E0 */
s32 SpriteCloudSetPull(void* cloud, s32 number, const Vec4* pull);                  /* 7F3EF528 */
s32 SpriteCloudSetSize(void* cloud, s32 number, const Vec4* size);                  /* 7F3EF570 */
s32 SpriteCloudSetColor(void* cloud, s32 number, u8 r, u8 g, u8 b);                 /* 7F3EF5B8 */
s32 SpriteCloudSetAlpha(void* cloud, s32 number, u8 alpha);                         /* 7F3EF5FC */
s32 SpriteCloudSetGrowth(void* cloud, s32 number, const Vec4* growth);              /* 7F3EF654 */
s32 SpriteCloudSetFade(void* cloud, s32 number, f32 fade);                          /* 7F3EF69C */
s32 SpriteCloudSetTurn(void* cloud, s32 number, f32 turn);                          /* 7F3EF6C8  radians */
s32 SpriteCloudSetSpin(void* cloud, s32 number, f32 spin);                          /* 7F3EF6F4 */
u8 SpriteCloudHas(void* cloud, s32 number);                                         /* 7F3EF720 */

/* A cloud of streaks: textured strips that lie along their speed. */
void* NewStreakCloud(s32 kind, u16 count, s32 blend);                               /* 7F3F06C4  NULL: no memory */
void StreakCloudFree(void* cloud);                                                  /* 7F3F0790  not NULL */
void StreakCloudPlace(void* cloud, const Matrix* place);                            /* 7F3F07B0 */
void StreakCloudClear(void* cloud);                                                 /* 7F3F07DC */
void StreakCloudRun(void* cloud, s32 on);                                           /* 7F3F0828 */
s32 StreakCloudAdd(void* cloud, const Vec4* at, const Vec4* size, s16 alpha);       /* 7F3F0830  size: length and width */
s32 StreakCloudRemove(void* cloud, s32 number);                                     /* 7F3F0910 */
s32 StreakCloudSetSpeed(void* cloud, s32 number, const Vec4* speed);                /* 7F3F0958 */
s32 StreakCloudSetPull(void* cloud, s32 number, const Vec4* pull);                  /* 7F3F09A0 */
s32 StreakCloudSetColor(void* cloud, s32 number, u8 r, u8 g, u8 b);                 /* 7F3F09E8 */
void StreakCloudShow(void* cloud, u8 isShown);                                      /* 7F3F0A2C */

/* A cloud of lines, each through its last three places (Game/LineCloud.c). */
void* NewLineCloud(u16 count);                                                      /* 7F3F6964  NULL: no memory */
void LineCloudFree(void* cloud);                                                    /* 7F3F6A18  not NULL */
void LineCloudPlace(void* cloud, const Matrix* place);                              /* 7F3F6A38 */
void LineCloudClear(void* cloud);                                                   /* 7F3F6A64  all of them go */
void LineCloudRun(void* cloud, u8 on);                                              /* 7F3F6A90 */
void LineCloudShow(void* cloud, u8 isShown);                                        /* 7F3F6A98 */
u8 LineCloudAdd(void* cloud, Vec4* at, Vec4* speed, Vec4* push, s32 life, u8 r, u8 g, u8 b, u8 a);  /* 7F3F6AC8  0: all are in use */

/* Game/ParticleMath.c */
f32 RestOf(f32 x, f32 of);                                  /* 7F3F03F0  what a division leaves */
f32 TurnWithin(f32 turn);                                   /* 7F3F0430  0 to a full turn, in radians */
f32 LengthOf(const Vec4* way);                              /* 7F3F0488 */
f32 LengthFlat(const Vec4* way);                            /* 7F3F04C8  without y */
f32 DistanceBetween(const Vec4* a, const Vec4* b);          /* 7F3F04FC */
u64 BlendMode(s32 kind);                                    /* 7F3F054C  Prim.mAlpha: 0: 0x44, 1: 0x48, 2: 0x42 */
u32 ColorBrightened(u32 color);                             /* 7F3F0568  by a tenth of its strongest part; what was weakest gains most */
s32 FramesOf(s32 frames);                                   /* 7F3FB304  (Game/Fireball.c) that many of 1/60 s, in frames as long as lbl_7F47E5D0 says */
u8 EffectsAreFull(void);                                    /* 7F3F06A4  0: gState->mFlags has 8, no blood and the like */

#endif
