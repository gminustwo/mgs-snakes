#ifndef GAME_SNAKEACTOR_H
#define GAME_SNAKEACTOR_H

#include "Engine/Actor.h"
#include "Game/Body.h"
#include "Game/Camera.h"
#include "Game/Control.h"
#include "Game/LifeBar.h"
#include "Game/Radar.h"
#include "Game/SnakeWork.h"
#include "Game/Target.h"
#include "Game/VibrationControl.h"
#include "Game/Walls.h"
#include "Engine/Message.h"
#include "Engine/Pad.h"

struct SnakeActor;
typedef void (*SnakeAct)(struct SnakeActor* self, s32 time);        /* something he does; time: 0, then 5 more with every frame */

/* What goes with a weapon in his hands (lbl_7F485120), and with an item (lbl_7F4852D8). The functions make its actor. */
typedef struct SnakeWeapon {
    void* (*mNew)(Control* control, Body** holder, s32* part, s32* state, s32 r7);      /* 0x00  or NULL */
    SnakeAct mAct;                  /* 0x04  what he does with it, NULL: as usual */
    s32 mFlags;                     /* 0x08 */
    SnakeAct xc_;                   /* 0x0C  a guess */
    void (*x10_)(struct SnakeActor* self, s32 r4);      /* 0x10  told when it is put away, or NULL */
} SnakeWeapon;
CHECK_SIZEOF(SnakeWeapon, 0x14);

typedef struct SnakeItem {
    void* (*mNew)(Control* control, Body** holder, s32* part, s32* state);      /* 0x00 */
    SnakeAct mAct;                  /* 0x04 */
    s32 mFlags;                     /* 0x08 */
    SnakeAct xc_;                   /* 0x0C  a guess */
    s32 mPart;                      /* 0x10  of his body, that holds it */
    void (*x14_)(struct SnakeActor* self, s32 r4);      /* 0x14 */
} SnakeItem;
CHECK_SIZEOF(SnakeItem, 0x18);

extern SnakeWeapon lbl_7F485120[];  /* by weapon */
extern SnakeItem lbl_7F4852D8[];    /* by item */

/* Snake's actor, as far as others use it. Several write here: take build/scratch/SnakeActor.lock (mkdir) before you read and change this file,
 * then rmdir it. */
typedef struct SnakeActor {
    Actor mActor;                   /* 0x000 */
    s8 x30_;                        /* 0x030  how often that of SnakeMoveAct may still happen */
    s8 x31_;                        /* 0x031  x30_ as the snow on him last showed it (Game/SnakeWear.c) */
    s16 x32_;                       /* 0x032 */
    u8 x34_[0xC];
    Control mControl;               /* 0x040 */
    u8 x120_[0xC];                  /* 0x120  this and the next ones up to 0x1C8: a BoxWatch (Game/BoxWatch.h) */
    s32 x12c_;                      /* 0x12C  its mFlags */
    u16 x130_, x132_;
    u16 mBoxCount;                  /* 0x134 */
    u16 x136_;
    u32 mBoxes[12];                 /* 0x138  the names of the map's boxes he is in, 24 bits count */
    u8 x168_[0x68];
    Body mBody;                     /* 0x1D0 */
    Lighting mLight;                /* 0x1FC */
    RadarMark mMark;                /* 0x27C */
    union {
        LifeBar mLifeBar;           /* 0x2A0 */
        struct {
            u8 x2a0_[0x18];
            s16 x2b8_;              /* 0x2B8  the bar's mLife: above 0 while he swims, SwimCommon asks for it */
            u8 x2ba_[0xC];
            u16 x2c6_;              /* 0x2C6  and mFlags; 0x10: he has lost life to gas (a guess) */
        };
    };
    u8 x308_[8];
    union {
        LifeBar mGripBar;           /* 0x310  how long he can still hang by his hands */
        struct {
            u8 x310_[0x18];
            s16 mGrip;              /* 0x328  the bar's mLife */
            s16 mFullGrip;          /* 0x32A  and mFullLife */
        };
    };
    u8 x378_[8];
    Vec4 mFacedAt;                  /* 0x380  where that is, */
    ControlWall mFacedWall;         /* 0x390  what FindWall found, */
    ControlWall* x3e0_;             /* 0x3E0  the same or NULL, */
    s32 x3e4_;                      /* 0x3E4  and its flags */
    struct FacedBox* mFacedBox;     /* 0x3E8  (Game/MapBoxes.h) a place where he can do something, NULL: none */
    ControlWall* mLeanWall;         /* 0x3EC  the wall he leans on (a guess), NULL: none */
    s32 mLeanYaw;                   /* 0x3F0  the way to it */
    Vec4* mLeanWay;                 /* 0x3F4  the same */
    s32 mLeanFlags;                 /* 0x3F8  the wall's */
    s32 x3fc_;                      /* 0x3FC  0: he can lean on it (a guess), 2, 3: he goes along it to a side, -1: no wall */
    s32 mGoalYaw;                   /* 0x400  what he turns to, < 0: nothing */
    s32 mStickPush;                 /* 0x404  how far the stick is pushed; more than 180, 190: all the way */
    s16* mMotions;                  /* 0x408  the numbers of his motions with what he holds, */
    s16* mMoreMotions;              /* 0x40C  and more of them */
    s16* x410_;                     /* 0x410 */
    u8 x414_[0xC];
    s32 x420_;                      /* 0x420  the scene that a script starts, see fn_7F29A220 */
    s32 x424_;
    s32 x428_;
    s32 x42c_;
    s32 x430_;
    s32 x434_;                      /* 0x434  its flags */
    s32 mMotionFile;                /* 0x438  the name of the file with the motions for that */
    u8 x43c_[0x24];
    SnakeLimits mLimits;            /* 0x460  where he hangs by his hands: see Game/SnakeHang.c */
    s32 x488_;                      /* 0x488  told by message 4 */
    Vec4 mHitWay;                   /* 0x48C  from what hit him to him */
    Vec4 mCornerAt;                 /* 0x49C  where he stood before he went round the corner */
    s32 x4ac_;                      /* 0x4AC  thousandths (1024) of mGrip that a hit takes away (a guess) */
    s32 mCornerSide;                /* 0x4B0  the side the corner is on, 0: left, 1: right (a guess) */
    s32 mCornerSquats;              /* 0x4B4  1: he squats there */
    s32 x4b8_;                      /* 0x4B8  the frame at which his arms' motion ends early, not above 0: none (a guess) */
    u8 x4bc_[4];
    f32 mFacedDistance;             /* 0x4C0  to mFacedAt, 10000000: nothing is in the way */
    s32 mHitSound;                  /* 0x4C4  of the hit he has just taken, 0: the usual one */
    u8 x4c8_[8];
    Vec4 x4d0_;                     /* 0x4D0  x4e0_, but not past what is in the way */
    Vec4 x4e0_;                     /* 0x4E0  how far his body is from mControl (a guess), 0 when a motion begins */
    Vec4 mLean;                     /* 0x4F0  how far his eyes are from mEye when he leans to the side */
    Vec4 x500_;                     /* 0x500  where mControl was a frame ago (a guess) */
    Vec4 x510_;                     /* 0x510  where his body goes back to while he swims, see fn_7F2BC510 (Game/SnakeSwim.c) */
    union {
        Angles x520_;               /* 0x520  mControl.mRotation a frame ago */
        struct {
            s16 x520x_;
            s16 x522_;                /* 0x522  a yaw: mTurn.y goes back to it when something is in the way */
        };
    };
    s32 mLowMotion;                 /* 0x528  the numbers of the two layers' motions, -1: none */
    s32 mHighMotion;                /* 0x52C */
    Angles mTurnGoals[24];          /* 0x530  where mTurns go. One for each bone; the last three are something else: */
    Angles mTurns[24];              /* 0x5F0  [22].y and [23].y lift him */
    Target mTarget;                 /* 0x6B0  what of him can be hit */
    TargetDamage mDamage;           /* 0x770 */
    Target mBlow;                   /* 0x790  hits others where he comes down (a guess) */
    TargetDamage mBlowDamage;       /* 0x850 */
    union {
        TargetTouch mBlowTouch;     /* 0x870  mBlow's */
        struct {
            s32 x870_, x874_;
            TargetTouch* mHeld;     /* 0x878  what he has got hold of, NULL: nothing (a guess) */
            s32 x87c_;              /* 0x87C  bit 0: he can't keep what he took hold of (a guess), see Game/Corpse.c */
        };
    };
    Target mTouched;                /* 0x880  another one of his; mHit 0x80: something pushes him */
    Vec4 mPushes[2];                /* 0x940  away from what is in front of him and behind him (fn_7F2974BC), */
    Vec4 mSidePushes[2];            /* 0x960  and to his sides (fn_7F2972BC) */
    Vec4 mReach[2];                 /* 0x980  how far he can lie to the front and the back */
    f32 mReachLengths[2];           /* 0x9A0 */
    f32 mSideLengths[2];            /* 0x9A8 */
    u32 mWeapon;                    /* 0x9B0  of gWeaponNames */
    s32 mWeaponState;               /* 0x9B4  what the weapon's actor is told */
    void* mWeaponActor;             /* 0x9B8  or NULL */
    struct SnakeWeapon* mWeaponKind;             /* 0x9BC  or NULL */
    Body* x9c0_;                    /* 0x9C0 */
    s32 x9c4_;                      /* 0x9C4  the part of its body that holds the weapon */
    u32 mItem;                      /* 0x9C8 */
    s32 mItemState;                 /* 0x9CC */
    void* mItemActor;               /* 0x9D0  or NULL */
    struct SnakeItem* mItemKind;    /* 0x9D4  or NULL */
    Body* x9d8_;                    /* 0x9D8  the same two for the item */
    s32 x9dc_;                      /* 0x9DC */
    s32 x9e0_;                      /* 0x9E0  mWeaponState of some weapons */
    Target* mHeldTarget;            /* 0x9E4  another one's that he touched, see fn_7F2A7E2C, */
    TargetTouch* mHeldTouch;        /* 0x9E8  and its touch */
    u8 x9ec_[4];
    ControlWall x9f0_;              /* 0x9F0  or the floor or wall that he puts a mine or a book on (Game/HeldMine.c has these as its HeldMineState) */
    s32 mActName;                   /* 0xA40  a hash that says what he does, 0: nothing special */
    SnakeAct mAct;                  /* 0xA44  what he does now */
    s32 mActTime;                   /* 0xA48  what it is told: 0 when it begins, 5 more with every frame */
    s32 xa4c_;
    s32 xa50_;                      /* 0xA50  0 when it begins */
    s32 xa54_;
    SnakeAct mUpperAct;             /* 0xA58  the same for his arms, NULL: nothing of their own (a guess) */
    s32 xa5c_;                      /* 0xA5C  0 when it begins, */
    s32 xa60_;
    s32 xa64_;                      /* 0xA64  this one too */
    u64 mStatus;                    /* 0xA68  his own flags */
    s32 xa70_;                      /* 0xA70  counters of mAct */
    s32 xa74_;                      /* 0xA74 */
    s32 xa78_;                      /* 0xA78  and of mUpperAct */
    s32 xa7c_;                      /* 0xA7C */
    s32 xa80_;                      /* 0xA80  mGoalYaw a frame ago, -1: none */
    s32 xa84_;                      /* 0xA84  a pitch he turns to while he swims, see SwimCommon */
    union {
        f32 mFallFrom;              /* 0xA88  how high he was when he began to fall */
        f32 mFallStep;              /*        in Game/SnakeFall.c: how far he falls in a frame, below 0 */
    };
    u8 xa8c_[4];
    s16 xa90_, xa92_;               /* 0xA90  used by Game/Locker.c */
    s16 xa94_;                      /* 0xA94  its frames until his heart is felt */
    s16 xa96_;                      /* 0xA96 */
    s16 xa98_;                      /* 0xA98  the four of mUpperAct: how hard the weapon's button was pressed a frame ago, */
    s16 xa9a_;                      /* 0xA9A  1: a new aim is looked for, */
    s16 xa9c_;                      /* 0xA9C  frames, */
    s16 xa9e_;                      /* 0xA9E  1: the button is pressed lightly (a guess) */
    union {
        Vec4 mHoldAt;               /* 0xAA0  where the hand was that has to stay there, see Game/Ladder.c */
        f32 mFallTop;               /*        in Game/SnakeFall.c: how high he was at first */
    };
    Vec4 mHangWay;                  /* 0xAB0  he hangs by his hands: along what he holds on to, 1 long; mHoldAt is on it */
    u8 xac0_;                       /* 0xAC0  the first person's arms: the number of their motion, */
    u8 xac1_;                       /* 0xAC1  the frames to get there, */
    s16 xac2_;                      /* 0xAC2  and where it begins; see SnakeArmsMotion */
    s32 xac4_;                      /* 0xAC4  1: they aren't shown, 4: the motion has come to its end (a guess) */
    void* mArms;                    /* 0xAC8  the actor of the first person's arms (Game/FirstPersonArms.h) */
    Pad* mPad;                      /* 0xACC */
    union {
        Vec4 mEye;                  /* 0xAD0 */
        struct {
            f32 xad0_;
            f32 xad4_;              /* 0xAD4  a height: he holds his breath while the water is above it (a guess) */
            f32 xad8_, xadc_;
        };
    };
    Angles mLook;                   /* 0xAE0  in the first person. w: the yaw his body has */
    Camera* mEyeCameras[3];         /* 0xAE8  [0]: his eyes, [1]: around a corner, [2]: his eyes as well, while xf43_ counts (a guess) */
    f32 mHeight;                    /* 0xAF4  of mControl above the ground, by xf40_ */
    f32 xaf8_;                      /* 0xAF8  a script's act: his lowest bone above mControl.x38_[1] */
    f32 xafc_;                      /* 0xAFC  and how far mBody.mHeight is off (guesses) */
    Vec4 mLeanEye;                  /* 0xB00  the eye, when he leans to the side to look (a guess) */
    Vec4 xb10_;                     /* 0xB10  mEye when he began to look */
    Vec4 xb20_;                     /* 0xB20  where he can step to, w: 1: he can (a guess) */
    Vec4 mCornerEye;                /* 0xB30  how far mEyeCameras[1]'s eye and target are */
    Vec4 mCornerTarget;             /* 0xB40  from where mFacedBox wants them */
    s32 xb50_;                      /* 0xB50  the pad's directions that push him against the wall */
    s32 mWallTime;                  /* 0xB54  frames since he turned to the wall */
    s32 mL1Frame;                   /* 0xB58  gFrames when the bit 0x200000 of the pad was pressed last, */
    s32 mR1Frame;                   /* 0xB5C  and 0x400000 */
    u16 mCornerTime;                /* 0xB60  frames at a corner, */
    u16 mLeanTime;                  /* 0xB62  and at a wall */
    s32 mWallMaterial;              /* 0xB64  of what he leans on */
    s32 xb68_;                      /* 0xB68 */
    s32 mMessageCount;              /* 0xB6C  kept until he can follow them, */
    Message mMessages[12];          /* 0xB70 */
    s32 mWords[12][16];             /* 0xC30  with copies of their words */
    Vec4 mPush;                     /* 0xF30  where the last hit throws him */
    s16 xf40_;                      /* 0xF40  0: he stands, 1: he crouches, 2, 3: he lies (guesses) */
    s8 xf42_;                       /* 0xF42  0: he sees lasers through his gas mask (a guess) */
    s8 xf43_;                       /* 0xF43  frames until mEyeCameras[2] goes off (a guess) */
    s16 xf44_;                      /* 0xF44  how strongly he leans on the wall, 249 up to 502 (a guess) */
    s16 mSlope;                     /* 0xF46  of the ground under him when he lies */
    s32 xf48_;                      /* 0xF48 */
    s16 mUnhurt;                    /* 0xF4C  frames for which nothing hurts him */
    s16 xf4e_;                      /* 0xF4E */
    s32 xf50_;                      /* 0xF50 */
    s32 mCrawls;                    /* 0xF54  1: backwards */
    Angles xf58_;                   /* 0xF58 */
    void* xf60_;                    /* 0xF60  or NULL */
    s32 mAimSide;                   /* 0xF64  0, 1: to which side the next aim is looked for */
    s32 xf68_;                      /* 0xF68 */
    struct MeshLags* mLags;         /* 0xF6C  what of him follows late, or NULL */
    u16 xf70_;                      /* 0xF70  0 when he begins to throw somebody (a guess) */
    u16 mAirTime;                   /* 0xF72  frames until he mends a little, */
    u16 mGasTime;                   /* 0xF74  and until something wears him down (guesses) */
    u16 xf76_;                      /* 0xF76  frames since he last bled on the ground */
    u8 xf78_[2];
    s16 mStepSounds;                /* 0xF7A  "i": see MotionSetSounds */
    s32 mName;                      /* 0xF7C */
    s32 xf80_;                      /* 0xF80 */
    s32 xf84_;                      /* 0xF84  0 when he falls and lives (a guess) */
    void* mGear;                    /* 0xF88  the actor of what hangs on him, or NULL */
    s32 mView;                      /* 0xF8C  the one that shows him (a guess) */
    s32 mHitFlags;                  /* 0xF90  how the last hit throws him, see fn_7F29BB10 */
    s32 mPartnerName;               /* 0xF94  told of his death, see fn_7F28D180 (a guess) */
    s16 mLookFrames[2];             /* 0xF98  the longer the stick is held the faster he looks round, up to 0x100; x, y */
    s32 xf9c_;                      /* 0xF9C  0 when an act begins */
    u8 xfa0_[8];
    s32 mHitTime;                   /* 0xFA8  gFrames when he was hit last */
    struct SnakeSteps* xfac_;       /* 0xFAC  the prints he leaves, see Game/SnakeSteps.c */
    void (*mHitFunc)(struct SnakeActor* self, Target* attack, Target* target);         /* 0xFB0  called after a hit, or NULL */
    s32 xfb4_;                      /* 0xFB4  the name of the file that his motions are from; fn_7F29B7FC compares it with xf80_ */
    VibrationControl mVibration;    /* 0xFB8 */
    s32 xfd8_;                      /* 0xFD8  the frame when he last reloaded, see SnakeQuickReload */
    s32 xfdc_;                      /* 0xFDC  gFrames when he began to aim */
    u64 mStatus2;                   /* 0xFE0  more flags */
    s32 xfe8_;                      /* 0xFE8  1: in the frames of a blow */
    Object* mShadow;                /* 0xFEC  the object that casts his shadow, or NULL */
    s32 xff0_;                      /* 0xFF0  gFrames when something touched him last */
    s32 xff4_;
    s16 xff8_;                      /* 0xFF8 */
    s16 xffa_;
    void (*xffc_)(void);            /* 0xFFC  told when nothing hurts him for a while, or NULL */
    s32 (*x1000_)(void);            /* 0x1000  or NULL */
    void* x1004_;                   /* 0x1004  fn_7F22DD68's actor */
    u8 x1008_[8];
} SnakeActor;
CHECK_SIZEOF(SnakeActor, 0x1010);
CHECK_OFFSETOF(SnakeActor, mBody, 0x1D0);
CHECK_OFFSETOF(SnakeActor, x2c6_, 0x2C6);
CHECK_OFFSETOF(SnakeActor, mGrip, 0x328);
CHECK_OFFSETOF(SnakeActor, xad4_, 0xAD4);
CHECK_OFFSETOF(SnakeActor, xf40_, 0xF40);
CHECK_OFFSETOF(SnakeActor, mGripBar, 0x310);
CHECK_OFFSETOF(SnakeActor, mLimits, 0x460);
CHECK_OFFSETOF(SnakeActor, x488_, 0x488);
CHECK_OFFSETOF(SnakeActor, mHangWay, 0xAB0);
CHECK_OFFSETOF(SnakeActor, xf84_, 0xF84);
CHECK_OFFSETOF(SnakeActor, mTurns, 0x5F0);
CHECK_OFFSETOF(SnakeActor, mPushes, 0x940);
CHECK_OFFSETOF(SnakeActor, mHeld, 0x878);
CHECK_OFFSETOF(SnakeActor, mCrawls, 0xF54);
CHECK_OFFSETOF(SnakeActor, mWeapon, 0x9B0);
CHECK_OFFSETOF(SnakeActor, x9f0_, 0x9F0);
CHECK_OFFSETOF(SnakeActor, mAct, 0xA44);
CHECK_OFFSETOF(SnakeActor, mPad, 0xACC);
CHECK_OFFSETOF(SnakeActor, mDamage, 0x770);
CHECK_OFFSETOF(SnakeActor, mActName, 0xA40);
CHECK_OFFSETOF(SnakeActor, mPush, 0xF30);
CHECK_OFFSETOF(SnakeActor, mVibration, 0xFB8);
CHECK_OFFSETOF(SnakeActor, x1004_, 0x1004);
CHECK_OFFSETOF(SnakeActor, xb20_, 0xB20);
CHECK_OFFSETOF(SnakeActor, x522_, 0x522);
CHECK_OFFSETOF(SnakeActor, x4d0_, 0x4D0);
CHECK_OFFSETOF(SnakeActor, x12c_, 0x12C);
CHECK_OFFSETOF(SnakeActor, mLight, 0x1FC);
CHECK_OFFSETOF(SnakeActor, mName, 0xF7C);
CHECK_OFFSETOF(SnakeActor, mGear, 0xF88);
CHECK_OFFSETOF(SnakeActor, mShadow, 0xFEC);
CHECK_OFFSETOF(SnakeActor, x434_, 0x434);
CHECK_OFFSETOF(SnakeActor, mLookFrames, 0xF98);
CHECK_OFFSETOF(SnakeActor, mMark, 0x27C);
CHECK_OFFSETOF(SnakeActor, mFacedWall, 0x390);
CHECK_OFFSETOF(SnakeActor, mFacedDistance, 0x4C0);
CHECK_OFFSETOF(SnakeActor, mLean, 0x4F0);
CHECK_OFFSETOF(SnakeActor, xa64_, 0xA64);
CHECK_OFFSETOF(SnakeActor, mHeight, 0xAF4);
CHECK_OFFSETOF(SnakeActor, mLeanTime, 0xB62);

extern SnakeActor* lbl_80580B64;    /* NULL: he isn't there (a guess) */
s32 fn_7F2BC084(void);              /* sets a bit of his status while the player has no pad, returns 1 */
s32 fn_7F2BC0B8(void);              /* clears it */

/* Of gSnakeStatus: set when he is made, unless the script's option "f" says otherwise. He has another model, other arms and motions then, and snow
 * falls off him where the story plays in the snow (that it is the winter suit is a guess). */
#define HAS_WINTER_SUIT 0x2000000000LL

/* The parts of the story (GameState.x15b0_) that play in the snow (a guess). */
#define IS_SNOWY(stage)                                                                                                         \
    ((stage) == 2 || (stage) == 10 || (stage) == 11 || (stage) == 19 || (stage) == 23 || (stage) == 24 || (stage) == 25        \
     || (stage) == 26 || (stage) == 29 || (stage) == 30)

/* His status (gSnakeStatus) and his own flags. */
void SnakeSharedSet(u64 bits);         /* sets some of gSnakeStatus, */
void SnakeSharedClear(u64 bits);         /* clears them, */
u64 SnakeSharedHas(u64 bits);          /* and which are set */
void SnakeOwnSet(u64 bits);         /* the same for mStatus */
void SnakeOwnClear(u64 bits);
u64 SnakeOwnHas(u64 bits);
void SnakeOwnSet2(u64 bits);         /* and for mStatus2 */
void SnakeOwnClear2(u64 bits);
u64 SnakeOwnHas2(u64 bits);
void SnakeSetMotion(SnakeActor* self, s32 motion, s32 r5, s32 frames);                 /* begins a motion of the first layer, */
void SnakeSetHighMotion(SnakeActor* self, s32 motion, s32 frames, s32 bones);              /* of the second one, */
void SnakeChangeHighMotion(SnakeActor* self, s32 motion, s32 frames, s32 bones);              /* the same if it isn't that already */
void SnakeBeginAct(SnakeActor* self, SnakeAct act);          /* what he does from now on */
void SnakeBeginUpperAct(SnakeActor* self, SnakeAct act);          /* and his arms */
void SnakeStopTurning(SnakeActor* self);                         /* mTurn.y = mRotation.y */
s32 SnakeWeaponFlags(SnakeActor* self);                          /* mWeaponKind's flags, 0: it is NULL */
s32 SnakeItemFlags(SnakeActor* self);                          /* mItemKind's */
void SnakeFindPlace(SnakeActor* self);                         /* finds the map's place he is in (a guess) */
s32 SnakeFrame(SnakeActor* self);                          /* the frame of his motion */
s32 SnakeFramePassed(SnakeActor* self, s32 frame);               /* 1: once, when his motion has come to that frame */
void SnakePartPlace(SnakeActor* self, s32 part, Vec4* to);     /* where a part of him is */
void SnakeSetMotionFile(SnakeActor* self, s32 file);               /* other motions, by the name of their file */
void fn_7F290FF0(SnakeActor* self);                         /* he is dead (a guess) */
void SnakeEndUnhurt(SnakeActor* self);                         /* he can be hurt again */
void SnakeTellScript(SnakeActor* self, s32 kind, s32 time, s32 isDone);     /* tells the script how far an act is (a guess) */
void fn_7F29E0A8(SnakeActor* self);
void fn_7F2A4F34(SnakeActor* self, s32 time);               /* one of his acts: he leans on a wall (a guess) */
s32 fn_7F29E160(void);
void fn_7F290FD0(SnakeActor* self, s32 layer);              /* its motion goes on */
void SnakeEyesOn(SnakeActor* self);                         /* looks through his eyes, */
void SnakeEyesOff(SnakeActor* self);                         /* and no longer */
void SnakeLeanReset(SnakeActor* self);
void SnakeSetUnhurt(SnakeActor* self, s32 r4);
void SnakeLetGo(SnakeActor* self);
void SnakeReach(SnakeActor* self, f32* front, f32* back);  /* how far his bones reach (a guess) */
s32 SnakeHighFramePassed(SnakeActor* self, s32 frame);               /* SnakeFramePassed for the second layer */
f32 SnakeMotionPart(SnakeActor* self);                          /* how much of his motion is over, 0 to 1 */
s32 SnakeIsHidden(SnakeActor* self);                          /* not 0: mView doesn't show him */
void fn_7F290FB0(SnakeActor* self, s32 layer);              /* its motion stands still */
void* NewEyeSwitch(Camera* first, Camera* second, s32 r5);   /* turns both off when the first person ends (a guess) */
void EyeSwitchWait(void);                                     /* that has to wait, */
void EyeSwitchGo(void);                                     /* may happen now */
void fn_7F291320(void);                                     /* two sets of motions for weapon 1 */
void fn_7F291338(void);
void SnakeForgetScript(void);                                     /* no script hears of lbl_805808D8 any more */
void SnakeFindGround(SnakeActor* self);                         /* finds the ground under him and what is above */
s32 PadPush(Pad* pad);                                      /* 7F291CF8  how far the stick is pushed, or the strongest of the direction buttons */
void fn_7F2924AC(SnakeActor* self);                         /* sets mEye */
void FirstPersonView(SnakeActor* self);                     /* 7F292570  what he sees through his eyes */
void fn_7F292FF0(SnakeActor* self);                         /* the camera at a corner */
s32 CornerHasView(s32 way);                                   /* 1: he can look round it. way: 0, 1 */
void CornerViewMove(SnakeActor* self, s32 way);                /* does so, */
void CornerViewBack(SnakeActor* self);                         /* and stops */
void fn_7F29385C(SnakeActor* self);                         /* takes back the step of his motion */
s32 fn_7F293974(SnakeActor* self, s32 way);                 /* 1: the button for that side has been held for a while */
void fn_7F293A54(void);
void fn_7F293A8C(SnakeActor* self);                         /* the pad: where he goes, and which wall he may lean on */
void fn_7F293E9C(SnakeActor* self);                         /* his eyes and slope while he lies */
void fn_7F293F94(SnakeActor* self);                         /* xf43_: 0 and mEyeCameras[2] stays */
void fn_7F2940F8(SnakeActor* self);                         /* shows and hides him as the camera comes near */
void fn_7F294528(SnakeActor* self);                         /* he leans on the wall, */
void fn_7F294660(SnakeActor* self);                         /* turns his back to it, */
void fn_7F294740(SnakeActor* self);                         /* and goes nearer */
void fn_7F2947A4(SnakeActor* self);                         /* which wall and which way */
void fn_7F2949E0(SnakeActor* self);                         /* nothing */
s32 fn_7F2949E4(SnakeActor* self, Vec4* from, Vec4* to);    /* 1: something is between them that stops him or shots (a guess) */
void SnakeMoveTarget(SnakeActor* self);                         /* mTarget: the box around him */
f32 fn_7F295038(SnakeActor* self);                          /* how far his lowest bone is below his middle */
void fn_7F2950F0(SnakeActor* self);                         /* nothing */
void fn_7F2950F4(SnakeActor* self);                         /* life that he gets or loses by itself */
void fn_7F295468(SnakeActor* self);                         /* his hands, in the first person */
s32 SnakeFindWall(s32 maps, Vec4* at, Vec4* from, const Angles* angles, s32 kinds, s32 mask, s32 r9, f32 length);  /* the way that far from
                                                               at + from, as angles turn it: as fn_7F10B744 */
s32 SnakePoseMotion(s32 pose);                                  /* the number of the motion for a pose, 0 to 2, -1: none */
s32 SnakeFindWallAhead(SnakeActor* self, s32 isHeight, s32 mask, s32 r6, Vec4* from, s32 kinds, f32 height, f32 length);
s32 fn_7F2958C0(SnakeActor* self, s32 isHeight, f32 height, f32 length);
s32 SnakeHasRoomAbove(SnakeActor* self, f32 height);              /* 1: there is that much room above him */

/* 7F29594C-7F29A220: what he stands and lies on, walls, looking round. way: 0: to the left, 1: to the right (a guess) */
f32 fn_7F29594C(Vec4* at, s32 yaw, Vec4* min, Vec4* max, Vec4* to);         /* how far a line in that direction is in the box */
f32 fn_7F295BFC(SnakeActor* self, s32 way, Vec4* to);       /* the same for him and mFacedBox */
s32 fn_7F295C88(SnakeActor* self, s32 way, f32 length);     /* the next one with the height of his eyes */
s32 fn_7F295CC8(SnakeActor* self, s32 way, f32 length, f32 height);         /* 1: the wall goes on that far at that height */
s32 fn_7F295DD0(SnakeActor* self, s32 way);                 /* 1: something stands beside him */
void fn_7F295E98(SnakeActor* self, Vec4* way, s32 side, f32 length);        /* sets xb20_ */
s32 fn_7F296054(SnakeActor* self);                          /* 1: his eyes are above mLeanWall, or there is none */
s32 SnakeInMapBox(SnakeActor* self, u32 name);                /* the box of that name if he is in it, 0: he isn't */
s32 fn_7F296350(SnakeActor* self);                          /* 1: he can't stand up here (a guess) */
void fn_7F296440(SnakeActor* self, s32 kind);               /* his arms take the weapon's motion */
void fn_7F296518(SnakeActor* self);                         /* and leave it */
void SnakeAskTriggers(SnakeActor* self);
void fn_7F2965CC(SnakeActor* self);                         /* which weapons and items he may not take now */
void ItemAllow(s32 item);                                 /* he may take it, */
void ItemBar(s32 item);                                 /* may not, */
void WeaponBar(s32 weapon);                               /* the same for a weapon */
void ItemKindsBar(s32 flags);                                /* none of the items with these flags, */
void WeaponKindsBar(s32 flags);                                /* and none of those weapons */
void SnakeQuickReload(SnakeActor* self);                         /* reloads when the trigger is pulled twice */
void fn_7F2969B0(SnakeActor* self);                         /* sets xf44_ */
void SnakeSetMotionByPose(SnakeActor* self, s32 stand, s32 squat, s32 lie);          /* begins the motions for his pose */
s32 TargetIsAhead(Vec4* at, s32 yaw, s32 angle, s32 kinds, f32 range);        /* 1: an aim target is there */
s32 fn_7F296D0C(SnakeActor* self);                         /* 1: a bit of the status with the highest one is set; he takes no other pose (a guess) */
void fn_7F296D54(SnakeActor* self, f32 height);             /* fn_7F29800C */
void fn_7F296D74(SnakeActor* self, f32 height, f32 least);  /* fn_7F297DBC */
s32 AnglesAreZero(Angles* angles);                            /* 1: they are all 0 */
void fn_7F296DD4(SnakeActor* self);                         /* mTurnGoals begin anew; bones that aren't turned any more are left alone */
void fn_7F296E58(SnakeActor* self);                         /* mTurns go to mTurnGoals */
void fn_7F296FF4(SnakeActor* self, Vec4* by);               /* moves his whole body, not up or down, */
void fn_7F297054(SnakeActor* self, Control* from, Vec4* to);        /* by the way from one place to another, */
void fn_7F297094(SnakeActor* self, Vec4* by);               /* and also up or down */
void fn_7F297100(SnakeActor* self, Angles* angles, s32 bone);       /* sets one of mTurnGoals */
void fn_7F297134(SnakeActor* self, s32 height);             /* and how far he is lifted */
f32 fn_7F29713C(ControlWall* floor, f32 height);            /* how far a floor's highest corner is above that, 250 at most */
s32 fn_7F29718C(SnakeActor* self);                          /* 1: less than that */
s32 fn_7F2971E0(SnakeActor* self, s32 yaw, f32 length);     /* the slope of the ground in a direction */
s32 fn_7F2972BC(SnakeActor* self, Angles* angles, f32 right, f32 left, f32 height);         /* sets mSidePushes. 1, 2: a wall there */
s32 fn_7F2974BC(SnakeActor* self, s32 yaw, f32 most, f32 front, f32 back, f32 height);      /* sets mPushes and mReach. yaw < 0: his own.
                                                               1: a wall in front, 2: behind, 4: he doesn't fit */
s32 fn_7F29789C(SnakeActor* self, Vec4* front, Vec4* back); /* the ground there: 0x10, 0x20: another height, 0x40: both lower, 0x80: higher */
s32 fn_7F297B24(SnakeActor* self, Angles* angles, f32 length);      /* the last two: 0: he can lie that way */
s32 fn_7F297C04(SnakeActor* self, Angles* angles);
s32 fn_7F297C78(SnakeActor* self);                          /* a yaw in which he can lie, -1: none */
s32 fn_7F297DBC(SnakeActor* self, f32 height, f32 least);   /* keeps him off the walls while he lies */
s32 fn_7F297F08(SnakeActor* self, f32 height, f32 front, f32 back, f32 most);
void fn_7F29800C(SnakeActor* self, f32 height);             /* he lies as the ground does; not while his body is higher than that */
s32 fn_7F298744(SnakeActor* self);                          /* the same while he squats (a guess). 1: no ground, 2: not on this one */
void fn_7F298A9C(SnakeActor* self);                         /* the buttons that turn his own eyes on and off */
s32 fn_7F298BF8(Vec4* at);                                  /* 1: somebody is so near */
void fn_7F298C88(SnakeActor* self, s32 buttons);            /* leans to the side: sets mLeanEye */
void fn_7F2994D4(SnakeActor* self);                         /* looks round in the first person */
void fn_7F29A03C(SnakeActor* self);                         /* turns to mGoalYaw */
s32 fn_7F29A0C4(SnakeActor* self, s32 isSure, Message* message);    /* 1: he can follow a script's message now */
s32 fn_7F29A220(SnakeActor* self, Message* message);        /* does so. -1: he wakes up first (a guess) */

/* 7F29A564-7F29E874: messages, what he begins to do, hits, weapons and items, standing and walking. */
void fn_7F29A564(SnakeActor* self);                         /* keeps the messages of this frame, begins those that can't wait */
void fn_7F29A888(SnakeActor* self);                         /* follows the kept ones that he can follow now */
void fn_7F29AD9C(SnakeActor* self);                         /* looks round while he lies (a guess) */
s32 fn_7F29ADE0(SnakeActor* self);                          /* the box 0xC39DE4 if he is in it */
void SnakeTakeButtons(SnakeActor* self);                         /* begins what the buttons for weapon and fist want */
void SnakeRefuseSound(void);                                     /* the sound for: it isn't possible */
void fn_7F29B20C(SnakeActor* self);                         /* the fist button while he leans on a wall (a guess) */
s32 fn_7F29B3C4(SnakeActor* self, s32 layer);               /* the part whose sound comes now, -1: none */
s32 fn_7F29B468(SnakeActor* self);                          /* is there something to stand on where that part is? 0: no such part */
void fn_7F29B7FC(Target* attack, Target* target, void* data);       /* somebody touches him */
void fn_7F29BB10(Target* attack, Target* target, void* data);       /* something hits him */
void fn_7F29C47C(SnakeActor* self);                         /* what a hit does: sounds, vibration, how he falls */
void SnakeTakeWeapon(SnakeActor* self, s32 keepsAct);           /* takes gState->mWeapon in his hands */
void SnakeChangeWeapon(SnakeActor* self);                         /* does so when it has changed and he can */
void SnakeTakeItem(SnakeActor* self, struct SnakeItem* kind, s32 keepsAct);        /* the same two for the item */
void SnakeChangeItem(SnakeActor* self);
void SnakePutWeaponAway(SnakeActor* self);                         /* puts the weapon away, */
void SnakePutItemAway(SnakeActor* self);                         /* and the item */
void fn_7F29E0C8(SnakeActor* self);                         /* turns to where the pad points */
void fn_7F29E100(SnakeActor* self);
void fn_7F29E120(SnakeActor* self);
s32 fn_7F29E140(SnakeActor* self);
s32 fn_7F29E1C4(void);                                      /* fn_7F29E160, but items with the flag 8 stay */
u8 fn_7F29E238(SnakeActor* self);                           /* 1: he looks up the slope he stands on (a guess) */
void fn_7F29E7F4(SnakeActor* self);                         /* his arms stop walking */

/* Things he does (mAct, mUpperAct). */
extern SnakeAct lbl_7F485D9C[];                             /* 7F485D9C  what he does by himself, by xf40_ */
void SnakeStandAct(SnakeActor* self, s32 time);
void SnakeMoveAct(SnakeActor* self, s32 time);
void SnakeRollAct(SnakeActor* self, s32 time);
void SnakeSquatAct(SnakeActor* self, s32 time);
void SnakeLieAct(SnakeActor* self, s32 time);
void SnakeLeanAct(SnakeActor* self, s32 time);
void fn_7F2A3634(SnakeActor* self, s32 time);
void fn_7F2A436C(SnakeActor* self, s32 time);
void GrabLyingAct(SnakeActor* self, s32 time);
void GrabStandingAct(SnakeActor* self, s32 time);
void fn_7F2A99B8(SnakeActor* self, s32 time);
void fn_7F2A9DE0(SnakeActor* self, s32 time);
void fn_7F2AAA1C(SnakeActor* self, s32 time);
void fn_7F2AB418(SnakeActor* self, s32 time);
s32 PlantBend(SnakeActor* self, f32 height);              /* 7F2AD9CC-7F2B222C: his hand goes down to lay something that high; 1: there */
void PlantC4FloorAct(SnakeActor* self, s32 time);
void PlantC4WallAct(SnakeActor* self, s32 time);
void PlantClaymoreAct(SnakeActor* self, s32 time);
void PlantBookAct(SnakeActor* self, s32 time);
void SnakeAimRifleAct(SnakeActor* self, s32 time);
void SnakeRifleDown(SnakeActor* self, s32 r4);
void SnakeAimStingerAct(SnakeActor* self, s32 time);
void SnakeThrowAct(SnakeActor* self, s32 time);
s32 fn_7F2B0C28(SnakeActor* self, s32 time);                /* 1: he throws now, 2: it is over, -1: he can't, 0: neither */
void BoxSitAct(SnakeActor* self, s32 time);
void BoxWalkAct(SnakeActor* self, s32 time);
void BoxPullOverAct(SnakeActor* self, s32 time);
void SnakeHitAct(SnakeActor* self, s32 time);
void SnakeHitHardAct(SnakeActor* self, s32 time);
void SnakeHitLeaningAct(SnakeActor* self, s32 time);
void SnakeHitLyingAct(SnakeActor* self, s32 time);
void SnakeThrownAct(SnakeActor* self, s32 time);
void SnakeDieAct(SnakeActor* self, s32 time);
void fn_7F2B4264(SnakeActor* self, s32 time);
void fn_7F2B438C(SnakeActor* self, s32 time);
void fn_7F2B4484(SnakeActor* self, s32 time);
void fn_7F2B4560(SnakeActor* self, s32 time);
void fn_7F2B6F94(SnakeActor* self, s32 time);
void fn_7F2B7090(SnakeActor* self, s32 time);
void fn_7F2B71C4(SnakeActor* self, s32 time);
void fn_7F2B73B4(SnakeActor* self, s32 time);
void SwimStandAct(SnakeActor* self, s32 time);

/* 7F2A8D5C-7F2AD710: he holds somebody by the neck (Game/SnakeHold.c), strikes and shoots (Game/SnakeShoot.c). */
void fn_7F2A8D5C(SnakeActor* self, s32 time);               /* holds him, */
void fn_7F2A903C(SnakeActor* self, s32 time);               /* squeezes, */
void fn_7F2A9324(SnakeActor* self, s32 time);               /* breaks his neck (a guess), */
void fn_7F2A94D0(SnakeActor* self, s32 time);               /* drags him along, */
void fn_7F2A9780(SnakeActor* self, s32 time);               /* and lets him go */
void fn_7F2A9C48(SnakeActor* self);                         /* turns to the nearest enemy */
void fn_7F2A9D1C(Target* attack, Target* target, void* data);       /* a blow of his has hit */
void fn_7F2AACF8(SnakeActor* self, u8 isNew);               /* aims at somebody by himself: xf60_ */
void fn_7F2ACDD4(SnakeActor* self, s32 time);               /* steers a Nikita */
void fn_7F2AD710(SnakeActor* self, s32 time);

/* 7F29F488-7F2A3E08: squats, lies, crawls (Game/SnakeCrawl.c), leans on a wall (Game/SnakeLean.c), and what follows from it. */
void SnakeLieDownAct(SnakeActor* self, s32 time);               /* lies down */
void SnakeCrawlAct(SnakeActor* self, s32 time);               /* crawls forward, */
void SnakeCrawlBackAct(SnakeActor* self, s32 time);               /* and backward */
void SnakeRiseAct(SnakeActor* self, s32 time);               /* gets up */
void SnakeToSquatAct(SnakeActor* self, s32 time);               /* squats up from lying, forward, */
void SnakeToSquatBackAct(SnakeActor* self, s32 time);               /* and backward */
void SnakeLeanSquatAct(SnakeActor* self, s32 time);               /* squats at a wall */
void fn_7F2A323C(SnakeActor* self, s32 time);               /* goes along it to the right (sides are guesses), */
void fn_7F2A3A28(SnakeActor* self, s32 time);               /* the same squatting, */
void fn_7F2A3E08(SnakeActor* self, s32 time);               /* and to the left */
void fn_7F2A41E4(SnakeActor* self, s32 time);
void fn_7F2A5FD0(SnakeActor* self, s32 time);
void fn_7F2A600C(SnakeActor* self, s32 time);
void fn_7F2A604C(SnakeActor* self, s32 time);
void fn_7F2A608C(SnakeActor* self, s32 time);
void fn_7F2A6C18(SnakeActor* self, s32 time);
void fn_7F2A6C54(SnakeActor* self, s32 time);
void fn_7F2A6C94(SnakeActor* self, s32 time);
void fn_7F2A6CD4(SnakeActor* self, s32 time);
void SnakeSetBlow(SnakeActor* self, s32 flags, s32 part, f32 sizeX, f32 sizeY, f32 sizeZ, f32 offsetX, f32 offsetY, f32 offsetZ,
                 f32 moveX, f32 moveY, f32 moveZ, u64 kind, TargetFunc func);       /* mBlow reaches out from a part of him, -1: his middle */
struct AimTarget* fn_7F2A7834(SnakeActor* self, struct AimTarget* target);     /* the same, NULL: a wall is between them */
void fn_7F2A45FC(SnakeActor* self, s32 time);
void fn_7F2A4850(SnakeActor* self, s32 time);
void fn_7F2A4A50(SnakeActor* self, s32 time);               /* 7F2A4A50-7F2A4F34 (Game/SnakeWall.c): goes along a wall to one side, */
void fn_7F2A4CC4(SnakeActor* self, s32 time);               /* to the other */
s32 fn_7F2A528C(struct ControlZones* control);              /* which kind of low place it is in: 0 to 2 (a guess), -1: none */
s32 fn_7F2A78A8(SnakeActor* self, Target* target);          /* 1: a wall is between them */
void fn_7F2A7D2C(Target* attack, Target* target, void* data);       /* he takes hold of somebody */
void fn_7F2A7E2C(Target* attack, Target* target, void* data);       /* the same from the front: mHeldTarget (a guess) */
void fn_7F2A7FA4(u64 bits);                                 /* SnakeSharedSet while he holds somebody (a guess) */
void PlantC4OnHeldAct(SnakeActor* self, s32 time);               /* puts C4 on somebody, */

/* 7F2B2438-7F2B6A0C: knocked down, dead, in a script's hands (Game/SnakeKnocked.c), hanging by his hands (Game/SnakeHang.c). */
void fn_7F2B2438(SnakeActor* self, s32 time);
void fn_7F2B2530(SnakeActor* self, s32 time);
void fn_7F2B3704(SnakeActor* self, s32 time);
void fn_7F2B37C4(SnakeActor* self, s32 time);               /* he lies there until the pad gets him up */
void SnakeGetUpAct(SnakeActor* self, s32 time);
void fn_7F2B3B08(SnakeActor* self);                         /* he lies dead: finds room for him */
void fn_7F2B466C(SnakeActor* self, s32 time);               /* what a script makes him do, x420_ */
void HangBegin(SnakeActor* self);                         /* he begins to hang, */
void HangEnd(SnakeActor* self);                         /* and no longer does */
void HangKeepOnLine(SnakeActor* self, s32 keepsHeight);        /* puts him back on the line that he holds on to */
void fn_7F2B4EF8(SnakeActor* self);                         /* what every frame of it sets */
s32 fn_7F2B4FC4(SnakeActor* self, s32 way);                 /* 0 */
s32 fn_7F2B4FCC(SnakeActor* self, s32 now);                 /* the pad; now: bits of what he does already. What he does from now on */
s32 fn_7F2B52F0(SnakeActor* self);                          /* uses up his grip. 1: he lets go */
s32 fn_7F2B55C4(SnakeActor* self);                          /* not 0: he was hit */
f32 fn_7F2B56B0(SnakeActor* self, s32 way);                 /* how far it goes on to that side */
void fn_7F2B59C8(SnakeActor* self, s32 way);                /* keeps him from the end */
s32 fn_7F2B5B10(SnakeActor* self, s32 way);                 /* 1: he has come to the end and stops */
void fn_7F2B5BF8(SnakeActor* self);                         /* his grip gets better with use */
void fn_7F2B5EE8(SnakeActor* self, s32 time);
void fn_7F2B5FFC(SnakeActor* self, s32 time);               /* climbs up */
void fn_7F2B6630(SnakeActor* self, s32 time);               /* hangs there */
void fn_7F2B6758(SnakeActor* self, s32 time);               /* is hit */
void fn_7F2B681C(SnakeActor* self, s32 time);               /* goes to the side, 2, */
void fn_7F2B6914(SnakeActor* self, s32 time);               /* and 4 */
void fn_7F2B6A0C(SnakeActor* self, s32 time);               /* falls */
void BoneHeights(SnakeActor* self, f32* highest, f32* lowest);      /* 7F294A4C  Game/SnakeView.c: of all his bones */

/* 7F28F600-7F2BB3F4, as far as it is called here and not declared above; the parameters are read from the calls. */
void* NewTremble(s32 frames, u64 bits);                    /* an actor that waits so long (a guess) */
struct SnakeSteps* fn_7F28FC30(SnakeActor* snake, s32 r4);              /* Game/SnakeSteps.c: xfac_. r4 as in fn_7F1F5448 */
void fn_7F28FD0C(struct SnakeSteps* self, s32 isNew, s32 left, s32 right);      /* prints at these frames of the motion; left < 0: by its parts */
void fn_7F28FD64(struct SnakeSteps* self);                  /* it goes on */
void fn_7F28FD90(struct SnakeSteps* self, s32 feet);        /* a print now; 1: the left one, 2: the right one (a guess) */
void fn_7F28FE10(s32 shows, struct Object* object, s32 view);       /* the parts 11, 12 and what hangs on them; view < 0: in both views */
void fn_7F28D180(s32 name, s32 value);                      /* Game/SnakePartner.c: tells that one that he is dead (a guess) */
void ThreeIntsToFloats(const s32* from, f32* to);                 /* three numbers */
void fn_7F29015C(SnakeActor* self, s32 xf42);               /* sets it */
void SnakeArmsMotionFrom(SnakeActor* self, s32 number, s32 start, s32 frames);      /* sets xac0_ to xac2_ */
void SnakeArmsMotionAt(SnakeActor* self, s32 number, s32 frames, f32 part);       /* the same; start: part of the motion's length */
void SnakeNameAct(SnakeActor* self, const char* name);       /* sets mActName */
s32 SnakeActIsNamed(SnakeActor* self, const char* name);        /* 1: it is that */
void fn_7F290BE4(const Matrix* matrix, Vec4* to);           /* MatrixGetPlace */
void SnakeCornerReset(SnakeActor* self);                         /* mCornerEye, mCornerTarget: 0 */
void fn_7F290C50(s32 part);                                 /* sets the bit of a part of his body in lbl_80580A8C */
Matrix* SnakePartMatrix(SnakeActor* self, s32 part);            /* where a part of him is */
s32 SnakeHighFrame(SnakeActor* self);                          /* SnakeFrame for the second layer */
void SnakeSetHighMotionAt(SnakeActor* self, s32 motion, s32 start, s32 frames, u64 bones, f32 part);         /* start < 0: part of its length */
void SnakeSetMotionAt(SnakeActor* self, s32 motion, s32 frames, f32 part);       /* another motion that goes on where the last one was */
void SnakeSetLayer(SnakeActor* self, s32 motion, s32 layer, s32 frames, s32 bones, f32 speed);        /* speed isn't used */
void SnakeArmsMotion(SnakeActor* self, s32 number);             /* sets xac0_ */
void SnakeBeginActNamed(SnakeActor* self, SnakeAct act, const char* name);         /* SnakeBeginAct with a name for mActName */
f32 SnakePartHeight(SnakeActor* self, s32 part);                /* how high that part of him is */
void fn_7F290F68(SnakeActor* self);
void SnakeSendMessage(s32 to, s32* words, s32 count);            /* sends a message */
void SnakeBonesReach(SnakeActor* self, f32* front, f32* back, s32 bones);
void SnakeSetPose(SnakeActor* self, s32 pose);               /* he takes that pose (xf40_) */
void SnakeSetWeaponMotions(u32 weapon);                               /* sets mMotions and mMoreMotions */
s32 SnakePushStrength(SnakeActor* self);                          /* how fast the stick wants him: 0, 1: he walks, 2: he runs */
f32 SnakeNearestTarget(void);                                      /* how far the nearest enemy is (a guess) */
s32 SnakeYawAlong(s32 yaw);
void SnakeTiltInTurn(SnakeActor* self);
void fn_7F293FD0(SnakeActor* self);
void fn_7F293FE8(SnakeActor* self);
void fn_7F294488(SnakeActor* self);

extern Vec4 lbl_80580B24;           /* where he was when a script's act or walk ended that wanted it noted (a guess) */
extern s32 lbl_80580784;            /* 1: as if the weapon's button were pressed (a guess) */
extern s32 lbl_80580880;            /* a part of his body: what fn_7F29B468 found touching something (a guess), */
extern ControlWall lbl_80580884;    /* and what it touches */
extern s32 lbl_80580940;            /* life that he gets or loses bit by bit, like lbl_8058093C (a guess) */
extern s32 lbl_8058094C;            /* frames that his hands stay calm */

/* small things that fly off, like snow (a guess); its file isn't written yet */

void fn_7F296240(SnakeActor* self);     /* what the zones he is in do to him (a guess) */

#endif
