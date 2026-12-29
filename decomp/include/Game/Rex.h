#ifndef GAME_REX_H
#define GAME_REX_H

#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Limb.h"
#include "Game/LifeBar.h"
#include "Game/Radar.h"
#include "Game/Target.h"

/* The walking tank, "Rex" (a guess, from its legs, its missiles and its size: 47 parts). Its code is in several files. */

enum { kRexParts = 47 };

struct Rex;

/* What it does, one step of a table at a time: a row's function sets the step's two functions. */
typedef struct RexTask {
    s32 mNow;                       /* 0x00 */
    s32 mNext;                      /* 0x04 */
    s32 mBefore;                    /* 0x08 */
    s32 mFlags;                     /* 0x0C  1: it isn't to be changed */
    s32 mStep;                      /* 0x10 */
    s32 mTime;                      /* 0x14 */
    s32 x18_;
    s32* x1c_;                      /* 0x1C */
    s32 (*mRun)(struct Rex* self, struct RexTask* task);        /* 0x20 */
    s32 (*mEnd)(struct Rex* self, struct RexTask* task);        /* 0x24  -1: not yet */
    s32 (**mTable)(struct Rex* self, struct RexTask* task);     /* 0x28 */
} RexTask;
CHECK_SIZEOF(RexTask, 0x2C);

typedef s32 (*RexTaskFunc)(struct Rex* self, RexTask* task);

/* A part of it that stops others: a wall between two corners. */
typedef struct RexBox {
    f32 mFrom[4];                   /* 0x00  x, z, the height, y (see RexUpdate) */
    f32 mTo[4];                     /* 0x10 */
    u8 x20_[0x30];
} RexBox;
CHECK_SIZEOF(RexBox, 0x50);

/* No Actor of the usual kind: it has no place for children. */
typedef struct Rex {
    ActorListEnd mActor;            /* 0x0000 */
    Control mControl;               /* 0x0020 */
    u8 x100_[0xB0];
    Body mBody;                     /* 0x01B0 */
    Object* mShadow;                /* 0x01DC  what casts mBody's shadow, */
    Object* mHeadShadow;            /* 0x01E0  and x2738_'s */
    Lighting mLighting;             /* 0x01E4 */
    s32 mName;                      /* 0x0264 */
    s32 mMap;                       /* 0x0268 */
    u8 x26c_;                       /* 0x026C  0 at the end of every frame */
    u8 x26d_[3];
    s32 mPartWidth;                 /* 0x0270  half of part 27's box */
    void* mFloors[104];             /* 0x0274  see Game/Walls.h */
    void* mWalls[8];                /* 0x0414 */
    Vec4 mTurns[kRexParts];         /* 0x0434  a quaternion for each part, on top of the motion */
    Vec4 mPose[kRexParts];          /* 0x0724  the pose it ended in, legs and all */
    s32 mLegBends[2];               /* 0x0A14  0: as the motion has it; see RexFeet. The first is the leg of parts 38 to 43 */
    Limb* mLegs[2];                 /* 0x0A1C */
    Vec4 mFeet[2];                  /* 0x0A24  where they go */
    u8 xa44_[0x20];
    f32 mFall[2];                   /* 0x0A64  how fast each foot falls */
    Vec4 mFoot;                     /* 0x0A6C  the one that is moved: now, */
    Vec4 mFootFrom;                 /* 0x0A7C  from here */
    Vec4 mFootTo;                   /* 0x0A8C  to here */
    Vec4 mFootLeaves;               /* 0x0A9C  the directions of its curve there */
    Vec4 mFootArrives;              /* 0x0AAC */
    Vec4 mStride[2];                /* 0x0ABC  where the feet come down, seen from its middle */
    RexTask mWalk;                  /* 0x0ADC */
    Vec4 xb08_;
    Vec4 xb18_;
    Vec4 mGoal;                     /* 0x0B28  where it walks */
    Angles mGoalTurn;               /* 0x0B38 */
    s32 mYaw;                       /* 0x0B40  of the step of the first leg, */
    s32 mYawBefore;                 /* 0x0B44 */
    s32 mYawWay;                    /* 0x0B48 */
    s32 mYaw2;                      /* 0x0B4C  and of the second */
    s32 mYawBefore2;                /* 0x0B50 */
    s32 mYawWay2;                   /* 0x0B54 */
    s32 mSecondLeg;                 /* 0x0B58  1: the second one made the last step */
    s32 mStops;                     /* 0x0B5C */
    s32 mNoTurn;                    /* 0x0B60 */
    Vec4 mSteppedTo[2];             /* 0x0B64  mGoal at each leg's last step */
    Angles mSteppedTurn[2];         /* 0x0B84 */
    s32 xb94_;
    s32 mTurnSpeed;                 /* 0x0B98 */
    s32 mStandMotion;               /* 0x0B9C */
    s32 mWalkMotion;                /* 0x0BA0 */
    s32 mStopMotion;                /* 0x0BA4 */
    s32 mStepFrames;                /* 0x0BA8 */
    s32 xbac_;
    RexTask mTask;                  /* 0x0BB0 */
    s32 mMotion;                    /* 0x0BDC */
    s32 xbe0_[3];
    s32 mMotionFlags;               /* 0x0BEC */
    s32 xbf0_[4];
    s32 mWait;                      /* 0x0C00  stands still that long, -1: doesn't */
    s32 mWaitBefore;                /* 0x0C04 */
    s32 xc08_;
    f32 mWantedYaw;                 /* 0x0C0C */
    Vec4 mWantedPlace;              /* 0x0C10 */
    s32 xc20_;
    u8 xc24_[0xEC];
    Vec4 xd10_;
    s32 xd20_;
    s32 xd24_;
    Vec4 mFootStart;                /* 0x0D28 */
    s32 xd38_;
    s32 mGunUp;                     /* 0x0D3C  how far the guns turn up, negative, */
    s32 mGunDown;                   /* 0x0D40  and down */
    s32 mTurnVoice;                 /* 0x0D44  a sound that goes on */
    s32 mCry;                       /* 0x0D48  the same */
    u8 xd4c_[4];
    Target xd50_;                   /* 0x0D50  at part 25, */
    Target xe10_;                   /* 0x0E10  at part 41 */
    TargetDamage xed0_;             /* 0x0ED0  xd50_'s, */
    TargetDamage xef0_;             /* 0x0EF0  xe10_'s, */
    Target xf10_;                   /* 0x0F10  at part 26, */
    Target xfd0_;                   /* 0x0FD0  and at part 42 */
    TargetDamage x1090_;            /* 0x1090  xf10_'s */
    TargetDamage x10b0_;            /* 0x10B0  and xfd0_'s */
    Control x10d0_;
    u8 x11b0_[0xB0];
    Target x1260_;
    TargetDamage x1320_;            /* 0x1320 */
    Control x1340_;                 /* 0x1340 */
    u8 x1420_[0xB0];
    Target x14d0_;                  /* 0x14D0  part 4, can be hit once part 8 is broken */
    Target x1590_;                  /* 0x1590 */
    TargetDamage x1650_;            /* 0x1650 */
    u8 x1670_;                      /* 0x1670  1: x10d0_ and x1260_ are in use, */
    u8 x1671_;                      /* 0x1671  1: x1340_, x14d0_ and x1590_ */
    u8 x1672_[2];
    s32 x1674_;
    s32 x1678_;                     /* 0x1678  the life of part 14 */
    u8 x167c_[4];
    Target x1680_;
    TargetDamage x1740_;            /* 0x1740 */
    Angles x1760_;                  /* 0x1760 */
    s32 x1768_;                     /* 0x1768  frames that part 14 shakes, and how far */
    s32 x176c_;                     /* 0x176C  frames that it sparks */
    s32 mRayTime;                   /* 0x1770  frames that its ray stays on */
    u8 x1774_[0x20];
    s32 mSeesFar;                   /* 0x1794  how far it sees, */
    s32 mSeesAcross;                /* 0x1798  the angles it sees, from side to side, */
    s32 mSeesUp;                    /* 0x179C  and up and down */
    s32 x17a0_;                     /* 0x17A0  the last of the script's option 'e' */
    s32 x17a4_;
    s32 x17a8_;
    s32 x17ac_;
    s32 x17b0_;                     /* 0x17B0  frames for mWaits[6] */
    s32 x17b4_, x17b8_;             /* 0x17B4 */
    s32 x17bc_;                     /* 0x17BC  option 'c', millimeters */
    s32 x17c0_, x17c4_, x17c8_;     /* 0x17C0  by so much its weapons reach less than they could: guns, ray, missiles */
    s32 x17cc_, x17d0_, x17d4_;     /* 0x17CC  option 's': a number and two angles */
    s32 mGunShots;                  /* 0x17D8  option 'g', its guns: how often they shoot (a guess), */
    s32 mGunRest;                   /* 0x17DC  frames until the next time, */
    s32 mGunFrames;                 /* 0x17E0 */
    s32 mGunAngles[4];              /* 0x17E4 */
    s32 mGunSpread[2];              /* 0x17F4  added to those */
    s32 x17fc_, x1800_;             /* 0x17FC  four numbers that a bullet gets; the third: its range, */
    s32 mGunRange;                  /* 0x1804 */
    s32 mGunSpeed;                  /* 0x1808  from km in half a minute (as the game counts it) */
    s32 x180c_;
    s32 x1810_;
    s32 x1814_;                     /* 0x1814  the life of x1820_ */
    s32 x1818_;                     /* 0x1818  and of x18e0_ */
    u8 x181c_[4];
    Target x1820_;
    Target x18e0_;
    TargetDamage x19a0_;            /* 0x19A0 */
    TargetDamage x19c0_;            /* 0x19C0 */
    f32 x19e0_;                     /* 0x19E0 */
    s32 x19e4_;                     /* 0x19E4  option 'l', its ray */
    s32 mRayRest;                   /* 0x19E8  frames until the next time, */
    s32 mRayAngles[3];              /* 0x19EC */
    s32 mRaySpread[2];              /* 0x19F8 */
    s32 x1a00_;
    s32 mRayForce;                  /* 0x1A04  a guess */
    s32 mRayRange;                  /* 0x1A08 */
    s32 mRaySpeed;                  /* 0x1A0C */
    s32 mRayTurn;                   /* 0x1A10  an angle */
    s32 mRayColor[3];               /* 0x1A14  0 to 255 */
    void* mRayGlow;                 /* 0x1A20  what NewRayGlow made */
    s32 x1a24_;                     /* 0x1A24  option 'm', its missiles */
    s32 x1a28_;
    s32 mMissileRest;               /* 0x1A2C  frames until the next time */
    s32 mMissileAngles[2];          /* 0x1A30 */
    s32 x1a38_;
    s32 x1a3c_;
    s32 mMissileRange;              /* 0x1A40 */
    s32 mMissileSpeed;              /* 0x1A44 */
    Vec4* mMissileGoal;             /* 0x1A48  Snake's place or NULL */
    Vec4 x1a4c_;                    /* 0x1A4C  the rest of option 'p': places and angles, w: whether they count */
    Vec4 x1a5c_;
    Vec4 mReturnPlace;              /* 0x1A6C  where it goes on when it is made without 'p' */
    Angles mReturnTurn;             /* 0x1A7C */
    Vec4 x1a84_;
    Vec4 x1a94_;
    f32 x1aa4_, x1aa8_;             /* 0x1AA4  measures of its guns, */
    u8 x1aac_[8];
    f32 x1ab4_, x1ab8_;
    u8 x1abc_[8];
    s32 mGunLimits[4];              /* 0x1AC4 */
    u8 x1ad4_[4];
    f32 x1ad8_, x1adc_;             /* 0x1AD8  its ray, */
    u8 x1ae0_[4];
    s32 mRayLimits[3];              /* 0x1AE4 */
    u8 x1af0_[4];
    f32 x1af4_, x1af8_;             /* 0x1AF4  and both sides with missiles */
    u8 x1afc_[8];
    f32 x1b04_, x1b08_;
    u8 x1b0c_[4];
    u32 x1b10_;                     /* 0x1B10  see RexAttack.c: what is going on */
    s32 x1b14_;
    u8 x1b18_[8];
    s32 x1b20_;
    u8 x1b24_[8];
    u32 mBroken;                    /* 0x1B2C  1: part 4, 2: part 8 has no life left: the fight goes on to the next x2a84_ */
    s32 x1b30_;                     /* 0x1B30 */
    u8 x1b34_[0x3C];
    s32 x1b70_[4];                  /* 0x1B70  frames, like the next ones */
    s32 x1b80_;
    s32 x1b84_[3];                  /* 0x1B84 */
    s32 x1b90_[2];                  /* 0x1B90  mGunShots */
    u8 x1b98_[0x24];
    Angles x1bbc_;                  /* 0x1BBC */
    u8 x1bc4_[0x20];
    s32 mLeastRange;                /* 0x1BE4  of its three weapons, */
    s32 mMostRange;                 /* 0x1BE8 */
    s32 mMiddleRange;               /* 0x1BEC  between the two */
    s32 mLeastNear;                 /* 0x1BF0  the same less x17c0_ ... */
    s32 mMostNear;                  /* 0x1BF4 */
    s32 mMiddleNear;                /* 0x1BF8 */
    u8 x1bfc_[0x246];
    s16 mTurnStep;                  /* 0x1E42 */
    u8 x1e44_[0x2C];
    Angles x1e70_;                  /* 0x1E70  how part 8 is turned, */
    u8 x1e78_[0x10];
    Angles x1e88_;                  /* 0x1E88  part 14 */
    u8 x1e90_[0x10];
    Angles x1ea0_;                  /* 0x1EA0  and part 2 */
    u8 x1ea8_[0x7F8];
    s32 x26a0_;                     /* 0x26A0  functions of the script: part 8 is broken, */
    s32 x26a4_;                     /* 0x26A4  part 4 is, */
    s32 x26a8_;                     /* 0x26A8  Snake comes near, */
    s32 x26ac_;                     /* 0x26AC  or goes away. -1: none */
    s32 x26b0_;                     /* 0x26B0  mTurnStep at first */
    Body x26b4_;                    /* 0x26B4 */
    Body x26e0_;                    /* 0x26E0  goes with part 4 */
    u8 x270c_[0x2C];
    Body x2738_;                    /* 0x2738  goes with part 8 */
    Body mMissiles[3];              /* 0x2764  those of one side */
    Body mMissiles2[3];             /* 0x27E8  and of the other */
    Matrix x286c_[3];               /* 0x286C  where mMissiles are, seen from part 15, */
    Matrix x292c_[3];               /* 0x292C  and mMissiles2 from part 31 */
    u8 x29ec_[0x80];
    s32 mTaskKept;                  /* 0x2A6C  mTask.mNow: not begun again while it is mWanted */
    s32 mWanted;                    /* 0x2A70 */
    s32 x2a74_;
    u8 x2a78_;
    u8 x2a79_;
    u8 x2a7a_[2];
    s32 x2a7c_;                     /* 0x2A7C  counts its frames */
    s32 x2a80_;
    s32 x2a84_;
    Matrix x2a88_;
    s32 x2ac8_;
    s32 mShots[2];                  /* 0x2ACC  missiles gone from each side */
    s32 mAims[2];                   /* 0x2AD4  0 to 2 */
    s32 x2adc_;
    s32 x2ae0_;                     /* 0x2AE0  frames left of x2adc_ */
    s32 x2ae4_;                     /* 0x2AE4  frames that it can't see */
    Angles x2ae8_;                  /* 0x2AE8  where part 8 looks */
    Angles x2af0_;                  /* 0x2AF0 */
    f32 mGunPitch;                  /* 0x2AF8 */
    f32 mGunYaw;                    /* 0x2AFC */
    u8 x2b00_[0x18];
    RadarMark mMark;                /* 0x2B18 */
    u8 x2b3c_[4];
    Control x2b40_;                 /* 0x2B40  at its eye */
    u8 x2c20_[0xB0];
    Matrix* mEye;                   /* 0x2CD0  what it sees from */
    Vec4 x2cd4_;                    /* 0x2CD4  Snake's place (when it is made) */
    s32 x2ce4_;
    s32 x2ce8_;
    s32 x2cec_;                     /* 0x2CEC  its yaw, 0 to 0xFFF */
    u8 x2cf0_[4];
    f32 mLookX;                     /* 0x2CF4  where it looks, 4096 a turn */
    f32 mLookY;                     /* 0x2CF8 */
    f32 mLookZ;                     /* 0x2CFC */
    u8 x2d00_[4];
    s32 mLookFrames;                /* 0x2D04 */
    s32 mLookPoint;                 /* 0x2D08  which of the points around it, -1: none yet */
    s32 mLookStep;                  /* 0x2D0C  1 or -1 */
    u8 x2d10_[4];
    s32 mIsNear;                    /* 0x2D14  1: Snake is close behind a wall (a guess) */
    s32 mSide;                      /* 0x2D18  1, 2: which side shoots, 0: none */
    s32 x2d1c_;                     /* 0x2D1C  counts down */
    Vec4 x2d20_;
    f32 x2d30_;                     /* 0x2D30  how fast x2d20_, what it shoots at, goes, */
    s32 x2d34_;                     /* 0x2D34  and which way */
    void* mRay;                     /* 0x2D38  the actor of its ray, */
    Matrix mRayMatrix;              /* 0x2D3C  that begins there */
    s32 x2d7c_;                     /* 0x2D7C */
    RexBox* mBoxes;                 /* 0x2D80 */
    void* mBoxWalls[37];            /* 0x2D84 */
    u8 x2e18_[0x24];
    s32 x2e3c_;                     /* 0x2E3C  frames since mBroken */
    u8 x2e40_[0x10];
    LifeBar mLifeBar;               /* 0x2E50 */
    s32 mFullLife;                  /* 0x2EB8 */
    s32 mLifeShown;                 /* 0x2EBC  goes after mLife */
    s32 mLife;                      /* 0x2EC0 */
    s32 mLifeWait;                  /* 0x2EC4  frames until it does */
    s32 mHeadFlags;                 /* 0x2EC8  4: it turns */
    s32 mSnakeIsNear;               /* 0x2ECC  1: x26a8_ was called */
    u8 x2ed0_[0x68];
    f32 mGunAge;                    /* 0x2F38  half frames that a gun has been shooting, */
    f32 mNextShot;                  /* 0x2F3C  and when it shoots again */
    s32 x2f40_;                     /* 0x2F40  counts the frames of x176c_, */
    s32 x2f44_;                     /* 0x2F44  those with a broken part 2, */
    s32 x2f48_;                     /* 0x2F48  those it can't see in */
    s32 x2f4c_;                     /* 0x2F4C  and those of x1768_; -1: none */
    s32 x2f50_;
    f32 x2f54_;
    s32 x2f58_;                     /* 0x2F58  1: xc08_ was shortened (a guess) */
    u8 x2f5c_[4];
} Rex;
CHECK_SIZEOF(Rex, 0x2F60);
CHECK_OFFSETOF(Rex, mBody, 0x1B0);

/* RexAttack.c; -1: it can't, or it is over */
s32 fn_7F069670(Rex* self);                                         /* chooses what to do */
s32 fn_7F069C20(Rex* self);                                         /* a frame of a foot that comes down, */
s32 fn_7F069D10(Rex* self);                                         /* of its ray */
s32 fn_7F06A5D4(Rex* self);                                         /* and of its guns */

/* RexSetup.c */
extern Rex gRexKept;                                                /* 7F471DF0  a copy, for when the actor is gone */
extern s32 lbl_80558E94;                                            /* frames that a danger is near Snake (a guess) */
s32 fn_7F06B69C(f32 y, f32 x);                                      /* an angle, 4096 a turn */
void* NewRex(s32 name, s32 map);                                    /* 7F06E150 */

/* RexLegs.c */
void RexTaskInit(Rex* self, RexTask* task, RexTaskFunc* table);     /* 7F0846C4 */
void RexTaskWant(Rex* self, RexTask* task, s32 next, s32 r6);       /* 7F084734  doesn't use the last one */
s32 RexTaskRun(Rex* self, RexTask* task);                           /* 7F08476C */
void RexBend(Rex* self);                                            /* 7F084AFC  its legs reach mFeet */
void RexLegsEnd(Rex* self);                                         /* 7F084E84 */
void RexLegsInit(Rex* self);                                        /* 7F084EBC */

/* RexTasks.c */
void RexTasksInit(Rex* self);                                       /* 7F085BA0 */
s32 RexSetTask(Rex* self, s32 task);                                /* 7F085BCC */
void fn_7F0869C8(const Matrix* foot);                               /* 7F0869C8  splinters where it scrapes along the ground */

/* RexWalk.c */
void RexFeet(Rex* self);                                            /* 7F087F4C */
s32 RexSetMotion(Rex* self, s32 motion, s32 flags);                 /* 7F088270  -1: the one before isn't over */
void RexWalkInit(Rex* self);                                        /* 7F088500 */
s32 RexWalkSet(Rex* self, s32 step);                                /* 7F08852C */

/* RexTools.c */
s32 fn_7F06E1EC(Vec4* from, Vec4* to, Vec4* end, s32 length);   /* a line's end where an s16 can hold it; returns its length */
void fn_7F06E70C(Matrix* matrix, Vec4* at, Vec4* to);   /* a place as something with that matrix sees it */
s32 fn_7F06E7E4(u16 to, s32 word);                                  /* sends a message of one word */
Matrix* fn_7F06E824(Matrix* by, Matrix* from, Matrix* to);  /* turns one by the other; the places stay */

/* RexUpdate.c */
void RexUpdate(Rex* self);                                          /* 7F06E98C */
void RexEnd(Rex* self);                                             /* 7F06EF28 */
void fn_7F06F120(Rex* self, s32 every);                             /* sparks from part 14; at least every so many frames, -1: as before */
void fn_7F0709BC(Rex* self);

/* RexTurn.c, RexLook.c */
void fn_7F07173C(Rex* self);                                        /* turns or walks to where it saw Snake */
void fn_7F071C9C(Rex* self, s32 alert);                             /* sets x2adc_; 2: with a cry */
void RexLook(Rex* self);                                            /* 7F071D90  for Snake */
void fn_7F072958(Rex* self);                                        /* turns its parts */

/* others' */
u8 fn_7F071314(Rex* self, s32 task, s32 value);                     /* 1: that is what it does next */
void fn_7F07072C(Rex* self);
void fn_7F070CDC(Rex* self);
void fn_7F070F30(Rex* self);
void fn_7F07102C(Rex* self);

/* RexWalls.c: its floors, walls and boxes. Snake and the shots run into them */
void fn_7F0A1C24(const Matrix* from, Matrix* to);                   /* turns one the other way round; no places */
void fn_7F0A1CC0(Rex* self);                                        /* makes mFloors */
void fn_7F0A1F40(Rex* self);                                        /* they go along */
void fn_7F0A1FDC(Rex* self);                                        /* makes mWalls */
void fn_7F0A2190(Rex* self);                                        /* they go along */
void fn_7F0A21E8(Rex* self);                                        /* it hears a danger near Snake (a guess) */
void fn_7F0A23D0(Rex* self, RexBox* boxes);                         /* its boxes go along (a guess) */

void* fn_7F0CC314(void* glow, Matrix* from, s32 side, s32 force, s32 frames);   /* the ray (a guess); glow: what NewRayGlow made */

#endif
