#ifndef GAME_MERYLALLY_H
#define GAME_MERYLALLY_H

#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Engine/Pad.h"
#include "Game/AllyWay.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/FigureTargets.h"
#include "Game/LifeBar.h"
#include "Game/Meryl.h"
#include "Game/Radar.h"
#include "Game/Target.h"

/* Meryl while she goes along with Snake, and while Psycho Mantis has her. (The Meryl of Game/Meryl.h is another actor.) It was one source
   file; here MerylAllyGun.c, MerylAlly.c (makes her, her frame), MerylAllyActs.c (what she can do) and MerylAllyMoves.c (falls, holds,
   and what she does in each of her modes). Meanings are guesses from the code where no more is said. */

struct MerylAlly;

/* What she does now: called every frame, time counts from 0. Set by fn_7F07CF30. */
typedef void (*MerylAct)(struct MerylAlly* self, s32 time);

enum {                              /* mScene, the script's option s */
    kAllyScene4 = 4                 /* the second controller moves her */
};

/* mMode, the script's option m */
enum {
    kAllyFollows = 0,
    kAllyWarns = 1,                 /* only says something when Snake comes near */
    kAllyIsWatched = 2,             /* counts how long Snake is close and looks (MerylAllyMoves.c) */
    kAllyHidden = 3,
    kAllyPossessed = 4,             /* Mantis moves her: shoots at Snake */
    kAllyGetsUp = 5,
    kAllyShootsHerself = 6,
    kAllyLies = 7,
    kAllyDown = 8
};

/* Who holds or drags her. Others write into it. */
typedef struct AllyHolder {
    Control* mControl;              /* 0x0 */
    s32 x4_;
    void* x8_;                      /* 0x8  NULL when she is free */
    s32 mFlags;                     /* 0xC  1: she got away, 0x20000: she is out */
} AllyHolder;

enum {                              /* mHeldFlags */
    kHeldEnds = 1,
    kHeldFront = 0x10,              /* from the front (or the back) */
    kHeldPulled = 0x100,            /* is being dragged now */
    kHeldThrown = 0x4000
};

typedef struct MerylAlly {
    Actor mActor;                   /* 0x0000 */
    Control mControl;               /* 0x0030 */
    u8 x110_[0x14];
    u16 mZoneCount;                 /* 0x0124  see fn_7F07D180, which Snake's control goes through as well */
    u32 mZones[1];                  /* 0x0128 */
    u8 x12c_[0x94];
    Body mBody;                     /* 0x01C0 */
    void* mShake;                   /* 0x01EC */
    s32 mShakeStrength;             /* 0x01F0  1, 2, 3; 0: none */
    s32 mShakeAll;                  /* 0x01F4 */
    void* x1f8_;                    /* 0x01F8  fn_7F2D8CF0 */
    u8 x1fc_[0xA8];
    Angles mTurns[21];              /* 0x02A4  of her bones */
    Lighting mLighting;             /* 0x034C */
    void* x3cc_;                    /* 0x03CC  an actor that ends with her, or NULL */
    Target mTargets[kFigureTargets];        /* 0x03D0 */
    Target mTouch;                  /* 0x0D90 */
    Target mBlow;                   /* 0x0E50  hits Snake */
    TargetDamage mDamage;           /* 0x0F10  her life; mTargets point to it */
    TargetDamage mBlowDamage;       /* 0x0F30 */
    u8 xf50_[8];
    AllyHolder* mHolder;            /* 0x0F58  or NULL */
    s32 mHeldFlags;                 /* 0x0F5C */
    s32 mHeldTime;                  /* 0x0F60 */
    s32 mChokes;                    /* 0x0F64 */
    void* mGun;                     /* 0x0F68 */
    u8 xf6c_[4];
    u64 mGunBits;                   /* 0x0F70 */
    s16 mShots;                     /* 0x0F78  7 at first */
    s16 mShootStep;                 /* 0x0F7A */
    void* mStealth;                 /* 0x0F7C  an actor */
    u16 mScene;                     /* 0x0F80 */
    u8 xf82_[2];
    u16 mMode;                      /* 0x0F84 */
    s16 mNextMode;                  /* 0x0F86 */
    s32 mModeTime;                  /* 0x0F88 */
    s32 mState;                     /* 0x0F8C  bits */
    s32 mState2;                    /* 0x0F90  bits */
    MerylAct mAct;                  /* 0x0F94 */
    u8 xf98_[8];
    s32 mActTime;                   /* 0x0FA0 */
    u8 xfa4_[4];
    f32 xfa8_;                      /* 0x0FA8  her step up or down */
    u8 xfac_[8];
    s16 mHideTime;                  /* 0x0FB4 */
    s16 mLies;                      /* 0x0FB6  she is on the floor */
    Vec4 mToSnake;                  /* 0x0FB8 */
    s32 mSnakeDistance;             /* 0x0FC8 */
    AllyWay mWay;                   /* 0x0FCC */
    LifeBar mLifeBar;               /* 0x1000 */
    RadarMark mMark;                /* 0x1068 */
    u8 x108c_[0xC];
    s32 mAreas[5];                  /* 0x1098  the option t: names of zones */
    s16 x10ac_, x10ae_, x10b0_, x10b2_;     /* 0x10AC */
    s16 mSafeTime;                  /* 0x10B4 */
    s16 mStep;                      /* 0x10B6  of what she does */
    s16 mStepTime;                  /* 0x10B8 */
    s16 mFall;                      /* 0x10BA  how she fell: 1 on her back, 2 on her face, 3 sideways (guesses) */
    s16 mWatchedTime;               /* 0x10BC */
    s16 x10be_;                     /* 0x10BE  1: she has been at her post */
    s32 mVoice;                     /* 0x10C0  what she says */
    Vec4 mPost;                     /* 0x10C4  the option v */
    Pad* mPad;                      /* 0x10D4 */
    s32 mOptionE;                   /* 0x10D8 */
    s32 x10dc_;
    s32 mTexts[19];                 /* 0x10E0  the option c: a subtitle for each voice */
    s32 mVoices[19];                /* 0x112C */
    s32 mScripts[12];               /* 0x1178  the option r: functions of the script */
    s32 mSteps[8];                  /* 0x11A8  the option f: sounds of steps */
    void* mSwing[2];                /* 0x11C8 */
    s32 mLife;                      /* 0x11D0  the option l */
    s32 mStamina;                   /* 0x11D4 */
    s32 mHeldKind;                  /* 0x11D8  what Snake does with her: 0x13, 0x14, 0x15 */
    void* mGear;                    /* 0x11DC */
    TagPocket mTag;                  /* 0x11E0 */
    s32 mBlowKind;                  /* 0x120C  2: Snake stands, 1: he doesn't; 0: not chosen */
    s32 mStrikesBack;               /* 0x1210 */
    s32 x1214_;
    s32 mMarksKind;                 /* 0x1218 */
    void* mMarks;                   /* 0x121C */
    s32 x1220_;                     /* 0x1220 */
    s32 x1224_;
    s32 mSpeaks;                    /* 0x1228 */
    s32 mFirstPersonTime;           /* 0x122C */
    s32 mFirstPersonMost;           /* 0x1230 */
    void* x1234_;                   /* 0x1234  an actor */
    void* x1238_;
    s32 x123c_;                     /* 0x123C  bits */
    s32 x1240_;
    s32 mShotWait;                  /* 0x1244 */
    s32 mShotsUntil;                /* 0x1248  1 to 3: so many shots before she shoots at the camera (a guess) */
    s32 mHurtKind;                  /* 0x124C */
    s32 mIsLetGo;                   /* 0x1250 */
    s32 mIsChoked;                  /* 0x1254 */
    struct Camera* mCamera;         /* 0x1258 */
    void* mTextWindow;              /* 0x125C  tells the player about the second controller (a guess) */
    s32 mTextX;                     /* 0x1260 */
    s32 mFallsAgain;                /* 0x1264 */
    u8 x1268_[8];
} MerylAlly;
CHECK_OFFSETOF(MerylAlly, mBody, 0x1C0);
CHECK_OFFSETOF(MerylAlly, mTurns, 0x2A4);
CHECK_OFFSETOF(MerylAlly, mTargets, 0x3D0);
CHECK_OFFSETOF(MerylAlly, mBlow, 0xE50);
CHECK_OFFSETOF(MerylAlly, mHolder, 0xF58);
CHECK_OFFSETOF(MerylAlly, mGunBits, 0xF70);
CHECK_OFFSETOF(MerylAlly, mMode, 0xF84);
CHECK_OFFSETOF(MerylAlly, mAct, 0xF94);
CHECK_OFFSETOF(MerylAlly, mActTime, 0xFA0);
CHECK_OFFSETOF(MerylAlly, mToSnake, 0xFB8);
CHECK_OFFSETOF(MerylAlly, mWay, 0xFCC);
CHECK_OFFSETOF(MerylAlly, mLifeBar, 0x1000);
CHECK_OFFSETOF(MerylAlly, mAreas, 0x1098);
CHECK_OFFSETOF(MerylAlly, mStep, 0x10B6);
CHECK_OFFSETOF(MerylAlly, mPad, 0x10D4);
CHECK_OFFSETOF(MerylAlly, mVoices, 0x112C);
CHECK_OFFSETOF(MerylAlly, mScripts, 0x1178);
CHECK_OFFSETOF(MerylAlly, mLife, 0x11D0);
CHECK_OFFSETOF(MerylAlly, mTag, 0x11E0);
CHECK_OFFSETOF(MerylAlly, mBlowKind, 0x120C);
CHECK_OFFSETOF(MerylAlly, mMarks, 0x121C);
CHECK_OFFSETOF(MerylAlly, mHurtKind, 0x124C);
CHECK_OFFSETOF(MerylAlly, mCamera, 0x1258);
CHECK_SIZEOF(MerylAlly, 0x1270);

extern MerylAlly* gMerylAlly;       /* 80558EB8  NULL: she isn't there */

/* MerylAlly.c's own, used by the others as well */
extern s32 gAllyAim;                /* 80558EC4  how far her shots go astray, by the game's difficulty (a guess) */
extern s32 gAllyFalls;              /* 80558EC8 */
extern s32 lbl_80558EF4;            /* 1: her own eyes are the picture (a guess), and so is */
extern s32 lbl_80580780;
extern s32 lbl_80558F10;            /* her x1214_, kept over the stages */
extern s32 lbl_805577E8;            /* 1: the picture is what somebody else sees, she or Mantis (a guess) */

/* MerylAllyGun.c, MerylAlly.c */
void fn_7F07A678(MerylAlly* self);
void* NewMerylAllyGun(Control* control, Body* body, s32 part, u64* bits, s32 r7);   /* 7F07A914  the gun in her hand; bits 2, 0x10: shoots */
void fn_7F07BFCC(Target* attack, Target* target, void* data);               /* a part of her was hit */
void fn_7F07CB90(Target* attack, Target* target, void* data);               /* she was touched */
void fn_7F07B92C(void** window, s32* x);    /* a window with a text about the controller; Ocelot has it as well */
void fn_7F07BB50(void** window, s32* x, s32 high);      /* its frame: shown while the other port is used */
void* MerylGear(Body* body);                /* 7F07CCC4  what she wears; NULL: not loaded */
void* NewMerylAlly(s32 name, s32 map);      /* 7F07BBF0  the script's command 0x3E96C1 */
extern s32* gAllyState;                     /* 80558ECC  bits, MerylAlly's mState (a guess); Mantis reads and sets them */
extern Control* gAllyControl;               /* 80558ED0 */
extern Vec4 gAllyPosition;                  /* 80558ED4 */
extern Body* gAllyBody;                     /* 80558EE4 */
extern s32 lbl_80558EC0;
extern s32 lbl_80558EE8;                    /* MerylAllyMoves.c sets it */
s32 fn_7F07AA00(void);                      /* how she fell: 0 to 2, -1: she isn't there or hasn't fallen */
void fn_7F07AA5C(u64 r3, u64 r5);           /* the bits go into two words of Snake's (see the source) */

/* MerylAllyActs.c */
void fn_7F07CF30(MerylAlly* self, MerylAct act);                            /* begins to do something */
void fn_7F07CF50(MerylAlly* self, s32 motion, s32 frames);                  /* a motion for the whole body, if it isn't that already */
void fn_7F07CFA4(MerylAlly* self, s32 motion, s32 frames, s32 bones);       /* one on top of it, 0 bones: none */
void fn_7F07CFF4(MerylAlly* self, s32 motion);                              /* one motion alone, at once */
void fn_7F07D074(MerylAlly* self, s32 mode);                                /* another mode in the next frame */
void fn_7F07D0AC(MerylAlly* self, s32 bits);                                /* mState2: sets, */
void fn_7F07D130(MerylAlly* self, s32 bits);                                /* clears, */
s32 fn_7F07D140(MerylAlly* self, s32 bits);                                 /* tests */
void fn_7F07D0BC(MerylAlly* self);                                          /* mTurns = 0 */
void fn_7F07D120(MerylAlly* self, s32 bits);                                /* mState: sets, */
void fn_7F07D108(MerylAlly* self, s32 bits);                                /* clears, */
s32 fn_7F07D0F4(MerylAlly* self, s32 bits);                                 /* tests */
void fn_7F07D118(MerylAlly* self, s32 time);                                /* mHideTime */
void fn_7F07D154(MerylAlly* self);                                          /* empty */
s32 fn_7F07D158(MerylAlly* self);                                           /* the second motion has ended */
s32 fn_7F07D16C(MerylAlly* self);                                           /* the first motion has ended */
s32 fn_7F07D180(Control* control, u32 area, s32 on);                        /* it is in that area; on 0: never */
s32 fn_7F07D1D0(MerylAlly* self);
s32 fn_7F07D268(MerylAlly* self);
void fn_7F07D2CC(MerylAlly* self);                                          /* mToSnake, mSnakeDistance, mWay.mHere */
void fn_7F07D4AC(MerylAlly* self);
void fn_7F07D638(MerylAlly* self);
void fn_7F07DC24(MerylAlly* self);
void fn_7F07DC6C(MerylAlly* self);
void fn_7F07DCA8(MerylAlly* self);
void fn_7F07DD44(MerylAlly* self);                                          /* tells the script how it ended */
void fn_7F07DDBC(s32 r3, s32 r4);                                           /* empty */
void fn_7F07DDC0(MerylAlly* self);
void fn_7F07DEA4(MerylAlly* self);
void fn_7F07DFA8(MerylAlly* self);
void fn_7F07E0AC(void);
s32 fn_7F07E0E4(void);
void fn_7F07E10C(MerylAlly* self);
void fn_7F07E1D4(MerylAlly* self);
void fn_7F07E230(MerylAlly* self);                                          /* she and Snake push each other apart */
void fn_7F07E2A8(MerylAlly* self, s32 time);                                /* nothing hits her, mSafeTime */
void fn_7F07E308(MerylAlly* self);                                          /* she can be hit again */
void fn_7F07E364(MerylAlly* self);                                          /* counts mSafeTime */
void fn_7F07E3A0(Target* targets);                                          /* forgets what hit her */
void fn_7F07E680(MerylAlly* self, s32 time);
void fn_7F07E960(MerylAlly* self, s32 time);
void fn_7F07EA88(MerylAlly* self, s32 time);
void fn_7F07ED2C(MerylAlly* self, s32 time);
void fn_7F07EDDC(MerylAlly* self, s32 time);
void fn_7F07EECC(MerylAlly* self, s32 time);
void fn_7F07F0E8(MerylAlly* self, s32 time);
void fn_7F07F250(MerylAlly* self, s32 time);
void fn_7F07F404(MerylAlly* self, s32 time);
void fn_7F07F4F4(MerylAlly* self, s32 time);

/* MerylAllyMoves.c */
void fn_7F07F98C(MerylAlly* self, s32 time);
void fn_7F07FF74(MerylAlly* self, s32 time);
void fn_7F080954(MerylAlly* self, s32 time);
void fn_7F080D44(MerylAlly* self, s32 time);
void fn_7F081020(MerylAlly* self, s32 time);
void fn_7F081358(MerylAlly* self, s32 time);
void fn_7F081C4C(Vec4* at);
void fn_7F081D54(MerylAlly* self, s32 time);
void fn_7F081EA8(MerylAlly* self, s32 time);
void fn_7F082170(MerylAlly* self, s32 time);
void fn_7F082254(MerylAlly* self, s32 time);
void fn_7F082350(MerylAlly* self, s32 time);
void fn_7F082690(MerylAlly* self, s32 time);
void fn_7F0829BC(MerylAlly* self, s32 time);
void fn_7F082E80(MerylAlly* self, s32 time);
void fn_7F08459C(MerylAlly* self);                                          /* her frame: by mMode, then mAct */

#endif
