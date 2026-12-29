#ifndef GAME_WOLF_H
#define GAME_WOLF_H

#include "Engine/Actor.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/LifeBar.h"
#include "Game/Radar.h"
#include "Game/Target.h"

/* Sniper Wolf (the name on her life bar): she shoots at Snake from one of several places and walks from one to the next. The file before
 * makes and moves her, WolfAct.c is her frame in between, WolfThink.c decides what she does. */

enum {
    kWolfBones = 21,
    kWolfTargets = 11,
    kWolfPlaces = 32
};

/* Which part each of her targets goes with. */
typedef struct WolfPart {
    struct Wolf* mOwner;            /* 0x0 */
    Matrix* mMatrix;                /* 0x4 */
    s32 mBone;                      /* 0x8 */
} WolfPart;
CHECK_SIZEOF(WolfPart, 0xC);

typedef struct Wolf {
    Actor mActor;                   /* 0x0000 */
    Control mControl;               /* 0x0030 */
    u8 x110_[0xB0];                 /* 0x0110  goes with the control */
    Body mBody;                     /* 0x01C0 */
    void* mGear;                    /* 0x01EC  the actor of her rifle (a guess) */
    Angles mTurns[kWolfBones];      /* 0x01F0  for her bones */
    Lighting mLighting;             /* 0x0298 */
    u8 x318_[8];
    Target mTargets[kWolfTargets];  /* 0x0320 */
    WolfPart mParts[kWolfTargets];  /* 0x0B60 */
    u8 xbe4_[0xC];
    Target mTouch;                  /* 0x0BF0 */
    u8 xcb0_[0xC0];
    TargetDamage mDamage;           /* 0x0D70  of all her targets */
    Angles mTouchMove;              /* 0x0D90  mTouch is that far from the bone mTouchBone, millimeters */
    u32 xd98_;                      /* 0x0D98  these two: voices, 0: none */
    u32 xd9c_;
    s32 mHeight;                    /* 0x0DA0  what mControl.mHeight is made of */
    s32 mMotion;                    /* 0x0DA4 */
    u8 xda8_[8];
    s32 mBegan;                     /* 0x0DB0 */
    s32 mPhase;                     /* 0x0DB4  always 0 */
    s32 mState;                     /* 0x0DB8  see WolfThink.c */
    s32 mSnakeDistance;             /* 0x0DBC */
    s32 mShots;                     /* 0x0DC0  left in the rifle */
    s32 mClip;                      /* 0x0DC4  5 */
    s32 xdc8_;
    s32 mAimTime;                   /* 0x0DCC  until she shoots */
    s32 xdd0_;                      /* 0x0DD0  counts down */
    s32 xdd4_;                      /* 0x0DD4  the same */
    s32 mTime;                      /* 0x0DD8  of the state */
    s32 mWalked;                    /* 0x0DDC  frames since she went off */
    s32 mLife;                      /* 0x0DE0 */
    s32 mMaxLife;                   /* 0x0DE4  -1: it isn't a fight (a guess) */
    s32 mNoticed;                   /* 0x0DE8  1: Snake looks at her with his weapon 4, and she will leave */
    s32 mNoticeTime;                /* 0x0DEC */
    u8 xdf0_[4];
    s32 mSwayShift;                 /* 0x0DF4  her aim goes up and down */
    s32 mSwaySpeed;                 /* 0x0DF8 */
    s32 mSnakeIsFar;                /* 0x0DFC  1: he is beyond mLine and is shot whatever he does */
    s32 xe00_;
    s32 xe04_;
    s32 xe08_;
    s32 mBackwards;                 /* 0x0E0C  1: she goes to the places in falling order */
    u8 xe10_[0x1C];
    s32 mWasHit;                    /* 0x0E2C */
    u8 xe30_[0x104];
    s32 xf34_;
    u8 xf38_[4];
    s32 xf3c_;
    u8 xf40_[0x2C];
    s32 mPlaceCount;                /* 0x0F6C  the script's option u */
    s32 mPlaceKinds[kWolfPlaces];   /* 0x0F70  the option m: how she shoots there, 0: kneeling, 1: standing, 2: lying (a guess), 3: not */
    s32 mPlace;                     /* 0x0FF0 */
    s32 mNextPlace;                 /* 0x0FF4 */
    Vec4 mPlaces[kWolfPlaces];      /* 0x0FF8  the option p */
    Vec4 mGoal;                     /* 0x11F8 */
    Angles x1208_;
    u8 x1210_[4];
    s32 mScene;                     /* 0x1214  the option k: 0, 1, 2 */
    u8 x1218_[4];
    s32 mStays;                     /* 0x121C  1: she doesn't choose another place next time */
    s32 x1220_;
    s16 x1224_[3];
    u8 x122a_[0xA];
    s32 mIsDone;                    /* 0x1234  1: she is beaten */
    s32 x1238_;                     /* 0x1238  the option c */
    s32 x123c_;
    s32 x1240_;                     /* 0x1240  the option d */
    s32 x1244_;
    s32 mLine;                      /* 0x1248  the option o: a z, see mSnakeIsFar */
    s32 x124c_;                     /* 0x124C  the option g */
    s32 x1250_;
    s32 mEndSide;                   /* 0x1254  where Snake was when the end began: 1: at a smaller x than hers, -1: not */
    s32 x1258_;                     /* 0x1258  the option i */
    s32 x125c_;                     /* 0x125C  the option j */
    s32 x1260_;                     /* 0x1260  the option q; 2: she may shoot at others than Snake */
    s32 x1264_;
    s32 x1268_;
    s32 x126c_;
    s32 mIsAiming;                  /* 0x1270 */
    Vec4 mAim;                      /* 0x1274  what she aims at */
    s32 mAimsAtOther;               /* 0x1284  1: not at Snake (see fn_7F37E8A4) */
    s32 x1288_;
    s32 mMusic;                     /* 0x128C  1: it was started */
    Angles x1290_;
    u8 x1298_[0x18];
    s32 mEndCamera;                 /* 0x12B0  1: the camera looks at Snake as he goes */
    s32 mSafeTime;                  /* 0x12B4  frames in which nothing hurts her, -1: that is over */
    void* mEndTask;                 /* 0x12B8  what runs while it looks (a guess) */
    u8 x12bc_[4];
    LifeBar mLifeBar;               /* 0x12C0 */
    RadarMark mMark;                /* 0x1328 */
    s32 x134c_;
    s32 mScript;                    /* 0x1350  the option e: runs when she is beaten, -1: none */
    s32 x1354_;
    s32 mSafeTime2;                 /* 0x1358 */
    s32 x135c_;
    s32 mTouchBone;                 /* 0x1360 */
    u8 x1364_[4];
    s32 mIsScene;                   /* 0x1368  1: mMaxLife is -1 */
    s32 mSceneHit;                  /* 0x136C */
    s32 x1370_;
    u8 x1374_[4];
    void* mWear;                    /* 0x1378  the actor of what hangs on her clothes, NULL: not loaded */
    s32 mHasOther;                  /* 0x137C  the option b: the other controller port may be used */
    void* mTextWindow;              /* 0x1380 */
    s32 mTextX;                     /* 0x1384 */
    s32 x1388_[2];
} Wolf;
CHECK_OFFSETOF(Wolf, mTargets, 0x320);
CHECK_OFFSETOF(Wolf, mTouch, 0xBF0);
CHECK_OFFSETOF(Wolf, mState, 0xDB8);
CHECK_OFFSETOF(Wolf, mWasHit, 0xE2C);
CHECK_OFFSETOF(Wolf, mPlaces, 0xFF8);
CHECK_OFFSETOF(Wolf, mScene, 0x1214);
CHECK_OFFSETOF(Wolf, mAim, 0x1274);
CHECK_OFFSETOF(Wolf, mSafeTime, 0x12B4);
CHECK_OFFSETOF(Wolf, mScript, 0x1350);
CHECK_SIZEOF(Wolf, 0x1390);

extern s32 lbl_7F471690;                    /* how far from a place she stands, along her way to Snake */
extern Angles lbl_7F471694;                 /* 0, 0, 0 */

void fn_7F28FF84(void (*fn)(void));         /* these two give Snake's actor functions to call */
void fn_7F28FFA0(s32 (*fn)(void));

/* Wolf.c */
Wolf* NewWolf(s32 name, s32 map);           /* 7F05881C */

/* WolfAct.c */
void WolfInitThink(Wolf* self);             /* 7F05898C */
void WolfAct(Wolf* self);                   /* 7F0589AC  her frame: what she decides and what comes of it for her targets */

/* WolfThink.c */
void WolfThinkInit(Wolf* self);             /* 7F05B9B0 */
void WolfThink(Wolf* self);                 /* 7F05AEB0 */
void WolfHitFunc(Target* attack, Target* target, void* data);       /* 7F05B55C  data: the address of a pointer to her */
void WolfHit(Target* attack, Target* target, Wolf* self);           /* 7F05B580 */

/* Wolf.c: what hangs on her clothes, as an actor; NULL: not loaded */
void* WolfGear(Body* body);
void* WolfParkaGear(Body* body);

#endif
