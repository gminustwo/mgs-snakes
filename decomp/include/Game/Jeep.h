#ifndef GAME_JEEP_H
#define GAME_JEEP_H

#include "Engine/Actor.h"
#include "Game/JeepChase.h"
#include "Game/Target.h"

/* Snake's jeep in the chase (Game/Jeep.c), and what Liquid's (7F099108) and a third one (7F0B06F4) use of it. */

enum { kJeepWalls = 9, kJeepFloors = 4, kJeepParts = 5 };

struct Jeep;
typedef void (*JeepFunc)(struct Jeep* self);

typedef struct Jeep {
    Actor mActor;                   /* 0x000 */
    void* mDriver;                  /* 0x030 */
    s32 mMap;                       /* 0x034 */
    u8 x38_[8];
    Control mControl;               /* 0x040  its place is seen from gJeepChase.mPlace */
    u8 x120_[0xB0];
    Target mTarget;                 /* 0x1D0 */
    TargetDamage mDamage;           /* 0x290 */
    TargetPush mPush;               /* 0x2B0 */
    u8 x2c4_[0xC];
    Body mBody;                     /* 0x2D0 */
    Body mWheels;                   /* 0x2FC */
    Lighting mLights[kJeepParts];   /* 0x328  one for each body */
    u8 x5a8_[0x188];
    Body mBeams[2];                 /* 0x730  the light of its lamps (a guess) */
    Body mBrakeLights;              /* 0x788  shown while it brakes (a guess) */
    u8 x7b4_[0x80];
    Vec4 mPlace;                    /* 0x834  on the road */
    Vec4 mPlaceBefore;              /* 0x844 */
    Angles mStep;                   /* 0x854  how far it goes in this frame */
    Angles mSlide;                  /* 0x85C  the same when it began to brake */
    Angles mStepBefore;             /* 0x864 */
    Angles mRotation;               /* 0x86C */
    Angles mRotationBefore;         /* 0x874 */
    Vec4 mBodyTurns[4];             /* 0x87C  for the bones of the body and the lights */
    Vec4 mWheelTurns[17];           /* 0x8BC  mWheelAngles in radians. The first five count */
    Angles mWheelAngles[15];        /* 0x9CC  1, 2: behind (a guess), 3, 4: those that steer */
    s16 mLane;                      /* 0xA44  how far from the middle of the road, */
    s16 mLaneTo;                    /* 0xA46  and where it goes */
    s32 mTime;                      /* 0xA48 */
    s32 mSpeed;                     /* 0xA4C  mm per frame */
    s32 mSpeedTo;                   /* 0xA50 */
    s32 xa54_;
    s32 mState;                     /* 0xA58  of mUpdate */
    s32 mBumpTime;                  /* 0xA5C  after it was hit from behind */
    s32 mHurtTime;                  /* 0xA60 */
    s32 mWheelSpeed;                /* 0xA64 */
    s32 mSteer;                     /* 0xA68  the angle of the front wheels */
    u8 xa6c_[8];
    JeepFunc mUpdate;               /* 0xA74 */
    Vec4 mPushed;                   /* 0xA78  by Liquid's jeep */
    s32 mIsPushed;                  /* 0xA88 */
    s32 mSparks;                    /* 0xA8C  frames, see JeepSparks */
    s32 mSpeedBefore;               /* 0xA90 */
    s32 mBreaks;                    /* 0xA94  frames until the next barrier breaks, 0: none */
    s32 mSaid;                      /* 0xA98  1: the first line */
    s32 mBangTime;                  /* 0xA9C */
    void* mWalls[kJeepWalls];       /* 0xAA0 */
    void* mFloors[kJeepFloors];     /* 0xAC4 */
    s32 mEngine;                    /* 0xAD4  its sound, 0: none */
    u8 xad8_[8];
} Jeep;
CHECK_SIZEOF(Jeep, 0xAE0);
CHECK_OFFSETOF(Jeep, mBody, 0x2D0);
CHECK_OFFSETOF(Jeep, mBeams, 0x730);
CHECK_OFFSETOF(Jeep, mPlace, 0x834);
CHECK_OFFSETOF(Jeep, mLane, 0xA44);
CHECK_OFFSETOF(Jeep, mUpdate, 0xA74);
CHECK_OFFSETOF(Jeep, mEngine, 0xAD4);

void JeepBangs(s32* time);                              /* 7F093FF0  a voice, a jolt and a vibration now and then */
void JeepBrakeLights(Body* body, Body* lights, const Angles* step, const Angles* before);      /* 7F094178 */
void JeepWheelTurns(Vec4* turns, const Angles* angles);                         /* 7F0942F8 */
void JeepMoveWalls(void** walls, void** floors, Matrix* matrix);                /* 7F094D78 */
void JeepFreeWalls(void** walls, void** floors);                                /* 7F094E5C */
void JeepMakeWalls(void** walls, void** floors, s32 map, Matrix* matrix);       /* 7F094ED8 */
void* NewJeep(s32 name, s32 map);                       /* 7F0953E0 */
s32 JeepSpeed(void);                                    /* 7F09661C */
s32 JeepPlace(s16* to);                                 /* 7F096630  returns its lane */
Angles* JeepStep(s32 before);                           /* 7F09695C  how far it went in this frame, or the one before */

/* Game/JeepMove.c, for both jeeps */
s32 JeepHitsRoad(Control* control, Vec4* place, s32* speed, Angles* step);      /* 7F0976E4  always 0 */
void JeepRollWheels(Angles* wheels, s32 speed, Angles* rotation, Angles* before);       /* 7F09772C */
s32 JeepOnRoad(Control* control, Angles* rotation, Angles* step, Angles* before);       /* 7F0977F8  its height and slope; the height */

/* Their people */
void* NewJeepDriver(Control* jeep, Matrix* matrix, s32 isOtacon);               /* 7F09701C  Game/JeepDriver.c */
void* NewJeepLiquid(Control* jeep, Matrix* matrix, s32* flags);                 /* 7F099068  Game/JeepLiquid.c */

/* From 7F099108 on: Liquid's jeep, what Liquid decides, Snake in the jeep. */
void fn_7F09B1B4(Vec4* at, s16 yaw, s16 up);            /* splinters (a guess); -1: in any direction */
s32 fn_7F09A598(void);                                  /* what Liquid's jeep does, 0 to 3 */
void* NewLiquidJeep(s32 name, s32 map);                 /* 7F09A244  Game/JeepOfLiquid.c */
Vec4* fn_7F09B9D8(void);                                /* gJeepChase.x38_ */
struct JeepLiquid;
void fn_7F09C088(struct JeepLiquid* self);              /* decides mOrders */
void* fn_7F09C990(Control* jeep, Matrix* matrix);       /* Snake in the jeep (an actor) */

extern u8 gVibrateBoards[];          /* 7F475B14  Game/JeepOfLiquid.c: a jeep breaks through something */

#endif
