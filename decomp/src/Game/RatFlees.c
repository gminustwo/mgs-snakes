#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/Object.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Blood.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/DizzyStars.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/HeadMarks.h"
#include "Game/HeadSign.h"
#include "Game/Rat.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"

/* A rat that sits at a point of its patrol until Snake comes near, and then runs to the next one. At the last one it is gone. */

enum {                              /* mState */
    kRatRuns = 1,
    kRatArrives,
    kRatSits,
    kRatStartles,
    kRatStunned = 6,
    kRatStunned2 = 8
};

typedef struct RatFlees {
    ActorListEnd mActor;            /* 0x000 */
    Body mBody;                     /* 0x020 */
    u8 x4c_[4];
    Control mControl;               /* 0x050 */
    u8 x130_[0xB0];
    Target mTarget;                 /* 0x1E0 */
    void* mMark;                    /* 0x2A0  while it is stunned */
    void* mSign;                    /* 0x2A4  when it notices Snake */
    Lighting mLight;                /* 0x2A8 */
    Matrix mMarkMatrix;             /* 0x328 */
    Vec4 mPlace;                    /* 0x368 */
    Vec4 mPoints[kRatMostPoints];   /* 0x378 */
    Vec4 mVelocity;                 /* 0x878 */
    Angles mAngles;                 /* 0x888 */
    s32 mState;                     /* 0x890  kRat... */
    s32 mStateBefore;               /* 0x894  it was stunned */
    s32 mTime;                      /* 0x898 */
    s32 mPointCount;                /* 0x89C */
    s32 mCommands[kRatMostPoints];  /* 0x8A0  1: it doesn't stop there */
    s32 mPoint;                     /* 0x9E0 */
    s32 mNext;                      /* 0x9E4 */
    s32 mFrames;                    /* 0x9E8  to the next point */
    s32 mStunFrames;                /* 0x9EC  left */
    u8 x9f0_[0x10];
} RatFlees;
CHECK_SIZEOF(RatFlees, 0xA00);
CHECK_OFFSETOF(RatFlees, mPoints, 0x378);

#define LOOK(self, way)                                     \
    (self)->mAngles.y = YawOf((way).x, (way).z) & 0xFFF;    \
    (self)->mAngles.x = 0;                                  \
    (self)->mAngles.z = 0

static void RatFleesArrive(RatFlees* self) {
    Vec4 way;

    if (self->mTime == 0) {
        self->mTime++;
        self->mVelocity.x = self->mPoints[self->mNext].x - self->mPoints[self->mPoint].x;
        self->mVelocity.y = self->mPoints[self->mNext].y - self->mPoints[self->mPoint].y;
        self->mVelocity.z = self->mPoints[self->mNext].z - self->mPoints[self->mPoint].z;
        do {
            self->mPoint = self->mNext;
            self->mNext++;
            if (self->mNext >= self->mPointCount) {
                ActorEnd(self);
            }
        } while (self->mCommands[self->mPoint] == 1);
        self->mPlace.x = self->mPoints[self->mPoint].x;
        self->mPlace.y = self->mPoints[self->mPoint].y;
        self->mPlace.z = self->mPoints[self->mPoint].z;
        fn_7F042C94(&self->mBody, 0, kRatMotionSits, 0, 0, 6);
    } else if (self->mTime == 1) {
        VecSubtract(&self->mPoints[self->mNext], &self->mPoints[self->mPoint], &way);
        LOOK(self, way);
        self->mState = kRatSits;
    }
}

static void RatFleesRun(RatFlees* self) {
    f32 length;

    if (self->mTime == -1) {
        self->mTime++;
        self->mVelocity.x = self->mPoints[self->mNext].x - self->mPlace.x;
        self->mVelocity.y = self->mPoints[self->mNext].y - self->mPlace.y;
        self->mVelocity.z = self->mPoints[self->mNext].z - self->mPlace.z;
        length = VecLength(&self->mVelocity);
        VecNormalize(&self->mVelocity, &self->mVelocity);
        PSVEC4Scale(&self->mVelocity, &self->mVelocity, 50.0f);
        self->mFrames = length / VecLength(&self->mVelocity);
        fn_7F042C94(&self->mBody, 0, kRatMotionRuns, 0, 0, 6);
    } else {
        self->mTime++;
        if (self->mTime % 10 == 0) {
            SoundPlayAt(kRatSoundSteps, &self->mPlace, 0);
        }
        if (self->mTime >= self->mFrames) {
            self->mTime = 0;
            self->mState = kRatArrives;
        } else {
            self->mPlace.x += self->mVelocity.x;
            self->mPlace.y += self->mVelocity.y;
            self->mPlace.z += self->mVelocity.z;
        }
    }
}

static void RatFleesStartle(RatFlees* self) {
    Vec4 way;

    self->mTime--;
    if (self->mTime < 0) {
        self->mTime = -1;
        self->mState = kRatRuns;
        VecSubtract(&self->mPoints[self->mNext], &self->mPoints[self->mPoint], &way);
        LOOK(self, way);
    }
}

static void RatFleesSit(RatFlees* self) {
    Vec4 way;

    if (2000.0f > VecDistance(&self->mPlace, &gSnakePosition)) {
        SoundPlayAt(kRatSoundStarts, &self->mPlace, 0);
        self->mSign = NewHeadSignLow(&self->mMarkMatrix, 4);
        self->mTime = 10;
        self->mState = kRatStartles;
        VecSubtract(&gSnakePosition, &self->mPoints[self->mPoint], &way);
        LOOK(self, way);
    }
    self->mTime--;
    if (self->mTime < 0) {
        SoundPlayAt(kRatSoundSqueaks, &self->mPlace, 0);
        self->mTime = RandomUnsigned(512) + 256;
    }
}

static void RatFleesLie(RatFlees* self) {
    Vec4 way;

    self->mStunFrames--;
    if (self->mStunFrames < 0) {
        ActorEnd(self->mMark);
        self->mMark = NULL;
        self->mState = self->mStateBefore;
        switch (self->mState) {
        case kRatArrives:
        case kRatSits:
        case kRatStartles:
        case kRatStunned:
        case kRatStunned2:
            fn_7F042C94(&self->mBody, 0, kRatMotionSits, 0, 0, 6);
            break;
        case kRatRuns:
            fn_7F042C94(&self->mBody, 0, kRatMotionRuns, 0, 0, 6);
            break;
        }
    } else if (1000.0f > VecDistance(&self->mPlace, &gSnakePosition)) {
        ActorEnd(self->mMark);
        self->mMark = NULL;
        self->mSign = NewHeadSignLow(&self->mMarkMatrix, 4);
        self->mTime = 5;
        self->mState = kRatStartles;
        VecSubtract(&gSnakePosition, &self->mPlace, &way);
        LOOK(self, way);
        fn_7F042C94(&self->mBody, 0, kRatMotionRuns, 0, 0, 6);
    }
}

static void RatFleesAct(RatFlees* self) {
    switch (self->mState) {
    case kRatSits:
        RatFleesSit(self);
        break;
    case kRatStartles:
        RatFleesStartle(self);
        break;
    case kRatRuns:
        RatFleesRun(self);
        break;
    case kRatArrives:
        RatFleesArrive(self);
        break;
    case kRatStunned:
    case kRatStunned2:
        RatFleesLie(self);
        break;
    }
}

static void RatFleesUpdate(RatFlees* self) {
    Vec4 at;
    Angles down = {0, 0, 0x800, 0};
    s32 i;

    if (self->mTarget.mHit & 1) {
        self->mTarget.mHit = 0;
        if (self->mTarget.mKind & kRatStuns) {
            fn_7F042C94(&self->mBody, 0, kRatMotionSits, 0, 0, 6);
            if (self->mMark == NULL) {
                self->mStateBefore = self->mState;
                self->mState = kRatStunned;
                PSMTX44Copy(&self->mBody.mObject->mMatrix, &self->mMarkMatrix);
                self->mMarkMatrix.mRow[3].y -= kRatHalf;
                self->mMark = NewSleepMarks(&self->mMarkMatrix, &self->mControl.mMapBit);
            }
            fn_7F042C94(&self->mBody, 0, kRatMotionSits, 0, 0, 6);
            self->mStunFrames = 1000;
        } else if (self->mTarget.mKind & kRatStuns2) {
            if (self->mMark == NULL) {
                self->mStateBefore = self->mState;
                self->mState = kRatStunned2;
                PSMTX44Copy(&self->mBody.mObject->mMatrix, &self->mMarkMatrix);
                self->mMarkMatrix.mRow[3].y -= kRatHalf;
                self->mMark = NewDizzyStars(&self->mMarkMatrix, &self->mControl.mMapBit);
            }
            fn_7F042C94(&self->mBody, 0, kRatMotionSits, 0, 0, 6);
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
            if (self->mMark != NULL) {
                ActorEnd(self->mMark);
            }
            ActorEnd(self);
        }
        self->mTarget.mKind = 0;
    }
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
    if (gState->mItem == 12 || gState->mItem == 13) {
        LightsAt(&self->mPlace, &self->mLight, &self->mBody.mObject->mLights);
    }
    PSMTX44Copy(&self->mBody.mObject->mMatrix, &self->mMarkMatrix);
    self->mMarkMatrix.mRow[3].y -= kRatHalf;
    RatFleesAct(self);
}

static void RatFleesEnd(RatFlees* self) {
    if (&self->mBody != NULL) {
        fn_7F042AAC(&self->mBody);
    }
    fn_7F023E10(&self->mControl);
    TargetEnd(&self->mTarget);
}

static s32 RatFleesInit(RatFlees* self, s32 name, s32 where) {
    Vec4 way;
    Patrol* patrol;
    PatrolPoint* point;
    s32 i;

    patrol = &gMaps->mWays->mPatrols[ScriptFind('r') != NULL ? ScriptNextNumber() : 0];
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
        point++;
    }
    self->mState = kRatSits;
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
    {
        Vec4 size = {40.0f, 60.0f, 120.0f, 0.0f};
        Vec4 offset = {0.0f, -20.0f, 70.0f, 0.0f};

        TargetInit(&self->mTarget, 0x2004011, self->mControl.mMap, 2, &size, &offset);
        TargetAdd(&self->mTarget);
    }
    return 0;
}

void* NewRatFlees(s32 name, s32 where) {
    RatFlees* self = ActorNew(6, 0x2000, sizeof(RatFlees), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RatFleesUpdate, (ActorFunc)RatFleesEnd);
        if (RatFleesInit(self, name, where) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
