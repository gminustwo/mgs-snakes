#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/Object.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Blood.h"
#include "Game/Body.h"
#include "Game/Camera.h"
#include "Game/Control.h"
#include "Game/DizzyStars.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/HeadMarks.h"
#include "Game/HeadSign.h"
#include "Game/HudFlags.h"
#include "Game/MerylAlly.h"
#include "Game/Pickup.h"
#include "Game/Radar.h"
#include "Game/Rat.h"
#include "Game/SceneActors.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/StatusSet.h"
#include "Game/TankCamera.h"
#include "Game/Target.h"

/* The rats among which one has the card key. When that one is killed the camera shows what falls out of it. Before Snake is near they run
   along their patrol, after that they hide in one of two holes. */

enum { kItemMineDetector = 9, kItemKey = 42 };      /* guesses: with the first the radar shows the thief */

enum {                              /* mState */
    kRatRuns = 1,
    kRatTurns,
    kRatSits,
    kRatStartles,
    kRatFlees,
    kRatStunned,
    kRatDead,                       /* nothing sets it */
    kRatStunned2
};

enum {                              /* mCommands: what a point is */
    kPointPlain,
    kPointWayEnds,                  /* it goes on from the next point */
    kPointHole,                     /* where it runs to when it sees Snake */
    kPoint3,
    kPointDrops                     /* what it has may lie here, if it died where nobody gets at it (a guess) */
};

typedef struct RatThief {
    ActorListEnd mActor;            /* 0x000 */
    Camera* mCamera;                /* 0x020 */
    Body mBody;                     /* 0x024 */
    Control mControl;               /* 0x050 */
    u8 x130_[0xB0];
    Target mTarget;                 /* 0x1E0 */
    RadarMark mRadar;               /* 0x2A0 */
    Lighting mLight;                /* 0x2C4 */
    Matrix mMarkMatrix;             /* 0x344 */
    Matrix mBitsMatrix;             /* 0x384 */
    Vec4 mPlace;                    /* 0x3C4 */
    Vec4 mPoints[kRatMostPoints];   /* 0x3D4 */
    Vec4 mVelocity;                 /* 0x8D4 */
    Vec4 mDropPlace;                /* 0x8E4 */
    Angles mAngles;                 /* 0x8F4 */
    struct Pickup* mPickup;         /* 0x8FC */
    void* mMark;                    /* 0x900  while it is stunned */
    void* mBits[4];                 /* 0x904  what flies about when it is killed */
    s32 mMap;                       /* 0x914  for what it drops */
    s32 mState;                     /* 0x918  kRat... */
    s32 mStateBefore;               /* 0x91C  it was stunned */
    s32 mTime;                      /* 0x920 */
    s32 mPointCount;                /* 0x924 */
    s32 mCommands[kRatMostPoints];  /* 0x928  kPoint... */
    s32 mHiding[kRatMostPoints];    /* 0xA68  0: here a rat that flees is calm again; 2: its way ends there, like kPointWayEnds */
    s32 mHoles[2];                  /* 0xBA8  numbers of points */
    s32 mDrops[2];                  /* 0xBB0 */
    s32 mPoint;                     /* 0xBB8 */
    s32 mNext;                      /* 0xBBC */
    s32 mIsThief;                   /* 0xBC0 */
    s32 mFunction;                  /* 0xBC4  the script's, told where the key lies */
    s32 mFrames;                    /* 0xBC8  how long this lasts */
    s32 mStunFrames;                /* 0xBCC  left */
    s32 mTurnYaw;                   /* 0xBD0  each frame */
    s32 mSceneFrames;               /* 0xBD4  left while the camera shows the key; the rat is dead */
    s32 mDrop;                      /* 0xBD8 */
    s32 mItem;                      /* 0xBDC  what Snake held before that */
    s32 mWeapon;                    /* 0xBE0 */
    u8 xbe4_[0xC];
} RatThief;
CHECK_SIZEOF(RatThief, 0xBF0);
CHECK_OFFSETOF(RatThief, mPoints, 0x3D4);
CHECK_OFFSETOF(RatThief, mCommands, 0x928);

#define LOOK(self, way)                                     \
    (self)->mAngles.y = YawOf((way).x, (way).z) & 0xFFF;    \
    (self)->mAngles.x = 0;                                  \
    (self)->mAngles.z = 0

static void RatThiefShowKey(RatThief* self, s32 frames) {
    if (self->mSceneFrames == 0) {
        self->mSceneFrames = frames;
    } else {
        return;
    }
    self->mItem = gState->mItem;
    self->mWeapon = gState->mWeapon;
    gState->mItem = 0;
    gState->mWeapon = 0;
    fn_7F02D178(0);
    if (self->mPoint < 22) {        /* in which part of the place it is */
        self->mCamera->mEye.x = 8519.0f;
        self->mCamera->mEye.y = -10325.0f;
        self->mCamera->mEye.z = 13280.0f;
        self->mCamera->mEye.w = 1.0f;
    } else {
        self->mCamera->mEye.x = -5621.0f;
        self->mCamera->mEye.y = -7040.0f;
        self->mCamera->mEye.z = -8932.0f;
        self->mCamera->mEye.w = 1.0f;
    }
    self->mCamera->mTarget = self->mDropPlace;
    self->mCamera->mIsOn = 1;
    ViewChange(self->mCamera->mView);
    GameStatusSet(0x20000040);
    HudFlagsSet(0x3F);
}

static void RatThiefTell(RatThief* self, s32 function) {
    Vec4 at;
    s32 values[4];
    ScriptArgs args;

    fn_7F1C34D8(self->mPickup, &at);
    values[0] = at.x;
    values[1] = at.y;
    values[2] = at.z;
    values[3] = 0;
    args.mCount = 4;
    args.mValues = values;
    if (self->mFunction > 0) {
        ScriptCall(function, &args);
    }
}

static void RatThiefTurn(RatThief* self) {
    s32 yaw, way;

    if (self->mTime == -1) {
        self->mTime++;
        do {
            self->mPoint = self->mNext;
            self->mNext++;
            if (self->mNext >= self->mPointCount) {
                self->mNext = 0;
            }
        } while (self->mCommands[self->mPoint] == kPointWayEnds);
        self->mPlace.x = self->mPoints[self->mPoint].x;
        self->mPlace.y = self->mPoints[self->mPoint].y;
        self->mPlace.z = self->mPoints[self->mPoint].z;
        VecSubtract(&self->mPoints[self->mNext], &self->mPoints[self->mPoint], &self->mVelocity);
        yaw = YawOf(self->mVelocity.x, self->mVelocity.z) & 0xFFF;
        self->mFrames = RandomUnsigned(16) + 10;
        way = (yaw - self->mAngles.y) & 0xFFF;
        if (way > 0x800) {
            way -= 0x1000;
        }
        self->mTurnYaw = (s16)way / self->mFrames;
        fn_7F042C94(&self->mBody, 0, kRatMotionSits, 0, 0, 6);
    } else {
        self->mTime++;
        if (self->mTime >= self->mFrames) {
            LOOK(self, self->mVelocity);
            self->mTime = 0;
            self->mState = kRatSits;
            self->mFrames = RandomUnsigned(16) + 15;
        } else {
            self->mAngles.y += self->mTurnYaw;
        }
    }
}

static void RatThiefRun(RatThief* self) {
    f32 length;

    if (self->mTime == -1) {
        self->mTime++;
        self->mVelocity.x = self->mPoints[self->mNext].x - self->mPoints[self->mPoint].x;
        self->mVelocity.y = self->mPoints[self->mNext].y - self->mPoints[self->mPoint].y;
        self->mVelocity.z = self->mPoints[self->mNext].z - self->mPoints[self->mPoint].z;
        length = VecLength(&self->mVelocity);
        VecNormalize(&self->mVelocity, &self->mVelocity);
        PSVEC4Scale(&self->mVelocity, &self->mVelocity, 25.0f);
        self->mFrames = length / VecLength(&self->mVelocity);
        fn_7F042C94(&self->mBody, 0, kRatMotionRuns, 0, 0, 6);
    } else {
        self->mTime++;
        if (self->mTime % 4 == 0) {
            SoundPlayAt(kRatSoundSteps, &self->mPlace, 0);
        }
        if (self->mTime >= self->mFrames) {
            self->mTime = -1;
            self->mState = kRatTurns;
        } else {
            self->mPlace.x += self->mVelocity.x;
            self->mPlace.y += self->mVelocity.y;
            self->mPlace.z += self->mVelocity.z;
        }
    }
}

/* First to the nearer hole, then on from there. */
static void RatThiefStartle(RatThief* self) {
    Vec4 way;
    s32 runs = 0;
    f32 length;

    self->mTime--;
    if (self->mTime == 0) {
        runs = 1;
        SoundPlayAt(kRatSoundStarts, &self->mPlace, 0);
        NewHeadSignLow(&self->mMarkMatrix, 4);
        length = VecDistance(&self->mPlace, &self->mPoints[self->mHoles[0]]);
        if (length < VecDistance(&self->mPlace, &self->mPoints[self->mHoles[1]])) {
            self->mNext = self->mHoles[0];
        } else {
            self->mNext = self->mHoles[1];
        }
        self->mPoint = self->mNext;
        VecSubtract(&self->mPoints[self->mNext], &self->mPlace, &way);
        LOOK(self, way);
        self->mVelocity.x = self->mPoints[self->mNext].x - self->mPlace.x;
        self->mVelocity.y = self->mPoints[self->mNext].y - self->mPlace.y;
        self->mVelocity.z = self->mPoints[self->mNext].z - self->mPlace.z;
    } else if (self->mTime == -1) {
        runs = 1;
        do {
            self->mPoint = self->mNext;
            self->mNext++;
            if (self->mNext >= self->mPointCount) {
                self->mNext = 0;
            }
        } while (self->mHiding[self->mPoint] == 2);
        self->mPlace.x = self->mPoints[self->mPoint].x;
        self->mPlace.y = self->mPoints[self->mPoint].y;
        self->mPlace.z = self->mPoints[self->mPoint].z;
        VecSubtract(&self->mPoints[self->mNext], &self->mPoints[self->mPoint], &self->mVelocity);
        LOOK(self, self->mVelocity);
    }
    if (runs) {
        self->mTime = 0;
        self->mState = kRatFlees;
        length = VecLength(&self->mVelocity);
        VecNormalize(&self->mVelocity, &self->mVelocity);
        PSVEC4Scale(&self->mVelocity, &self->mVelocity, 50.0f);
        self->mFrames = length / VecLength(&self->mVelocity);
        fn_7F042C94(&self->mBody, 0, kRatMotionRuns, 0, 0, 6);
    }
}

static void RatThiefFlee(RatThief* self) {
    self->mTime++;
    if (self->mTime >= self->mFrames) {
        if (self->mHiding[self->mNext] == 0) {
            self->mTime = -1;
            self->mState = kRatTurns;
        } else {
            self->mTime = 0;
            self->mState = kRatStartles;
        }
    } else {
        if (self->mTime % 4 == 0) {
            SoundPlayAt(kRatSoundSteps, &self->mPlace, 0);
        }
        self->mPlace.x += self->mVelocity.x;
        self->mPlace.y += self->mVelocity.y;
        self->mPlace.z += self->mVelocity.z;
    }
}

static void RatThiefSit(RatThief* self) {
    self->mTime++;
    if (self->mTime > self->mFrames) {
        self->mTime = -1;
        self->mState = kRatRuns;
        SoundPlayAt(kRatSoundSqueaks, &self->mPlace, 0);
    }
}

static void RatThiefWatch(RatThief* self) {
    Vec4 way;

    if (5000.0f > VecDistance(&self->mPlace, &gSnakePosition)) {
        SoundPlayAt(kRatSoundStarts, &self->mPlace, 0);
        NewHeadSignLow(&self->mMarkMatrix, 4);
        self->mTime = 10;
        self->mState = kRatStartles;
        VecSubtract(&gSnakePosition, &self->mPoints[self->mPoint], &way);
        LOOK(self, way);
    }
}

/* It wakes when Snake makes a noise beside it. */
static void RatThiefSleep(RatThief* self) {
    self->mStunFrames--;
    if (self->mStunFrames < 0) {
        ActorEnd(self->mMark);
        self->mMark = NULL;
        self->mState = self->mStateBefore;
        fn_7F042C94(&self->mBody, 0, kRatMotionRuns, 0, 0, 6);
    }
    if (1000.0f > VecDistance(&self->mPlace, &gSnakePosition) && lbl_80556E14 > 0) {
        self->mStunFrames = 0;
    }
}

static void RatThiefLie(RatThief* self) {
    self->mStunFrames--;
    if (self->mStunFrames < 0) {
        ActorEnd(self->mMark);
        self->mMark = NULL;
        self->mState = self->mStateBefore;
        fn_7F042C94(&self->mBody, 0, kRatMotionRuns, 0, 0, 6);
    }
}

static void RatThiefAct(RatThief* self) {
    if (!(self->mState == kRatStartles || self->mState == kRatStunned2 || self->mState == kRatFlees || self->mState == kRatStunned)) {
        if (self->mCommands[self->mPoint] == kPointPlain || self->mCommands[self->mPoint] == kPointHole) {
            RatThiefWatch(self);
        }
    }
    switch (self->mState) {
    case kRatSits:
        RatThiefSit(self);
        break;
    case kRatStartles:
        RatThiefStartle(self);
        break;
    case kRatRuns:
        RatThiefRun(self);
        break;
    case kRatFlees:
        RatThiefFlee(self);
        break;
    case kRatTurns:
        RatThiefTurn(self);
        break;
    case kRatStunned:
        RatThiefSleep(self);
        break;
    case kRatStunned2:
        RatThiefLie(self);
        break;
    }
}


static void RatThiefUpdate(RatThief* self) {
    s32 words[9];
    Vec4 at;
    Angles down = {0, 0, 0x800, 0};
    f32 length;
    s32 i;

    if ((self->mTarget.mHit & 1) && self->mState != kRatDead) {
        if (self->mSceneFrames > 0) {
            self->mSceneFrames--;
            if (self->mIsThief) {
                fn_7F1C34D8(self->mPickup, &self->mCamera->mTarget);
            }
            if (self->mSceneFrames == 0) {
                self->mTarget.mHit = 0;
                if (self->mIsThief) {
                    PadOnAfterPause(0);
                    GameStatusClear(0x30000000);
                    HudFlagsClear(0x3F);
                    SnakeStatusClear(0x1000000000000LL, 0);
                    SituationFlagsClear(0x8000);
                    gState->mWeapon = self->mWeapon;
                    gState->mItem = self->mItem;
                    fn_7F02D178(1);
                    self->mCamera->mIsOn = 0;
                    fn_7F0259FC(self->mCamera);
                    fn_7F1C3504(self->mPickup, 6);
                    RatThiefTell(self, self->mFunction);
                }
                ActorEnd(self);
            }
        } else {
            if (self->mTarget.mKind & kRatStuns) {
                self->mTarget.mHit = 0;
                if (self->mMark == NULL) {
                    self->mStateBefore = self->mState;
                    self->mState = kRatStunned;
                    PSMTX44Copy(&self->mBody.mObject->mMatrix, &self->mMarkMatrix);
                    self->mMarkMatrix.mRow[3].y -= kRatHalf;
                    self->mMark = NewSleepMarks(&self->mMarkMatrix, &self->mControl.mMapBit);
                    fn_7F042C94(&self->mBody, 0, kRatMotionSits, 0, 0, 6);
                }
                self->mStunFrames = 1000;
            } else if (self->mTarget.mKind & kRatStuns2) {
                self->mTarget.mHit = 0;
                if (self->mMark == NULL) {
                    self->mStateBefore = self->mState;
                    self->mState = kRatStunned2;
                    PSMTX44Copy(&self->mBody.mObject->mMatrix, &self->mMarkMatrix);
                    self->mMarkMatrix.mRow[3].y -= kRatHalf;
                    self->mMark = NewDizzyStars(&self->mMarkMatrix, &self->mControl.mMapBit);
                    fn_7F042C94(&self->mBody, 0, kRatMotionSits, 0, 0, 6);
                }
                self->mStunFrames = 500;
            } else if (self->mTarget.mKind & 0xFFFFFFFF) {
                SoundPlayAt(kRatSoundDies, &self->mPlace, 0);
                at.x = self->mPlace.x;
                at.y = self->mPlace.y + self->mBody.mHeight;
                at.z = self->mPlace.z;
                fn_7F1E8728(&at, &down, 0);
                for (i = 0; i < 4; i++) {
                    fn_7F1D2694(&self->mPlace);
                }
                words[0] = 0;
                words[1] = 1;
                words[2] = 300;
                words[3] = 100;
                words[4] = 200;
                words[5] = 10;
                words[6] = 20;
                words[7] = 32;
                words[8] = 200;
                self->mBitsMatrix.mRow[3] = at;
                ScatterStart(self->mBits[0], 0, words, &self->mBitsMatrix);
                ScatterStart(self->mBits[1], 0, words, &self->mBitsMatrix);
                ScatterStart(self->mBits[2], 0, words, &self->mBitsMatrix);
                ScatterStart(self->mBits[3], 0, words, &self->mBitsMatrix);
                if (self->mMark != NULL) {
                    ActorEnd(self->mMark);
                }
                if (self->mIsThief) {
                    if (self->mCommands[self->mPoint] == kPointHole || self->mCommands[self->mPoint] == kPoint3 ||
                        self->mCommands[self->mPoint] == kPointWayEnds) {
                        length = VecDistance(&self->mPlace, &self->mPoints[self->mDrops[0]]);
                        if (length < VecDistance(&self->mPlace, &self->mPoints[self->mDrops[1]])) {
                            self->mDrop = self->mDrops[0];
                        } else {
                            self->mDrop = self->mDrops[1];
                        }
                        self->mDropPlace = *(Vec4*)&self->mPoints[self->mDrop];     /* the cast matters to the compiler */
                    } else {
                        self->mDropPlace = self->mPlace;
                    }
                    self->mPickup = fn_7F1C62E0(0, self->mMap, 0, 0x8C222, 0x128F29, 0x229E53, &self->mDropPlace, 0, 300.0f, kItemKey, 1, 2,
                                                NULL, 0xEF9DD1);
                    fn_7F1C34FC(self->mPickup, 0);
                    RatThiefShowKey(self, 250);
                    PadOffInPause(0);
                    GameStatusSet(0x20000000);
                    fn_7F07AA5C(0x1000000000000LL, 0);
                    SituationFlagsSet(0x8000);
                } else {
                    self->mSceneFrames = 1;
                }
                self->mBody.mObject->mFlags |= 0x3000;
                fn_7F03C1CC(&self->mRadar, 0);
            }
            self->mTarget.mKind = 0;
        }
    } else {
        self->mBody.mObject->mFlags &= ~0x3000;
        if (self->mState != kRatStunned && self->mState != kRatStunned2) {
            fn_7F04291C(&self->mBody);
            fn_7F023170(&self->mControl);
            at.x = self->mPlace.x;
            at.y = self->mPlace.y + self->mBody.mHeight;
            at.z = self->mPlace.z;
            TransformMake(&at, &self->mAngles);
            fn_7F0429C4(&self->mBody);
            TargetSetMatrix(&self->mTarget, &self->mBody.mObject->mMatrix, gCurrentMap);
        } else {
            at.x = self->mPlace.x;
            at.y = self->mPlace.y + self->mBody.mHeight;
            at.z = self->mPlace.z;
        }
        self->mControl.mPosition.x = self->mBody.mObject->mMatrix.mRow[3].x;
        self->mControl.mPosition.y = self->mBody.mObject->mMatrix.mRow[3].y;
        self->mControl.mPosition.z = self->mBody.mObject->mMatrix.mRow[3].z;
        if (self->mIsThief && gState->mItem == kItemMineDetector) {
            fn_7F03C1BC(&self->mRadar, 1);
        } else {
            fn_7F03C1CC(&self->mRadar, 1);
        }
        if (gState->mItem == 12 || gState->mItem == 13) {
            LightsAt(&self->mPlace, &self->mLight, &self->mBody.mObject->mLights);
        }
        PSMTX44Copy(&self->mBody.mObject->mMatrix, &self->mMarkMatrix);
        self->mMarkMatrix.mRow[3].y -= kRatHalf;
        PSMTX44Copy(&self->mBody.mObject->mMatrix, &self->mBitsMatrix);
        self->mBitsMatrix.mRow[3].y = self->mBody.mHeight;
        RatThiefAct(self);
    }
}

static void RatThiefEnd(RatThief* self) {
    if (&self->mBody != NULL) {
        fn_7F042AAC(&self->mBody);
    }
    fn_7F023E10(&self->mControl);
    TargetEnd(&self->mTarget);
    RadarRemove(&self->mRadar);
}

static s32 RatThiefInit(RatThief* self, s32 name, s32 map, s32 route, s32 isThief, s32 function) {
    Vec4 way;
    Patrol* patrol;
    PatrolPoint* point;
    s32 i;
    s32 holes, drops;

    holes = 0;
    drops = 0;
    self->mMap = map;
    self->mIsThief = isThief;
    self->mFunction = function;
    patrol = &gMaps->mWays->mPatrols[route];
    self->mPointCount = patrol->mCount;
    if (self->mPointCount <= 0) {
        return -1;
    }
    if (self->mPointCount >= kRatMostPoints) {
        return -1;
    }
    point = patrol->mPoints;
    for (i = 0; i < self->mPointCount; i++) {
        self->mPoints[i].x = point->x;
        self->mPoints[i].y = point->y;
        self->mPoints[i].z = point->z;
        self->mCommands[i] = point->mCommand;
        self->mHiding[i] = point->x1a_;
        if (point->mCommand == kPointHole) {
            self->mHoles[holes++] = i;
        }
        if (point->mCommand == kPointDrops) {
            self->mDrops[drops++] = i;
        }
        point++;
    }
    self->mState = kRatRuns;
    self->mTime = 0;
    self->mPoint = 0;
    self->mNext = 1;
    self->mPlace.x = self->mPoints[self->mPoint].x;
    self->mPlace.y = self->mPoints[self->mPoint].y;
    self->mPlace.z = self->mPoints[self->mPoint].z;
    VecSubtract(&self->mPoints[self->mNext], &self->mPoints[self->mPoint], &way);
    LOOK(self, way);
    fn_7F04272C(&self->mBody, kRatModel, 0x1000122);
    fn_7F042C2C(&self->mBody, 0, kRatName, 0);
    fn_7F042C94(&self->mBody, 0, kRatMotionSits, 0, 0, 6);
    fn_7F042B20(&self->mBody, &self->mLight);
    fn_7F022FB4(&self->mControl, name, 0, 2);
    fn_7F023EA8(&self->mControl);
    RadarAdd(&self->mRadar, &self->mControl.mPosition, 1, self->mControl.mMapBit);
    fn_7F03C1DC(&self->mRadar, 500.0f, -2000.0f);
    {
        Vec4 size = {40.0f, 60.0f, 120.0f, 0.0f};
        Vec4 offset = {0.0f, -20.0f, 70.0f, 0.0f};

        TargetInit(&self->mTarget, 0x2004011, self->mControl.mMap, 2, &size, &offset);
        TargetAdd(&self->mTarget);
        TargetSetName(&self->mTarget, 0xD92D1B);
    }
    self->mCamera = CameraNew(0x4D8DF3, 0, 0, 0);
    CameraSetKind(self->mCamera, 1, 0x402);
    CameraSetDistance(self->mCamera, 1000);
    CameraSetZoom(self->mCamera, 2.0f);
    CameraSetBlend(self->mCamera, 0, 0, 0, 0);
    self->mCamera->mIsOn = 0;
    self->mCamera->mFramesIn = 0xFFFF;
    self->mBits[0] = NewScatter(&self->mBitsMatrix, 1, 10.0f, 10.0f, 10.0f, 0.5f, 0.5f, -0.05f, 0xC28046);
    self->mBits[1] = NewScatter(&self->mBitsMatrix, 1, 10.0f, 10.0f, 10.0f, 0.5f, 0.5f, -0.05f, 0xC28047);
    self->mBits[2] = NewScatter(&self->mBitsMatrix, 1, 10.0f, 10.0f, 10.0f, 0.5f, 0.5f, -0.05f, 0xC28048);
    self->mBits[3] = NewScatter(&self->mBitsMatrix, 1, 10.0f, 10.0f, 10.0f, 0.5f, 0.5f, -0.05f, 0xC28049);
    return 0;
}

void* NewRatThief(s32 name, s32 map, s32 route, s32 isThief, s32 function) {
    RatThief* self = ActorNew(6, 0x2000, sizeof(RatThief), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RatThiefUpdate, (ActorFunc)RatThiefEnd);
        if (RatThiefInit(self, name, map, route, isThief, function) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
