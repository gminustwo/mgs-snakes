#ifndef GAME_MANTISBOSS_H
#define GAME_MANTISBOSS_H

#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Engine/Pad.h"
#include "Game/AimTarget.h"
#include "Game/AllyWay.h"
#include "Game/Body.h"
#include "Game/Camera.h"
#include "Game/Control.h"
#include "Game/LifeBar.h"
#include "Game/MerylAlly.h"
#include "Game/Picture.h"
#include "Game/Radar.h"
#include "Game/Target.h"

/* Psycho Mantis, whom Snake fights in the commander's room. One source file of the original, here in two parts: Game/MantisBoss.c has the
 * actor, what hits him and what he can do; Game/MantisActs.c what he does when. The names are guesses.
 *
 * The fight has phases (mPhase) that follow each other by how much life he has left. In each he goes from one act to the next: a function
 * that is called every frame with the frames since it began. */

struct Mantis;
typedef void (*MantisAct)(struct Mantis* self, s32 time);

enum { kMantisVoices = 8, kMantisWalls = 4 };

/* Mantis.mFlags */
enum {
    kMantisSafe = 2,                /* nothing hurts him */
    kMantisReacts = 4,              /* mReaction runs in place of mAct */
    kMantisInScene = 0x10
};

/* Mantis.mFlags2 */
enum {
    kMantisUnseen = 1,
    kMantisFloats = 4,              /* he doesn't sink */
    kMantisNextPhase = 0x10,        /* mNextPhase counts from the next frame on */
    kMantisAttacked = 0x2000        /* he has thrown what the act throws */
};

typedef struct MantisPart {
    struct Mantis* mOwner;          /* 0x0 */
    Matrix* mMatrix;                /* 0x4 */
    s32 mPart;                      /* 0x8 */
} MantisPart;
CHECK_SIZEOF(MantisPart, 0xC);

typedef struct Mantis {
    ActorListEnd mActor;            /* 0x0000  as much as an actor that has no owner needs */
    Control mControl;               /* 0x0020 */
    u8 x100_[0xB0];                 /* 0x0100  goes with the control: the walls it touches (a guess) */
    Body mBody;                     /* 0x01B0 */
    Vec4 x1dc_[21];                 /* 0x01DC */
    Vec4 mTurns[21];                /* 0x032C  on top of the motion's, a quaternion for each bone (a guess) */
    Lighting mLighting;             /* 0x047C */
    void* x4fc_;                    /* 0x04FC  an actor */
    u8 x500_[0x10];
    Target mPartTargets[9];         /* 0x0510 */
    MantisPart mParts[9];           /* 0x0BD0 */
    u8 xc3c_[4];
    Target mTarget;                 /* 0x0C40 */
    Target mPushTarget;             /* 0x0D00  a guess */
    TargetDamage mDamage;           /* 0x0DC0  his life, and x16_ what makes him go down */
    AimTarget mAim;                 /* 0x0DE0 */
    RadarMark mMark;                /* 0x0E00 */
    Camera* mCamera;                /* 0x0E24 */
    void* xe28_;                    /* 0x0E28  an actor */
    void* xe2c_;                    /* 0x0E2C  an actor */
    u8 xe30_[4];
    s32 mRefraction;                /* 0x0E34  5: he is only seen by what he bends, -1: not */
    s32 mName;                      /* 0x0E38  who gets his messages */
    s16 mPhase;                     /* 0x0E3C  0 to 10 */
    s16 mNextPhase;                 /* 0x0E3E  below 0: he ends */
    s32 mPhaseTime;                 /* 0x0E40 */
    s32 mFlags;                     /* 0x0E44 */
    s32 mFlags2;                    /* 0x0E48 */
    MantisAct mAct;                 /* 0x0E4C */
    s32 mTime;                      /* 0x0E50 */
    MantisAct mReaction;            /* 0x0E54  to a hit */
    s32 mReactionTime;              /* 0x0E58 */
    s32 xe5c_;                      /* 0x0E5C  counts down */
    s32 mIsThere;                   /* 0x0E60  he has come to mGoal */
    s16 xe64_;                      /* 0x0E64  which way he goes: 1 forward, others: 2 to 4 */
    f32 mSpeed;                     /* 0x0E68 */
    Vec4 mGoal;                     /* 0x0E6C */
    Vec4 xe7c_;                     /* 0x0E7C  y: how fast he sinks */
    Vec4 xe8c_;                     /* 0x0E8C */
    u8 xe9c_[0x10];
    Vec4 xeac_;                     /* 0x0EAC */
    Angles xebc_;                   /* 0x0EBC */
    s32 xec4_;                      /* 0x0EC4  how he floats: 2: not at all */
    s32 mPointCount;                /* 0x0EC8 */
    Vec4 mPoints[8];                /* 0x0ECC  where he may go */
    u8 xf4c_[4];
    u16 mActNumber;                 /* 0x0F50  in gMantisActs */
    s16 xf52_;                      /* 0x0F52 */
    s32* mAttack;                   /* 0x0F54  the attack that goes on: not above 0, it is over. NULL: none */
    u8 xf58_[8];
    LifeBar mLifeBar;               /* 0x0F60 */
    u8 xfc8_[4];
    DrawCall* mDrawCall;            /* 0x0FCC */
    MantisPicture* mPicture1;       /* 0x0FD0 */
    MantisPicture* mPicture2;       /* 0x0FD4 */
    MantisPicture* mPictureBack;    /* 0x0FD8 */
    s32 mPictureTextures;           /* 0x0FDC  the number of their set */
    u8 xfe0_[4];
    s32 mBlackouts;                 /* 0x0FE4  how often the screen was black */
    s32 xfe8_;                      /* 0x0FE8 */
    s16 mIsBlack;                   /* 0x0FEC */
    u8 mSafeTime;                   /* 0x0FEE  frames until kMantisSafe is over */
    u8 xfef_;                       /* 0x0FEF */
    s16 mStep;                      /* 0x0FF0  of the act */
    s16 mCount;                     /* 0x0FF2  these two: the act's own */
    s16 mCount2;                    /* 0x0FF4 */
    u8 xff6_[2];
    u64 mHitKind;                   /* 0x0FF8  Target.mKind of what hit him last; some acts count their steps in it */
    s16 mThrowKind;                 /* 0x1000  see NewMantisThrow */
    Vec4 mFrom;                     /* 0x1004  where he was, or the camera's */
    Vec4 mTo;                       /* 0x1014 */
    u8 x1024_[3];
    u8 x1027_;                      /* 0x1027 */
    Pad* mPad;                      /* 0x1028  a guess */
    Pad* mPad2;                     /* 0x102C */
    u8 x1030_[8];
    s32 x1038_;                     /* 0x1038  a script's function */
    s32 mEndScript;                 /* 0x103C */
    AllyWay mWay;                   /* 0x1040  to a place he looks for */
    s32 mHits;                      /* 0x1074  0 to 7: hits he dodged */
    s32 mVoices[kMantisVoices];     /* 0x1078 */
    s32 mTexts[kMantisVoices];      /* 0x1098  their subtitles */
    s32 mScripts[8];                /* 0x10B8 */
    u8 x10d8_[4];
    void* mWalls[kMantisWalls];     /* 0x10DC */
    s32 mPort;                      /* 0x10EC  of the controller that is used */
    s32 x10f0_;
    s32 x10f4_;
    void* x10f8_;                   /* 0x10F8  an actor */
    void* x10fc_;                   /* 0x10FC */
    s32 mIsNear;                    /* 0x1100  he comes to Snake, and hits (a guess) */
    s32 x1104_;
    s32 x1108_;
    s32 x110c_;
    s32 x1110_;
    s32 x1114_;
    s32 x1118_;                     /* 0x1118  1: he goes on until he runs into a wall */
    s32 x111c_;
    s32 x1120_;                     /* 0x1120  1: he vanishes at once */
    s32 x1124_;
    void* mShake;                   /* 0x1128  see fn_7F2D2900 */
    s32 mSway;                      /* 0x112C  0 to 4096: what the script is told (MantisQuery) */
    s32 mSwayTo;                    /* 0x1130 */
    s32 mSwayTime;                  /* 0x1134  0: it doesn't move */
    s32 mSwaySide;                  /* 0x1138  1 or -1 */
    s32 mSwayStep;                  /* 0x113C  3 to 0 */
    s32 mSwayWait;                  /* 0x1140 */
    s32 x1144_;                     /* 0x1144  the script was told of the last phase */
    s32 mIsHeld;                    /* 0x1148  a guess: Meryl stands in the camera's way */
    s32 mPadsSwapped;               /* 0x114C  1: the player uses the other controller */
    u8 x1150_[0x10];
} Mantis;
CHECK_OFFSETOF(Mantis, mLighting, 0x47C);
CHECK_OFFSETOF(Mantis, mParts, 0xBD0);
CHECK_OFFSETOF(Mantis, mTarget, 0xC40);
CHECK_OFFSETOF(Mantis, mCamera, 0xE24);
CHECK_OFFSETOF(Mantis, mAct, 0xE4C);
CHECK_OFFSETOF(Mantis, mGoal, 0xE6C);
CHECK_OFFSETOF(Mantis, xec4_, 0xEC4);
CHECK_OFFSETOF(Mantis, mAttack, 0xF54);
CHECK_OFFSETOF(Mantis, mDrawCall, 0xFCC);
CHECK_OFFSETOF(Mantis, mHitKind, 0xFF8);
CHECK_OFFSETOF(Mantis, mFrom, 0x1004);
CHECK_OFFSETOF(Mantis, mVoices, 0x1078);
CHECK_OFFSETOF(Mantis, mIsNear, 0x1100);
CHECK_OFFSETOF(Mantis, mPadsSwapped, 0x114C);
CHECK_SIZEOF(Mantis, 0x1160);

/* Meryl while he moves her: what he needs of her (set by her own files). */

/* MantisBoss.c */
extern Mantis* lbl_805577F0;                                /* the only one, or NULL */
extern s16 lbl_805577E4;                                    /* his life */
extern s32 lbl_805577BC;                                    /* 1: the player has beaten Meryl, not he himself (a guess) */

s32 fn_7F045A60(Mantis* self, s32 flags);                   /* 1: mFlags has one of these */
void fn_7F045A74(Mantis* self, s32 flags);                  /* clears them in mFlags2 */
s32 fn_7F045A84(Mantis* self, s32 flags);                   /* 1: mFlags2 has one of these */
void fn_7F045A98(Mantis* self, s32 flags);                  /* clears them in mFlags */
void fn_7F045AA8(Mantis* self, s32 xe5c);                   /* sets it */
void fn_7F045AB0(Mantis* self, s32 flags);                  /* sets them in mFlags */
void fn_7F045AC0(Mantis* self, MantisAct act);              /* begins an act */
void fn_7F045AE0(void);
void fn_7F045B10(Mantis* self, s32 flags);                  /* sets them in mFlags2 */
void fn_7F045B20(Mantis* self, MantisAct reaction);         /* begins a reaction */
s32 MantisMotionDone(Mantis* self);                              /* 1: the motion has ended */
void MantisSetMotion(Mantis* self, s32 motion, s32 r5);         /* begins a motion, if it isn't the one that plays. r5 isn't used */
void fn_7F045BA8(Mantis* self, s32 phase);                  /* that phase is next, -1: he ends */
void fn_7F045BE0(Mantis* self);                             /* empty */
void fn_7F045BE4(Mantis* self);                             /* mTurns are none */
void fn_7F045C2C(Mantis* self, s32 sound);
void fn_7F045EC4(Mantis* self);                             /* the next phase begins, if one was set */
void fn_7F045F68(s32 on);                                   /* tells it in a message */
void fn_7F045FCC(Mantis* self, s32 on);
void fn_7F046114(Mantis* self);                             /* turns to Snake (a guess) */
void fn_7F04615C(Mantis* self);                             /* turns to Meryl */
void fn_7F0461A4(Mantis* self, s32 time);
void fn_7F0467CC(Mantis* self, f32 x, f32 z, f32 speed);    /* sets mGoal; speed 0: as before */
void fn_7F046890(Mantis* self);
void fn_7F0469EC(Mantis* self);                             /* goes on to mGoal */
void fn_7F046B18(Mantis* self, f32 speed);                  /* chooses one of mPoints */
s32 fn_7F046C98(Mantis* self);                              /* for xe64_ */
void fn_7F046D4C(Mantis* self);
void fn_7F046F04(Mantis* self);
void fn_7F046FA8(Mantis* self);                             /* he is seen as usual */
void fn_7F046FF4(Mantis* self);                             /* he is only seen by what he bends */
void fn_7F047070(Mantis* self);                             /* he sinks */
void fn_7F0470C4(Mantis* self, Matrix* to);                 /* from his hand to Snake (a guess) */
void fn_7F0472A0(Mantis* self);
void fn_7F04746C(Mantis* self, s32 what);                   /* a message to mName */
void fn_7F0474B8(Mantis* self, s32 time);                   /* which of the pictures is shown */
void fn_7F047524(Mantis* self);                             /* empty */
void fn_7F047528(s32 r3, s32 r4);
void fn_7F047588(Mantis* self, Vec4* from, Vec4* to, f32 distance, s16* yaw, s16* yawTo);  /* the camera films that way */
void fn_7F047778(Mantis* self);                             /* mAttack = NULL when it is over */
void fn_7F04779C(void);                                     /* ends all attacks */
void fn_7F0477EC(Mantis* self);                             /* up and down */
void fn_7F047894(Mantis* self, s32 what);                   /* one of his scripts */
void fn_7F0478D0(Mantis* self);                             /* he is seen with goggles only */
void fn_7F047938(void);
void fn_7F047974(Mantis* self);
void fn_7F0479F4(Mantis* self);
void fn_7F047A70(Mantis* self, Vec4* from, Vec4* to, f32 distance);
void fn_7F047B50(Mantis* self, s32 frames);                 /* nothing hurts him, for so long */
void fn_7F047B98(Mantis* self);                             /* that is over */
void fn_7F047D3C(Mantis* self);                             /* chooses the next act, by phase and difficulty */

/* MantisActs.c: the acts and reactions that others begin */
extern MantisAct gMantisActs[12];                           /* 7F470F78 */
void MantisDodge(Mantis* self, s32 time);                   /* 7F048914  a reaction */
void MantisCircleAct(Mantis* self, s32 time);               /* 7F0492A0 */
void MantisSwapAct(Mantis* self, s32 time);               /* 7F049600 */
void MantisSwarmAct(Mantis* self, s32 time);               /* 7F049798 */
void MantisOrbitAct(Mantis* self, s32 time);               /* 7F049934 */
void MantisStompAct(Mantis* self, s32 time);                /* 7F049C04 */
void MantisThrowAct(Mantis* self, s32 time);                /* 7F049E10 */
void MantisMostAct(Mantis* self, s32 time);                 /* 7F04A12C */
void MantisAllAct(Mantis* self, s32 time);                  /* 7F04A3B0 */
void MantisBlackout(Mantis* self, s32 time);                /* 7F04A6CC */
void MantisAppear(Mantis* self, s32 time);                  /* 7F04AB98 */
void MantisWait(Mantis* self, s32 time);
void MantisGo(Mantis* self, s32 time);                 /* 7F048F3C  he goes to one of mPoints */
void MantisVanish(Mantis* self, s32 time);               /* 7F04AA04 */
void MantisSceneLeave(Mantis* self, s32 time);
void MantisSceneMeryl(Mantis* self, s32 time);
void MantisDie(Mantis* self, s32 time);                     /* 7F04AD90 */
void MantisThink(Mantis* self);                             /* 7F04D038  every frame */

#endif
