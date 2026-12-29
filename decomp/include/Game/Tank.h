#ifndef GAME_TANK_H
#define GAME_TANK_H

#include "Engine/Actor.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/AimTarget.h"
#include "Game/FigureTargets.h"
#include "Game/LifeBar.h"
#include "Game/Target.h"

/* The tank of the Tank Hangar. Several files share it. Most fields' meanings are guesses from the few functions read so far. */

enum { kTankLinks = 17 };           /* parts of a track; the first two aren't bent */

typedef struct TankPoint {          /* whole millimeters */
    s32 x, y, z, w;
} TankPoint;

typedef struct TankTarget {
    Target mTarget;                 /* 0x00 */
    TargetDamage mDamage;           /* 0xC0 */
} TankTarget;
CHECK_SIZEOF(TankTarget, 0xE0);

/* One of its crew (guesses): the gunner in the hatch (Game/TankGunner.c), and the one who throws from it (Game/TankThrower.c), who has
   no targets. */
typedef struct TankMan {
    Actor mActor;                   /* 0x000 */
    Control mControl;               /* 0x030 */
    u8 x110_[0xB0];
    Lighting mLighting;             /* 0x1C0   */
    Body mBody;                     /* 0x240 */
    u8 x26c_[4];
    union {
        Target mTarget;             /* 0x270  moves with his part 12, the smaller one */
        struct {
            u8 x270_[0x50];
            Vec4 mPlace;            /* 0x2C0  that target's */
        };
    };
    Target mTarget2;                /* 0x330  with his part 2 */
    TargetDamage mDamage;           /* 0x3F0  of both */
    AimTarget mAim;                 /* 0x410 */
    Matrix x430_;                   /* 0x430  the second target's place, not turned */
    u8 mIsNew;                      /* 0x470  until its first update */
    struct Tank* mTank;             /* 0x474 */
    u8 mHasLanded;                  /* 0x478 */
    s32 mWeapon, mItem;             /* 0x47C  Snake's: put away while he is out */
    s32 mHeight;                    /* 0x484  of the body when the motion began */
    s32 x488_;                      /* 0x488 */
    u8 x48c_[8];
    s32 mBlinkTime;                 /* 0x494  left until he is gone */
    u8 x498_[4];
    s32 mWaitTime;                  /* 0x49C  before the thrower comes out, and after he went in */
    s32 x4a0_;                      /* 0x4A0 */
    s32 mSceneTime;                 /* 0x4A4 */
    s32 x4a8_;                      /* 0x4A8 */
    s32 mTime;                      /* 0x4AC  frames of the thrower's motion */
    s32 mFlyX, mFlyZ;               /* 0x4B0  how he is thrown out */
    s32 x4b8_;                      /* 0x4B8 */
    u8 x4bc_[4];
    Control mBodyControl;           /* 0x4C0  its mStep: what the body's motion adds */
    u8 x5a0_[0xB8];
    Vec4 mOffset;                   /* 0x658  from the hatch */
    void* mMarks;                   /* 0x668  an actor (7F22DD68) */
    u8 x66c_[4];
} TankMan;
CHECK_OFFSETOF(TankMan, mPlace, 0x2C0);
CHECK_OFFSETOF(TankMan, mAim, 0x410);
CHECK_OFFSETOF(TankMan, mOffset, 0x658);
CHECK_SIZEOF(TankMan, 0x670);

typedef struct Tank {
    struct Actor* mNext;            /* 0x000  an Actor's first fields */
    u8 mActor[0x1C];
    Control mControl;               /* 0x020 */
    u8 x100_[0xB0];
    Lighting mLighting;             /* 0x1B0 */
    Body mBody;                     /* 0x230 */
    Body mLeft[2];                  /* 0x25C  the tracks: two models of each, shown in turn (a guess) */
    Body mRight[2];                 /* 0x2B4 */
    u8 mIsFirst;                    /* 0x30C  1: nothing is known of the frame before (a guess) */
    u8 x30d_[3];
    s32 mName;                      /* 0x310 */
    s32 mMap;                       /* 0x314 */
    u8 x318_[8];
    Control mControlBefore;         /* 0x320  as it was a frame before, with what follows it */
    u8 x400_[0xB0];
    Body mBodyBefore;               /* 0x4B0 */
    u8 x4dc_;                       /* 0x4DC */
    u8 x4dd_[3];
    LifeBar mBar;                   /* 0x4E0 */
    u8 x548_[8];
    TankTarget mTouch;              /* 0x550 */
    TankTarget mTargets[7];         /* 0x630 */
    u32 mState;                     /* 0xC50  2: usual; 6: drives nowhere */
    u8 xc54_;                       /* 0xC54 */
    u8 xc55_[3];
    s32 mSpeedMost;                 /* 0xC58  what mSpeedLimit begins with, from the script */
    s32 mSpeedMax;                  /* 0xC5C */
    s32 mSpeedLimit;                /* 0xC60  twice what it may drive */
    s32 mPower;                     /* 0xC64  how fast it speeds up and turns, up to mSpeedMax */
    s32 mBrake;                     /* 0xC68  how fast it slows down */
    s32 xc6c_, xc70_;               /* 0xC6C  their product is all its life (a guess) */
    s32 xc74_;                      /* 0xC74  frames */
    s32 mSpeedLoss;                 /* 0xC78  what the tracks lose with every mHitsPart of damage */
    s32 mPowerLoss;                 /* 0xC7C */
    s32 mHitsPart;                  /* 0xC80 */
    s32 mSpeedMin;                  /* 0xC84 */
    s32 mPowerMin;                  /* 0xC88 */
    s32 mForce;                     /* 0xC8C  of being run over at full speed */
    s32 mForceMost;                 /* 0xC90 */
    s32 xc94_, xc98_;               /* 0xC94  the speeds that belong to them (a guess) */
    s32 xc9c_;                      /* 0xC9C */
    s32 mGunRange, mGunPause;       /* 0xCA0  the machine gun (a guess): option g */
    s32 mGunAngle;                  /* 0xCA8 */
    s32 mCameraDistance;            /* 0xCAC  beyond it the camera looks from the other side (a guess) */
    s32 mGunSpeed;                  /* 0xCB0  a bullet's (a guess) */
    s32 mShellPause, mShellRange;   /* 0xCB4  the cannon: option c (a guess) */
    s32 xcbc_;                      /* 0xCBC */
    s32 mWakeDistance;              /* 0xCC0  it begins to fight */
    s32 mShellSpeed;                /* 0xCC4  (a guess) */
    Vec4 mStart;                    /* 0xCC8  from the script; w 0: none given */
    Angles mStartAngles;            /* 0xCD8  w 0: none given, as in the next two */
    Angles mStartTurret;            /* 0xCE0 */
    Angles mStartGun;               /* 0xCE8 */
    s32 xcf0_, xcf4_;               /* 0xCF0  option o */
    s32 mThrowAngle;                /* 0xCF8  to each side */
    s32 mThrowDistance;             /* 0xCFC  how far off Snake can throw something into the hatch (a guess) */
    s32 xd00_;                      /* 0xD00 */
    u8 xd04_;                       /* 0xD04 */
    s32 xd08_;                      /* 0xD08  a speed */
    s32 xd0c_;                      /* 0xD0C */
    s32 mStamina;                   /* 0xD10 */
    s32 mLife;                      /* 0xD14 */
    u8 xd18_;                       /* 0xD18 */
    s32 xd1c_;                      /* 0xD1C  frames */
    s32 xd20_;                      /* 0xD20 */
    s32 mScriptEnd;                 /* 0xD24  a function of the script, below 0: none */
    s32 mScriptBeaten;              /* 0xD28 */
    s32 mForceOf;                   /* 0xD2C  its speed is multiplied by this and divided by the next for its force */
    s32 mForcePart;                 /* 0xD30 */
    s32 xd34_;                      /* 0xD34  frames */
    s32 xd38_;                      /* 0xD38 */
    u32 mMoveBefore;                /* 0xD3C */
    u32 mMove;                      /* 0xD40  how it drives now, 0: it stands or stops */
    Vec4 mVelocity;                 /* 0xD44  256 are a millimeter a frame */
    Vec4 mSnake;                    /* 0xD54  where Snake was last seen */
    s16 mGoal[4];                   /* 0xD64  x, y, z: where it drives */
    s32 mDistance;                  /* 0xD6C  to mSnake */
    s32 mVolume;                    /* 0xD70  of its sounds, by that distance */
    u8 mUsesCannon;                 /* 0xD74  1: Snake is so far away that the gunner has nothing to do */
    u8 xd75_[3];
    s32 mSpeed;                     /* 0xD78  of the last frame */
    s32 mTurn;                      /* 0xD7C */
    s32 mTilt;                      /* 0xD80  how far it leans when it starts or stops */
    s32 mLeftFrame;                 /* 0xD84  which of the track's two models */
    s32 mRightFrame;                /* 0xD88 */
    s32 mLeftWay;                   /* 0xD8C  1 or -1: forward or back */
    s32 mRightWay;                  /* 0xD90 */
    s32 mLinkLength;                /* 0xD94  so far a track moves until its model changes */
    Vec4 mLeftPlace;                /* 0xD98  where that was the last time */
    Vec4 mRightPlace;               /* 0xDA8 */
    Angles mLean;                   /* 0xDB8  added to its rotation */
    s32 mSink;                      /* 0xDC0  how much lower its body is */
    s16 mZoneGoal[4];               /* 0xDC4  the middle of a zone next to the one it would have left */
    TankMan* mMan;                  /* 0xDCC  or NULL */
    Vec4 xdd0_;                     /* 0xDD0  a place */
    TankMan* xde0_;                 /* 0xDE0  the thrower, or NULL */
    u32 xde4_;                      /* 0xDE4 */
    s32 xde8_;                      /* 0xDE8 */
    s32 xdec_;                      /* 0xDEC */
    s32 xdf0_;                      /* 0xDF0  chooses the thrower's motion: up to 3, up to 5, more */
    u32 xdf4_;                      /* 0xDF4  2, 3: the camera shows its turret, its hatch */
    s32 xdf8_;                      /* 0xDF8  frames */
    s32 mLifeShare;                 /* 0xDFC  1024: all of it */
    u8 xe00_[4];
    s16 mLeftTurn;                  /* 0xE04  of the wheels, each frame */
    s16 mRightTurn;                 /* 0xE06 */
    Angles mCannonGoal;             /* 0xE08  where turret (y) and cannon (x) turn to, worked out every fourth frame */
    Angles mGunGoal;                /* 0xE10  the same for the machine gun */
    s16 mGround[10][4];             /* 0xE18  y: the ground's height under ten points of its tracks, five looked up a frame */
    s32 xe68_;                      /* 0xE68 */
    s32 mTrackNoise;                /* 0xE6C  counts down to the end of the tracks' sound */
    u32 mTrackSound;                /* 0xE70  sounds that go on, 0: none */
    u32 mEngineSound;               /* 0xE74 */
    u32 mDriveSound;                /* 0xE78 */
    u32 xe7c_;                      /* 0xE7C  one more: the machine gun's */
    f32 mDriveVolume;               /* 0xE80  0 to 1 */
    s32 xe84_[5];                   /* 0xE84  timers, to 0xEC7 */
    s32 mTiltTime;                  /* 0xE98  frames until mTilt is over */
    s32 xe9c_[2];
    s32 mLeftTime;                  /* 0xEA4  after a change of mLeftWay */
    s32 mRightTime;                 /* 0xEA8 */
    s32 xeac_;                      /* 0xEAC */
    s32 xeb0_;                      /* 0xEB0  after it started or stopped */
    s32 xeb4_[3];                   /* 0xEB4 */
    s32 mStillTime;                 /* 0xEC0  frames without moving */
    s32 xec4_[3];                   /* 0xEC4 */
    TankPoint mBoxes[5][2];         /* 0xED0  opposite corners, as the tank sees them */
    TankPoint mHatchBox[2];         /* 0xF70 */
    TankPoint mOuterBoxes[3][2];    /* 0xF90  body, left and right track, with some room */
    u8 xff0_[0x40];
    void* x1030_[13];               /* 0x1030  more things like mFloors: the turret's sides (a guess) */
    void* x1064_[14];               /* 0x1064  and the body's */
    void* mWalls[5][4];             /* 0x109C  around mBoxes */
    void* mFloors[5][2];            /* 0x10EC  their tops and bottoms */
    void* mFloorsBefore[5][2];      /* 0x1114  of the frame before */
    union {
        Angles mTurns[17];          /* 0x113C  of its parts, on top of the motion */
        struct {
            u8 x113c_[0x1A];
            s16 mTurretYaw;         /* 0x1156 */
        };
    };
    Angles mTurnsBefore[17];        /* 0x11C4 */
    Vec4 mTurnsInRadians[17];       /* 0x124C */
    u8 x135c_[0x50];
    Vec mLeftSway[17];              /* 0x13AC  how far each link is from its usual place */
    Vec mRightSway[17];             /* 0x1478 */
    Vec4 mLeftTurns[17];            /* 0x1544  of the links, in radians */
    Vec4 mRightTurns[17];           /* 0x1654 */
    Vec4 mLeftTurns2[17];           /* 0x1764  the same for the second models */
    Vec4 mRightTurns2[17];          /* 0x1874 */
    Vec mLeftLinks[17];             /* 0x1984  where each touches the ground */
    Vec mRightLinks[17];            /* 0x1A50 */
    s32 x1b1c_[17];                 /* 0x1B1C  below 0: that part isn't turned */
    ObjectPart* mParts[17];         /* 0x1B60  0: its body, 3: its turret, 12: its hatch (a guess) */
    s32 x1ba4_;                     /* 0x1BA4  a part's number */
    s32 mSnakeWay;                  /* 0x1BA8  the angle from Snake's facing to it */
    s32 mHideTime;                  /* 0x1BAC  so long the gunner stays in the tank */
    s32 mAimedTime;                 /* 0x1BB0  so long Snake may still aim at him before he hides */
    void* x1bb4_;                   /* 0x1BB4  the left track's own texture coordinates: they move */
    void* x1bb8_;                   /* 0x1BB8  the right one's */
    s32 mHatchTime;                 /* 0x1BBC  so long the camera still shows the hatch */
    s32 mHatchShown;                /* 0x1BC0  1: it did so once */
    s32 mTrackSide;                 /* 0x1BC4  -1: the left track was hit */
    Vec4* mTrackHit;                /* 0x1BC8  where */
    s32 x1bcc_;                     /* 0x1BCC  option t */
    s32 mTrackTime;                 /* 0x1BD0  so long the camera still shows the track */
    u8 x1bd4_[4];
    Vec4 x1bd8_;                    /* 0x1BD8  what fn_7F249A20 gets */
    f32 x1be8_, x1bec_, x1bf0_;     /* 0x1BE8 */
    u8 x1bf4_[8];
    s32 x1bfc_;                     /* 0x1BFC */
    s8 x1c00_;                      /* 0x1C00 */
    struct Actor* x1c04_;           /* 0x1C04 */
    struct Actor* x1c08_;           /* 0x1C08 */
    s32 mLeftDirection;             /* 0x1C0C  0x10 forward, 0x20 back */
    s32 mRightDirection;            /* 0x1C10 */
    struct Actor* x1c14_;           /* 0x1C14 */
    s32 x1c18_;                     /* 0x1C18 */
    s32 x1c1c_;                     /* 0x1C1C  frames */
    s32 x1c20_;                     /* 0x1C20  option f */
    s32 x1c24_;                     /* 0x1C24  frames until the hatch may open */
    s32 mHatchDelay;                /* 0x1C28  at 1 the thrower comes out */
    u8 x1c2c_[4];
} Tank;
CHECK_SIZEOF(Tank, 0x1C30);
CHECK_OFFSETOF(Tank, mStart, 0xCC8);
CHECK_OFFSETOF(Tank, mOuterBoxes, 0xF90);
CHECK_OFFSETOF(Tank, mLeftTurns, 0x1544);
CHECK_OFFSETOF(Tank, xdf8_, 0xDF8);
CHECK_OFFSETOF(Tank, mHatchDelay, 0x1C28);
CHECK_OFFSETOF(Tank, mControlBefore, 0x320);
CHECK_OFFSETOF(Tank, mBodyBefore, 0x4B0);
CHECK_OFFSETOF(Tank, mTargets, 0x630);
CHECK_OFFSETOF(Tank, mBar, 0x4E0);
CHECK_OFFSETOF(Tank, mForce, 0xC8C);
CHECK_OFFSETOF(Tank, mWakeDistance, 0xCC0);
CHECK_OFFSETOF(Tank, mThrowAngle, 0xCF8);
CHECK_OFFSETOF(Tank, mScriptEnd, 0xD24);
CHECK_OFFSETOF(Tank, mForcePart, 0xD30);
CHECK_OFFSETOF(Tank, xde0_, 0xDE0);
CHECK_OFFSETOF(Tank, x1030_, 0x1030);
CHECK_OFFSETOF(Tank, mTurnsInRadians, 0x124C);
CHECK_OFFSETOF(Tank, x1b1c_, 0x1B1C);
CHECK_OFFSETOF(Tank, mTrackTime, 0x1BD0);
CHECK_OFFSETOF(Tank, x1bf0_, 0x1BF0);
CHECK_OFFSETOF(Tank, x1c18_, 0x1C18);
CHECK_OFFSETOF(Tank, mState, 0xC50);
CHECK_OFFSETOF(Tank, mPowerMin, 0xC88);
CHECK_OFFSETOF(Tank, mMoveBefore, 0xD3C);
CHECK_OFFSETOF(Tank, mSpeed, 0xD78);
CHECK_OFFSETOF(Tank, mLeftTurn, 0xE04);
CHECK_OFFSETOF(Tank, mGround, 0xE18);
CHECK_OFFSETOF(Tank, mDriveVolume, 0xE80);
CHECK_OFFSETOF(Tank, mTiltTime, 0xE98);
CHECK_OFFSETOF(Tank, mStillTime, 0xEC0);
CHECK_OFFSETOF(Tank, mBoxes, 0xED0);
CHECK_OFFSETOF(Tank, mWalls, 0x109C);
CHECK_OFFSETOF(Tank, mFloors, 0x10EC);
CHECK_OFFSETOF(Tank, mTurretYaw, 0x1156);
CHECK_OFFSETOF(Tank, mLeftSway, 0x13AC);
CHECK_OFFSETOF(Tank, mLeftLinks, 0x1984);
CHECK_OFFSETOF(Tank, mParts, 0x1B60);
CHECK_OFFSETOF(Tank, x1bfc_, 0x1BFC);
CHECK_OFFSETOF(Tank, mLeftDirection, 0x1C0C);
CHECK_OFFSETOF(Tank, x1c20_, 0x1C20);

extern Tank* gTank;                                     /* 80557708  the one there is, or NULL */

extern Tank* lbl_8055770C;                              /* the tank as well */
extern void* lbl_8057F958;                              /* functions of Game/TankUpdate.c and Game/TankCamera.c while it is there */
extern void* lbl_8057F95C;

void fn_7F249A20(Vec4 at, f32 a, f32 b);                /* sets where the gunner sits (a guess) */

/* Game/Tank.c */
void* NewTank(s32 name, s32 map);                       /* 7F027B68  reads the script's options, too */
void TankFloorsMove(Tank* self);                        /* 7F027510  x1030_ and x1064_ go where its parts are */

/* Game/TankUpdate.c */
void TankUpdate(Tank* self);                            /* 7F02AC20  its frame */
void TankEnd(Tank* self);                               /* 7F02B878 */

/* Game/TankTracks.c */
void ObjectWrapTextures(Object** object);               /* 7F02F854  a Body's, or a pointer to one */
void TankTracksUpdate(Tank* self);                      /* 7F02FE70 */

void TankTrackPoints(Body* left, Body* right, Vec4* points, u8 inMiddle);    /* 7F0306EC  ten points under them */

/* Game/TankGround.c */
void TankStandOnGround(Tank* self);                     /* 7F030A48  its height and rotation by the ground under its tracks */
void TankLean(Tank* self);                              /* 7F031298 */
void TankTargetsUpdate(Tank* self);                     /* 7F031590 */
void TankWallsUpdate(Tank* self);                       /* 7F031970 */

/* Game/TankGuns.c */
void TankCannonUpdate(Tank* self);                      /* 7F037260  aims it and fires */
void TankGunUpdate(Tank* self);                         /* 7F037ED0  the same for the machine gun and its gunner */
void TankRecoil(Tank* self);                            /* 7F039280  leans back after a shot of the cannon */

/* Game/TankDrive.c */
u8 VolumeByDistance(Vec4* at, s32 least, s32 most, s32 near, s32 far);      /* 7F031B64  of the camera or Snake, the nearer one */
void TankDrive(Tank* self);                             /* 7F031C4C */

/* Game/TankGunner.c */
void TankGunnerHit(Target* attack, Target* target, void* data);                 /* 7F034D38  data: the gunner or NULL */
TankMan* NewTankGunner(Tank* tank);                     /* 7F035344 */
void TankGunnerDie(TankMan* self, s32 byForce);         /* 7F03576C  byForce: he is thrown out of the hatch */

/* Game/TankThrower.c */
void TankHatchUpdate(Tank* self);                       /* 7F036648  lets the thrower out now and then */

#endif
