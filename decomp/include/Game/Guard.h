#ifndef GAME_GUARD_H
#define GAME_GUARD_H

#include "Engine/Light.h"
#include "Game/AimTarget.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Target.h"
#include "Game/WeaponAction.h"

/* The two parts that the guards' actors have in common (7F0E6D08 to 7F0F1118, not written yet). Names are guesses where the comment
 * doesn't say more. */

struct GuardActs;
typedef void (*GuardFunc)(struct GuardActs* acts, s32 time);        /* what it does now; time: frames since it was set */
typedef s32 (*GuardCheckFunc)(struct GuardActs* acts);              /* 1: something else was begun */

/* Where a guard can be hit, and what that did to him. The functions that only deal with this get its address; everything else reads it as
 * a part of GuardActs, where it begins at 0x10: the numbers in the names and comments count from there. */
#define GUARD_HITS                                                                                                                      \
    Target mTarget;                 /* 0x0010  the whole guard */                                                                       \
    TargetTouch mTouch;             /* 0x00D0  mOther: who holds him; xc_: how, bits (see kHeld in Game/MerylAlly.h) */                 \
    TargetDamage mDamage;           /* 0x00E0 */                                                                                        \
    Target mTargets1[3];            /* 0x0100  parts of him, in three groups */                                                         \
    TargetDamage mDamage1[3];       /* 0x0340 */                                                                                        \
    Target mTargets2[3];            /* 0x03A0 */                                                                                        \
    TargetDamage mDamage2[3];       /* 0x05E0 */                                                                                        \
    Target mTargets3[8];            /* 0x0640 */                                                                                        \
    TargetDamage mDamage3[8];       /* 0x0C40 */                                                                                        \
    Target mTargets4[1];            /* 0x0D40 */                                                                                        \
    TargetDamage mDamage4[1];       /* 0x0E00 */                                                                                        \
    Target mTouchBox;               /* 0x0E20 */                                                                                        \
    Target* mHitTarget;             /* 0x0EE0  the one that was hit last, */                                                            \
    s32 mHitPart;                   /* 0x0EE4  its part of the object, */                                                               \
    Vec4 mHitFrom;                  /* 0x0EE8  and where that came from */                                                              \
    s16 xef8_;                      /* 0x0EF8 */                                                                                        \
    s16 mLifeFull;                  /* 0x0EFA  what the next four begin with */                                                         \
    s16 mFaintFull;                 /* 0x0EFC */                                                                                        \
    s16 xefe_;                      /* 0x0EFE */                                                                                        \
    s16 mWakeFull;                  /* 0x0F00 */                                                                                        \
    s16 mLife;                      /* 0x0F02  0: he is dead */                                                                         \
    s16 mFaint;                     /* 0x0F04  0: he is stunned */                                                                      \
    s16 xf06_;                      /* 0x0F06  below 0: dead as well */                                                                 \
    s16 mWake;                      /* 0x0F08  below 0: he sleeps */                                                                    \
    s16 xf0a_;                      /* 0x0F0A */                                                                                        \
    s16 xf0c_;                      /* 0x0F0C  flags; 1, 2: an arm, 4, 8: a leg is hurt (a guess) */                                    \
    s16 xf0e_;                      /* 0x0F0E */                                                                                        \
    s16 mSleepTime;                 /* 0x0F10  how long he lies there */                                                                \
    u8 xf12_[8];                    /* 0x0F12  hits, counted by kind; [4] to [7]: darts that put him to sleep (a guess) */              \
    s8 xf1a_[4];                    /* 0x0F1A  [1]: so many shots only make a sound (a guess) */                                        \
    s8 xf1e_[4];                    /* 0x0F1E */                                                                                        \
    s32 xf24_;                      /* 0x0F24  flags */                                                                                 \
    u64 mHitKind                    /* 0x0F28  Target.mKind of the last hit */

typedef struct GuardHits {
    GUARD_HITS;
} GuardHits;
CHECK_SIZEOF(GuardHits, 0xF20);
CHECK_OFFSETOF(GuardHits, mHitTarget, 0xED0);
CHECK_OFFSETOF(GuardHits, mLife, 0xEF2);

/* Two parts of GuardWork that GuardActs points to: from mModel, */
typedef struct GuardFiles {
    s32 mModel;                     /* 0x00 */
    s32 mGunModel;                  /* 0x04 */
    s32 x8_;
    s32 mMotions;                   /* 0x0C */
    s32 x10_;
    s32 x14_;                       /* 0x14  a name */
    u8 x18_[2];
    s16 mVoice;                     /* 0x1A  which of four */
    s32 x1c_;
} GuardFiles;
CHECK_SIZEOF(GuardFiles, 0x20);

/* and from mFace on. */
typedef struct GuardFace {
    s32 mShakes;                    /* 0x00  0x100, 0x1000: the pad shakes, or ends that (a guess) */
    s32 x4_;                        /* 0x04  1; the actors of his gun look at it */
    s32 mHolster;                   /* 0x08  which of two models he wears, 0: none (Game/Holster.c) */
    s32 mStars;                     /* 0x0C  the state that the actor of fn_7F3828F4 looks at (Game/Effects.h) */
    s32 x10_[2];
    s32 mLoads;                     /* 0x18  1: he holds a magazine */
    s32 mMarks;                     /* 0x1C  what fn_7F22DA88 was told last */
    s32 mDust;                      /* 0x20  1: he leaves tracks or the like (a guess) */
    s32* x24_;                      /* 0x24  GuardWork.xf4_ */
    WeaponAction mAction;           /* 0x28  of the magazine */
} GuardFace;
CHECK_SIZEOF(GuardFace, 0x50);

typedef struct GuardActs {
    void* mActor;                   /* 0x0000 */
    Control* mControl;              /* 0x0004 */
    Body* mBody;                    /* 0x0008 */
    s32 x0c_;
    union {
        GuardHits mHits;            /* 0x0010 */
        struct {
            GUARD_HITS;
        };
    };
    GuardFiles* mFiles;             /* 0x0F30 */
    GuardFace* mFace;               /* 0x0F34 */
    Lighting* mLighting;            /* 0x0F38 */
    f32 mHeightBefore;              /* 0x0F3C  mBody's mHeight, a frame ago */
    s16 mWantedYaw;                 /* 0x0F40  where it is to go, -1: nowhere */
    s16 xf42_;
    s16 xf44_;                      /* 0x0F44  not 0: it is over with being hit (a guess) */
    s16 xf46_;                      /* 0x0F46 */
    s16 mLies;                      /* 0x0F48  1: on his back, 2: on something, 0: neither (guesses) */
    s16 xf4a_[2];
    s16 mYawBefore;                 /* 0x0F4E  of the last frame */
    s16 mJerk;                      /* 0x0F50  counts down: frames that he still jerks from a hit */
    s16 mAimYaw;                    /* 0x0F52 */
    Vec4 mAimAt;                    /* 0x0F54 */
    s32 xf64_[4];
    s32 xf74_;
    u64 mFlags;                     /* 0x0F78  for this frame */
    u64 mFlagsBefore;               /* 0x0F80  of the last one */
    s32* xf88_;                     /* 0x0F88  GuardWork.x110_ and the word at 0x104 there */
    s32* xf8c_;
    s32 mTouchFlags;                /* 0x0F90  bits for this frame */
    s32 mTime;                      /* 0x0F94  frames since mFunc was set */
    u32 mHeldTime;                  /* 0x0F98  frames that he is held */
    s32 mNumbers[3];                /* 0x0F9C  the motion in each layer; the top two bits are flags. -1: none */
    s32 mMotionFiles[3];            /* 0x0FA8  and the file it is from */
    GuardCheckFunc mCheck;          /* 0x0FB4  1: it was hit or the like (a guess) */
    GuardCheckFunc mObey;           /* 0x0FB8  looks at mOrders */
    s32 mOrders;                    /* 0x0FBC  bits, for this frame */
    s32 xfc0_;
    s32 mMotion;                    /* 0x0FC4  the motion that a hit or a fall is to begin */
    s32 xfc8_;                      /* 0x0FC8 */
    s32 xfcc_;
    s32 xfd0_;
    s32 xfd4_;
    s16 xfd8_;
    s16 xfda_;                      /* 0x0FDA  1: stunned, 2: asleep, 3: neither (guesses) */
    s16 xfdc_;
    s16 xfde_;
    void* mMarks;                   /* 0x0FE0  the actor that fn_7F22DA88 (Game/Effects.h) talks to */
    void* mScars;                   /* 0x0FE4  from fn_7F2D8CF0 */
    u64 xfe8_;
    s32 xff0_[4];
    Target mBlow;                   /* 0x1000  hits others when he is thrown (a guess) */
    TargetDamage mBlowDamage;       /* 0x10C0 */
    u64 x10e0_;
    s16 x10e8_;
    s16 x10ea_[3];
    s32 x10f0_;
    s32* mMotionList;               /* 0x10F4  the numbers of his motions */
    Angles mAimTurn;                /* 0x10F8 */
    GuardFunc mFunc;                /* 0x1100 */
    s32 x1104_;
    s32 x1108_;
    void* mShake;                   /* 0x110C  from fn_7F2D2410 */
    f32 mSlow;                      /* 0x1110  not 0: his step is multiplied by it, for one frame */
    s32 mStepYaw;                   /* 0x1114  0 or more: his step goes that way, for one frame */
    s32 x1118_[2];
    s16 mNumber;                    /* 0x1120  in its squad (Game/Genome.h) */
    s16 x1122_;
    s32 x1124_;                     /* 0x1124 */
    s32 x1128_;                     /* 0x1128  counts down */
    u8 x112c_[4];
} GuardActs;
CHECK_SIZEOF(GuardActs, 0x1130);
CHECK_OFFSETOF(GuardActs, mFlags, 0xF78);
CHECK_OFFSETOF(GuardActs, mLife, 0xF02);
CHECK_OFFSETOF(GuardActs, mFiles, 0xF30);
CHECK_OFFSETOF(GuardActs, mNumbers, 0xF9C);
CHECK_OFFSETOF(GuardActs, mOrders, 0xFBC);
CHECK_OFFSETOF(GuardActs, mMarks, 0xFE0);
CHECK_OFFSETOF(GuardActs, mBlow, 0x1000);
CHECK_OFFSETOF(GuardActs, mFunc, 0x1100);
CHECK_OFFSETOF(GuardActs, mSlow, 0x1110);

typedef struct GuardWork {
    void* mActor;                   /* 0x000 */
    Control* mControl;              /* 0x004 */
    GuardActs* mActs;               /* 0x008 */
    Lighting* mLighting;            /* 0x00C */
    AimTarget mAim;                 /* 0x010 */
    void* x30_;                     /* 0x030  from NewShadow */
    union {
        GuardFiles mFiles;          /* 0x034 */
        struct {
            s32 mModel;             /* 0x034  name of its model, */
            s32 mGunModel;          /* 0x038  of its gun, */
            s32 x3c_;               /* 0x03C  not 0: his magazine is hidden while he doesn't load */
            s32 mMotions;           /* 0x040  and of its motions */
            s32 x44_;
            s32 x48_;               /* 0x048  a name */
            u8 x4c_[2];
            s16 mVoice;             /* 0x04E */
            s32 x50_;
        };
    };
    GuardFace mFace;                /* 0x054 */
    WeaponAction mGunAction;        /* 0x0A4 */
    s16 xcc_;                       /* 0x0CC */
    Body* mGun;                     /* 0x0D0 */
    Body* mMagazine;                /* 0x0D4  NULL: none */
    u8 xd8_[8];
    Object* mShadow;                /* 0x0E0  the simpler model that casts it, or NULL */
    void* xe4_;                     /* 0x0E4  TagNameEnd frees it (Game/TagNames.h) */
    u8 xe8_[4];
    s32 xec_;                       /* 0x0EC  flags for this frame; 0x20: see GenomeCheckRecovered */
    s16 xf0_;                       /* 0x0F0  goes to mVoice */
    s32 xf4_;                       /* 0x0F4 */
    s32 xf8_;                       /* 0x0F8  from fn_7F132E24, by his gun */
    u8 xfc_[8];
    s32 x104_[2];                   /* 0x104 */
    s32 x10c_;                      /* 0x10C  0 after every frame */
    s32 x110_;                      /* 0x110  flags; 1: his frame is left out, 2: his gun has a light, 4, 8, 0x20, 0x80: things that
                                              he wears (guesses) */
    s32 x114_;                      /* 0x114  flags; 1: he is hard to see, 0x20: no marks of bullets */
    s32 mAimFlags;                  /* 0x118  how he turns to mActs->mAimAt in this frame, see GuardTurnTo in Game/GuardWork.c */
    u8 x11c_[4];
    s32 mIsShown;                   /* 0x120 */
    s32 mLight;                     /* 0x124  of his gun: 0: off, 1, 2: on (guesses) */
    s32 mGunFlags;                  /* 0x128 */
    s32 x12c_;                      /* 0x12C  for x130_ */
    void* x130_;                    /* 0x130  from the file that MeshLagsFree is in, or NULL */
    u8 x134_[4];
    void* mHair;                    /* 0x138  a guess; BodyTieFree frees it */
    void* mGear;                    /* 0x13C  what hangs on his clothes: an actor */
} GuardWork;
CHECK_SIZEOF(GuardWork, 0x140);
CHECK_OFFSETOF(GuardWork, mFace, 0x54);
CHECK_OFFSETOF(GuardWork, xec_, 0xEC);
CHECK_OFFSETOF(GuardWork, mGunFlags, 0x128);

s32 fn_7F0E6D08(GuardWork* work, Control* control, Body* body, GuardActs* acts);           /* its targets */
s32 fn_7F0E7424(GuardWork* work, Control* control, GuardActs* acts);                        /* the end of its init; < 0: no */
void fn_7F0E7514(GuardWork* work, Body* body, s32 model, Control* control, Lighting* lighting);
void fn_7F0E785C(GuardWork* work, Body* body, Body* gun, s32 model, s32 r7);
void fn_7F0E7C68(GuardWork* work, Body* body, Body* magazine, s32 r6);                      /* a guess: what the gun is loaded with */
void fn_7F0E7CDC(GuardWork* work, GuardActs* acts, Control* control, Body* body, s32 life, s32 faint, s32 r9, s32* motions);     /* motions NULL: 0, 1, 2 .. */
void fn_7F0E8234(GuardWork* work);
void fn_7F0E82D0(GuardWork* work);
void fn_7F0E8418(GuardWork* work);
void fn_7F0E8C5C(GuardWork* work);                          /* its frame, before what the guard thinks: motion and place, */
void fn_7F0E8E28(GuardWork* work);
void fn_7F0E8E64(GuardWork* work);                          /* and after it: the targets go along */
void fn_7F0E91E0(GuardWork* work);                          /* its end */
void fn_7F0E92D8(GuardWork* work, Control* control, s32 name);
void fn_7F0E93A0(GuardWork* work, s32 motions, s32 r5);     /* sets these names */
s32 fn_7F0E9788(GuardWork* work);                           /* 1: something hit it (a guess) */
void fn_7F0E986C(GuardWork* work);                          /* its pose once more, before it is seen */
void GuardSetFunc(GuardActs* acts, GuardFunc func);         /* 7F0E9B3C */
void GuardSetFuncStop(GuardActs* acts, GuardFunc func);     /* 7F0E9B4C  and it doesn't turn any more */
void fn_7F0EB8FC(GuardActs* acts, s32 r4, s32 what);        /* tells fn_7F22DA88 (Game/Effects.h); r4 isn't used */
void GuardActsRun(GuardActs* acts);                         /* 7F0EAB94  calls mFunc */

/* GuardActs.c */
void fn_7F0E98B0(GuardHits* hits, s8 a, s8 b, s8 c, s8 d);              /* sets xf1a_ and xf1e_ */
void fn_7F0E98DC(GuardHits* hits, s16 life, s16 faint, s16 wake);       /* the start values, wake: twice mWake */
void fn_7F0E9960(GuardHits* hits, Control* control);                    /* a shot that only makes a sound (a guess) */
s32 fn_7F0E99F4(Target* targets, s32 count);                            /* which one was hit, -1: none; clears the ones before it */
void fn_7F0E9A50(GuardActs* acts, Control* control, Body* body);        /* sets it up */
void fn_7F0E9B10(GuardActs* acts, u64 flags);                           /* mFlags |= */
void fn_7F0E9B2C(GuardActs* acts, s32 flags);                           /* mTouchFlags |= */
void fn_7F0E9B6C(GuardActs* acts, s32 r4, s32* motions);                /* sets mMotionList */
void fn_7F0E9B74(GuardActs* acts);                                      /* forgets what hit him */
void fn_7F0E9BF4(GuardActs* acts);                                      /* of mTouch.xc_ only 0x100000 stays */
void fn_7F0E9C04(GuardActs* acts);                                      /* whoever holds him lets go */
void fn_7F0E9C44(GuardActs* acts);                                      /* fn_7F0E9B74 and fn_7F0E9CAC */
void fn_7F0E9C78(GuardActs* acts);                                      /* fn_7F0E9B74 and fn_7F0E9C04 */
void fn_7F0E9CAC(GuardActs* acts);                                      /* the same as fn_7F0E9C04, and mTouch.xc_ = 0 */
s32 fn_7F0E9E38(GuardActs* acts);                                       /* 1: there is a rail to fall over (a guess); he is turned to it */
void fn_7F0EA3D0(GuardActs* acts);                                      /* he lies as the ground slopes */
s32 fn_7F0EA478(GuardActs* acts);                                       /* 1: the same for a low wall that he touches */
s32 fn_7F0EA5CC(GuardActs* acts);                                       /* 1: a wall is behind him; he turns his back to it */
s32 fn_7F0EA63C(GuardActs* acts);                                       /* 1: like fn_7F0EA478, for walls near him */
s32 fn_7F0EA7A0(GuardActs* acts);                                       /* 1: he falls deep */
void fn_7F0EA838(GuardActs* acts);                                      /* changes his step by mSlow and mStepYaw */
void fn_7F0EA920(GuardActs* acts, s32 r4);                              /* he bleeds where he was hit */
void fn_7F0EA984(GuardActs* acts, s32 part, Vec4* way);                 /* something at that part (a guess: what a shot goes out by) */
void fn_7F0EAAB4(GuardActs* acts);                                      /* a mark where he was hit */
s32 fn_7F0EAC14(GuardActs* acts);                                       /* the numbers of motions: he stands, */
s32 fn_7F0EAC2C(GuardActs* acts);                                       /* walks, */
s32 fn_7F0EAC34(GuardActs* acts);                                       /* runs */
void fn_7F0EAC3C(GuardActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames);        /* a motion begins if it isn't that one */
void fn_7F0EAC64(GuardActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames);        /* always, and the layers above stop */
void fn_7F0EB7BC(GuardActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 hurt);      /* hurt 1 to 6: how his hurt limbs
                                                                           take part */
void fn_7F0EB7E8(GuardActs* acts, s32 time);                            /* begins to walk or run */
void fn_7F0EA410(GuardActs* acts);                                      /* he doesn't lean any more */
void fn_7F0EB940(GuardActs* acts, s32 what, s32 kind);                  /* fn_7F0EB8FC with xfda_ = kind */
void fn_7F0EB99C(GuardActs* acts);                                      /* a frame of mJerk */
void fn_7F0EBA50(GuardActs* acts);                                      /* the sounds of his steps */
/* GuardFuncs: */
void fn_7F0EBAE4(GuardActs* acts, s32 time);                            /* he lies */
void fn_7F0EBFC8(GuardActs* acts, s32 time);                            /* he dies where he lies */
void fn_7F0EC524(GuardActs* acts, s32 time);                            /* he falls deep */
void fn_7F0EC6A0(GuardActs* acts, s32 time);                            /* he is choked, */
void fn_7F0EC7FC(GuardActs* acts, s32 time);                            /* held, */
void fn_7F0EC930(GuardActs* acts, s32 time);                            /* killed by who holds him, */
void fn_7F0ECAC4(GuardActs* acts, s32 time);                            /* let go when he is stunned, */
void fn_7F0ECC14(GuardActs* acts, s32 time);                            /* or not, */
void fn_7F0ECD28(GuardActs* acts, s32 time);                            /* dragged; */
void fn_7F0ECEB4(GuardActs* acts, s32 time);                            /* he struggles, */
void fn_7F0ED000(GuardActs* acts, s32 time);                            /* breaks free, is */
void fn_7F0ED114(GuardActs* acts, s32 time);                            /* thrown, */
void fn_7F0ED314(GuardActs* acts, s32 time);                            /* falls, */
void fn_7F0ED7A4(GuardActs* acts, s32 time);                            /* is hit, */
void fn_7F0ED8BC(GuardActs* acts, s32 time);                            /* the same for three seconds, */
void fn_7F0ED980(GuardActs* acts, s32 time);                            /* sneezes or the like for ten (a guess) */
void fn_7F0EDAC0(GuardActs* acts, s32 time);                            /* sets out */

/* GuardHurt.c */
/* GuardFuncs: */
void fn_7F0EDCA4(GuardActs* acts, s32 time);                            /* he walks as xf46_ says */
void fn_7F0EE09C(GuardActs* acts, s32 time);                            /* stands */
void fn_7F0EE190(GuardActs* acts, s32 time);                            /* flinches from a hit */
void fn_7F0EE5A8(GuardActs* acts, s32 time);                            /* is thrown down */
void fn_7F0EE8C0(GuardActs* acts, s32 time);                            /* falls */
void fn_7F0EEC30(GuardActs* acts, s32 time);                            /* is in the air until he is on the ground */
void fn_7F0EED54(GuardActs* acts, s32 time);                            /* and dies there */
void fn_7F0EEE64(GuardActs* acts, s32 time);                            /* goes over a wall (fn_7F0EA478), */
void fn_7F0EEF88(GuardActs* acts, s32 time);                            /* the same (fn_7F0EA63C) */
void fn_7F0EF0AC(GuardActs* acts, s32 time);                            /* tumbles down a slope or stairs (a guess): begins, */
void fn_7F0EF18C(GuardActs* acts, s32 time);                            /* goes on, */
void fn_7F0EF2F4(GuardActs* acts, s32 time);                            /* and dies at the end */
void fn_7F0EF3E8(GuardActs* acts, s32 time);                            /* his back hits a wall (fn_7F0EA5CC), */
void fn_7F0EF4C8(GuardActs* acts, s32 time);                            /* and he sinks down on it */
void fn_7F0EF5D8(GuardActs* acts, s32 time);                            /* is pushed */
extern Vec4 lbl_7F479B28[8];                                            /* sizes of boxes */
void fn_7F0EF780(Target* target, s32 size);                             /* gives a box one of them */
s32 fn_7F0EF7B0(GuardActs* acts, s32 what);                             /* for one frame mBlow hits others; 0: a blow, 1, 2: his body */
void fn_7F0EF90C(Target* attack, Target* target, void* data);           /* a TargetFunc: one of his boxes was hit; data: GuardHits */
void fn_7F0EF9E8(Target* attack, Target* target, void* data);           /* the same for mTouchBox */
s32 fn_7F0EFA40(GuardActs* acts);                                       /* what the hits in his parts do; 1: something else was begun */
s32 fn_7F0F1118(GuardActs* acts);                          /* a GuardCheckFunc */
s32 fn_7F0F1DD0(s16 yaw);                                   /* 1: Snake hides and looks another way (a guess) */

#endif
