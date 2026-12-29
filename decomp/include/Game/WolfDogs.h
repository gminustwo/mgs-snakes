#ifndef GAME_WOLFDOGS_H
#define GAME_WOLFDOGS_H

#include "Engine/Actor.h"
#include "Engine/Vector.h"
#include "Game/AimTarget.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Radar.h"
#include "Game/Target.h"

/* The wolf dogs of the caves (a guess: three animals that sniff, growl, bite and take a liking to Snake). One actor runs them all; 0 and 1
 * are alike, 2 has another model, other sounds and other motions. Three units share it: what comes before 7F442808, WolfDogsActs.c and
 * what comes after 7F447888. */

enum { kWolfDogs = 3 };

typedef struct WolfDogs {
    Actor mActor;                   /* 0x0000 */
    s32 mMap;                       /* 0x0030  its bit */
    s32 mName;                      /* 0x0034 */
    u8 x38_[8];
    PlaceControl mControls[kWolfDogs];    /* 0x0040 */
    Body mBodies[kWolfDogs];        /* 0x04F0 */
    s32 x574_[kWolfDogs];           /* 0x0574 */
    struct Model* mModel;           /* 0x0580  the model of 0 and 1 */
    struct Model* mModelLast;       /* 0x0584  the one that the last one has */
    Motion* mMotions[kWolfDogs];    /* 0x0588  the bodies' motions, kept while a body has none */
    Angles mTurns0[kWolfDogs][56];  /* 0x0594  given to fn_7F042C1C */
    Angles mTurns[kWolfDogs][28];   /* 0x0AD4  angles for the bones */
    Vec4 xd74_[kWolfDogs];          /* 0x0D74  where it stood when it began to do something */
    Lighting mLighting[kWolfDogs];  /* 0x0DA4 */
    u8 xf24_[0xC];
    Target mTargets[kWolfDogs];     /* 0x0F30 */
    Target mHeadTargets[kWolfDogs]; /* 0x1170  a guess */
    Target mAttacks[kWolfDogs];     /* 0x13B0  its bite */
    TargetDamage x15f0_[kWolfDogs]; /* 0x15F0 */
    TargetDamage x1650_[kWolfDogs]; /* 0x1650 */
    AimTarget mAimTargets[kWolfDogs];       /* 0x16B0 */
    Target mParts[kWolfDogs][10];   /* 0x1710 */
    RadarMark mMarks[kWolfDogs];    /* 0x2D90 */
    void* mSigns[kWolfDogs];        /* 0x2DFC  for fn_7F22DA88: what it has over its head */
    s32 mBreaths[kWolfDogs];        /* 0x2E08  fn_7F3828F4's (Eyelids.c): 1: open, 5: shut (a guess) */
    s32 mSleepTime;                 /* 0x2E14  by difficulty */
    s16 mLast;                      /* 0x2E18  the number of the last one */
    s16 mWayCounts[2];              /* 0x2E1A  points of the way that it walks, */
    s16 mWayNexts[2];               /* 0x2E1E  the one it goes to, */
    s16 mWayBefores[2];             /* 0x2E22  the one it comes from, */
    Angles mWays[2][32];            /* 0x2E26  the points; w is something else */
    s32 x3028_[kWolfDogs];          /* 0x3028 */
    s32 mMotionNumbers[kWolfDogs];  /* 0x3034  what it plays */
    s16 x3040_[4];                  /* 0x3040 */
    s32 mPlaces[kWolfDogs];         /* 0x3048  see Game/Ground.h */
    s32 mLifeMost;                  /* 0x3054  the script's option 'l' */
    s32 x3058_[kWolfDogs];          /* 0x3058 */
    s32 x3064_;                     /* 0x3064 */
    s32 x3068_[kWolfDogs];          /* 0x3068 */
    s32 x3074_[kWolfDogs];          /* 0x3074  how often motion 1 or 12 began again */
    s32 x3080_[kWolfDogs];          /* 0x3080 */
    s32 x308c_[kWolfDogs];          /* 0x308C */
    s32 mActs[kWolfDogs];           /* 0x3098  what it does: fn_7F44A3CC's cases */
    s32 mActsBefore[kWolfDogs];     /* 0x30A4 */
    s32 mSteps[kWolfDogs];          /* 0x30B0  how far it is with that */
    s32 mDistances[kWolfDogs];      /* 0x30BC  to Snake */
    s32 mApart[kWolfDogs];          /* 0x30C8  how far it is between 0 and 1, 0 and 2 (a guess), 1 and 2 (a guess) */
    Angles mToSnake[kWolfDogs];     /* 0x30D4 */
    s32 x30ec_[kWolfDogs];          /* 0x30EC  each act has its own use for these two, */
    s32 mTimes[kWolfDogs];          /* 0x30F8  this one counts down */
    s32 mFrames[kWolfDogs];         /* 0x3104 */
    s32 x3110_[kWolfDogs];          /* 0x3110 */
    s32 mGlows[kWolfDogs];          /* 0x311C  0 to 0xFF; goes slowly to what an act wants */
    s32 x3128_[kWolfDogs];          /* 0x3128 */
    s32 x3134_[kWolfDogs];          /* 0x3134 */
    s32 mIsTame[kWolfDogs];         /* 0x3140  a guess: 1: it is friendly, as with an item it likes */
    s32 x314c_[kWolfDogs];          /* 0x314C */
    s32 x3158_[kWolfDogs];          /* 0x3158  counts down */
    s32 mIsShown[kWolfDogs];        /* 0x3164 */
    s32 mIsGone[kWolfDogs];         /* 0x3170  a guess: 1 */
    u8 x317c_[8];
    s32 mFollowed;                  /* 0x3184  the one that 2 runs after, 0 or 1 */
    s32 mGoalPlace;                 /* 0x3188 */
    u8 x318c_[4];
    Vec4 mGoal;                     /* 0x3190 */
    u8 x31a0_[4];
    s32 x31a4_;                     /* 0x31A4 */
    s32 mIsAngry;                   /* 0x31A8  a guess */
    s32 x31ac_;                     /* 0x31AC  how long still */
    s32 x31b0_;                     /* 0x31B0  frames that Snake crouches on the pad's side (fn_7F43FE98) */
    s32 mScene;                     /* 0x31B4  the script's option 's': 0 the play */
    s32 x31b8_;                     /* 0x31B8  1: they are kind to Snake */
    s32 x31bc_;                     /* 0x31BC */
    s32 x31c0_;                     /* 0x31C0 */
    s32 x31c4_;                     /* 0x31C4 */
    s32 x31c8_;                     /* 0x31C8  counts down, -1: off */
    s32 x31cc_;                     /* 0x31CC  the one that has something special going on, -1: none */
    s32 x31d0_;                     /* 0x31D0 */
    s32 x31d4_;                     /* 0x31D4 */
    u8 x31d8_[0xCC];
    s32 mSnakePlace;                /* 0x32A4 */
    Vec4 mTarget;                   /* 0x32A8  whom they go to: Snake, or Meryl */
    u8 x32b8_[4];
    s32 mMotionTable[32];           /* 0x32BC  the motions of 0 and 1 by what they are for, */
    s32 mMotionTable2[32];          /* 0x333C  and those of 2 */
    u8 x33bc_[0x28];
    s32 x33e4_;                     /* 0x33E4 */
    s32 x33e8_;                     /* 0x33E8 */
    s32 mSounds[kWolfDogs];         /* 0x33EC  the voices that play */
    s32 x33f8_;                     /* 0x33F8 */
    u8 x33fc_[0x20];
    Vec4 x341c_;                    /* 0x341C */
    Vec4 x342c_;                    /* 0x342C */
    s32 x343c_;                     /* 0x343C */
    s32 x3440_;                     /* 0x3440 */
    struct Camera* mCamera;         /* 0x3444 */
    s32 x3448_;                     /* 0x3448 */
    s32 x344c_;                     /* 0x344C  a height that Snake's is compared with */
    s32 mDeaths;                    /* 0x3450 */
    s32 mDeathsMost;                /* 0x3454  the script's option 'd' */
    s32 x3458_;                     /* 0x3458  the script's option 'c' */
    s32 x345c_;                     /* 0x345C  1: x3460_ is set, by the option 'p' */
    Vec4 x3460_;                    /* 0x3460 */
    s32 mFunction;                  /* 0x3470  of the script, -1: none; option 'h' */
    s32 x3474_;                     /* 0x3474  2 ducks its head when this has counted down */
    s32 x3478_;                     /* 0x3478  counts up */
    s32 x347c_;                     /* 0x347C  flags for the actor of fn_7F176E10 */
    s32 x3480_;                     /* 0x3480 */
    s32 x3484_;                     /* 0x3484  counts down */
    s32 x3488_;                     /* 0x3488 */
    s32 x348c_;                     /* 0x348C */
    s32 mItemFunction;              /* 0x3490  of the script, -1: none; option 'o'. Gets x3494_ */
    s32 mItemsMarked;               /* 0x3494  1: item 16, 2: item 22, 4: item 23 carry the scent (the boxes, a guess) */
    u8 x3498_[0x18];
    s32 x34b0_[kWolfDogs];          /* 0x34B0 */
    s32 x34bc_[kWolfDogs];          /* 0x34BC */
    s32 x34c8_[kWolfDogs];          /* 0x34C8 */
    Vec4 x34d4_[kWolfDogs];         /* 0x34D4  where it runs away to */
    void* x3504_[2];                /* 0x3504 */
    u8 x350c_[4];
} WolfDogs;
CHECK_SIZEOF(WolfDogs, 0x3510);
CHECK_OFFSETOF(WolfDogs, mBodies, 0x4F0);
CHECK_OFFSETOF(WolfDogs, mTurns, 0xAD4);
CHECK_OFFSETOF(WolfDogs, mTargets, 0xF30);
CHECK_OFFSETOF(WolfDogs, mAimTargets, 0x16B0);
CHECK_OFFSETOF(WolfDogs, mMarks, 0x2D90);
CHECK_OFFSETOF(WolfDogs, mLast, 0x2E18);
CHECK_OFFSETOF(WolfDogs, mPlaces, 0x3048);
CHECK_OFFSETOF(WolfDogs, mActs, 0x3098);
CHECK_OFFSETOF(WolfDogs, mSteps, 0x30B0);
CHECK_OFFSETOF(WolfDogs, mGoal, 0x3190);
CHECK_OFFSETOF(WolfDogs, mMotionTable, 0x32BC);
CHECK_OFFSETOF(WolfDogs, mSounds, 0x33EC);
CHECK_OFFSETOF(WolfDogs, mCamera, 0x3444);
CHECK_OFFSETOF(WolfDogs, x34d4_, 0x34D4);

/* what comes before 7F442808 */
void fn_7F43D6D0(WolfDogs* self, s32 i, const Vec4* at, s32 sound, s32 volume);         /* plays it there */
void fn_7F43D888(Angles* turn, Angles* goal, s32 share);    /* a 1/share of the way there */
s32 fn_7F43DA60(s32 angle, s32 goal, s32 step);             /* the angle, that much nearer */
void fn_7F43DB94(const Vec4* at);                           /* tells Snake's status that one is near him */
s32 fn_7F43DC78(WolfDogs* self);                            /* 1: 2 sees x3460_ */
void fn_7F43D834(Body* body, Angles* turns);                /* turns its 28 bones */
void fn_7F43DAFC(WolfDogs* self);                           /* begins mCamera */
s32 fn_7F43DD48(WolfDogs* self, s32 i);                     /* 0: it is busy */
s32 fn_7F43DDD4(s32 target);                                /* which bone one of mParts is on */
void fn_7F43EF58(WolfDogs* self, s32 i);                    /* its steps as it walks */
void fn_7F43F0D4(WolfDogs* self);                           /* the pad shakes for x3448_ frames */
void fn_7F43F140(WolfDogs* self, s32 i);                    /* 0 and 1 give way to each other */
void fn_7F43F440(WolfDogs* self);                           /* its messages */
void fn_7F43FE98(WolfDogs* self);
void fn_7F44043C(WolfDogs* self, s32 i);                    /* the head turns to Snake (a guess) */
void fn_7F4406B8(WolfDogs* self, s32 i, s32 maps);          /* sets its targets up */
void fn_7F440F80(WolfDogs* self, s32 i);                    /* and moves them with it */
void fn_7F44107C(WolfDogs* self, s32 i);                    /* its field of view, */
void fn_7F441100(WolfDogs* self, s32 i);                    /* only the direction */
s32 fn_7F4414D8(WolfDogs* self, s32 i);                     /* 1: it sees Snake */
void fn_7F441938(WolfDogs* self, s32 i);                    /* two acts */
void fn_7F4420F8(WolfDogs* self, s32 i);
void fn_7F43F010(WolfDogs* self, s32 i);                    /* sound 0x7CB every 16 frames */
void fn_7F43F07C(WolfDogs* self, s32 i);                    /* hides it, */
void fn_7F43F0A8(WolfDogs* self, s32 i);                    /* shows it */
void fn_7F43F738(WolfDogs* self, s32 count, s32 i);         /* clears so many of mTurns */
s32 fn_7F43F774(WolfDogs* self, s32 step, s32 i);           /* not 0: it does something else now */
void fn_7F43FCAC(WolfDogs* self, s32 i);
void fn_7F43FEC8(WolfDogs* self, s32 i, s32 force);
s32 fn_7F440198(WolfDogs* self, s32 i);                     /* 1: it is 1, and 0 is near */
void fn_7F4401C4(WolfDogs* self, s32 i, s32 force);         /* bites */
s32 fn_7F440300(Angles* from, Angles* to, Angles* turn);    /* how far it is, and the angles that way */
void fn_7F440560(WolfDogs* self, s32 i, s32 kind);
void fn_7F441060(s32* value, s32 goal, s32 share);
void fn_7F44112C(WolfDogs* self, s32 motion, s32 step, s32 i);      /* plays it; at its end the next step */
void fn_7F441228(WolfDogs* self, s32 motion, s32 frames, s32 i);
void fn_7F4412B8(WolfDogs* self, s32 motion, s32 motion2, s32 step, s32 i);     /* at its end begins the second one as well */
void fn_7F4413B4(WolfDogs* self, s32 motion, s32 step, s32 rareStep, s32 i, s32 chance);        /* one in chance: the rare step */
void fn_7F441708(WolfDogs* self, s32 act, s32 step);        /* all of them do this now */
void fn_7F441754(WolfDogs* self, s32 i);                    /* Snake bleeds */
void fn_7F441874(WolfDogs* self, s32 i);

/* WolfDogsActs.c: one for each act; fn_7F44A3CC calls them */
void fn_7F442808(WolfDogs* self, s32 i);
void fn_7F442D00(WolfDogs* self, s32 i);
void fn_7F443118(WolfDogs* self, s32 i);
void fn_7F444100(WolfDogs* self, s32 i);
void fn_7F4447A4(WolfDogs* self, s32 i);
void fn_7F4448A4(WolfDogs* self, s32 i);
void fn_7F445500(WolfDogs* self, s32 i);
void fn_7F445920(WolfDogs* self);
void fn_7F445968(WolfDogs* self, s32 i);
void fn_7F4462B8(WolfDogs* self, s32 i);
void fn_7F4467E4(WolfDogs* self, s32 i);
void fn_7F446BA8(WolfDogs* self, s32 i);
void fn_7F447788(WolfDogs* self, s32 i);
void fn_7F447888(WolfDogs* self, s32 i);

/* WolfDogsThink.c */
void* NewWolfDogs(s32 name, s32 map);                        /* 7F44C554 */

#endif
