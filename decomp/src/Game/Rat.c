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
#include "Game/Effects.h"
#include "Game/DizzyStars.h"
#include "Game/Ground.h"
#include "Game/HeadMarks.h"
#include "Game/Rat.h"
#include "Game/SceneActors.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"

/* A rat that runs round along a patrol, from point to point, with a rest at each. */

enum {                              /* mState */
    kRatTurns,
    kRatRuns,
    kRatArrives,
    kRatRests,
    kRatStunned = 6,
    kRatDead,
    kRatStunned2
};

typedef struct Rat {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    s32 mName;                      /* 0x020 */
    s32 mWhere;                     /* 0x024 */
    Body mBody;                     /* 0x028 */
    u8 x54_[0xC];
    Control mControl;               /* 0x060 */
    u8 x140_[0xB0];
    Target mTarget;                 /* 0x1F0 */
    void* mMark;                    /* 0x2B0  while it is stunned */
    void* mBits[4];                 /* 0x2B4  what flies about when it is killed */
    s32 mIsReady;                   /* 0x2C4 */
    s32 mState;                     /* 0x2C8  kRat... */
    s32 mStep;                      /* 0x2CC  in that state */
    s32 mStateBefore;               /* 0x2D0  it was stunned */
    s32 mStepBefore;                /* 0x2D4 */
    s32 mTime;                      /* 0x2D8 */
    u8 x2dc_[4];
    s32 mPoint;                     /* 0x2E0 */
    s32 mNext;                      /* 0x2E4 */
    s32 mPatrol;                    /* 0x2E8 */
    s32 mPointCount;                /* 0x2EC */
    s32 mFrames;                    /* 0x2F0  how long this lasts */
    s32 mStunFrames;                /* 0x2F4  left */
    s32 mTurnFrames;                /* 0x2F8 */
    s32 mTurnYaw;                   /* 0x2FC  each frame */
    s32 mTurnPitch;                 /* 0x300 */
    s32 mSpeed;                     /* 0x304 */
    s32 mRest;                      /* 0x308 */
    u8 x30c_[4];
    s32 mCommands[kRatMostPoints];  /* 0x310  1: the way ends there; it goes on from the next point */
    s32 mLives;                     /* 0x450  it comes back so often; below 0: always */
    s32 mFunction;                  /* 0x454  the script's, when it is killed; -1: none */
    Vec4 mPlace;                    /* 0x458 */
    Vec4 mVelocity;                 /* 0x468 */
    Ints4 mPoints[kRatMostPoints];  /* 0x478 */
    Ints4 mFrom;                    /* 0x978 */
    Ints4 mTo;                      /* 0x988 */
    Angles mAngles;                 /* 0x998 */
    Angles mAnglesTo;               /* 0x9A0 */
    Lighting mLight;                /* 0x9A8 */
    Matrix mMarkMatrix;             /* 0xA28 */
    Matrix mBitsMatrix;             /* 0xA68 */
    u8 xaa8_[8];
} Rat;
CHECK_SIZEOF(Rat, 0xAB0);
CHECK_OFFSETOF(Rat, mPoints, 0x478);
CHECK_OFFSETOF(Rat, mAngles, 0x998);

static void RatStart(Rat* self) {
    Ints4 way;

    self->mState = kRatTurns;
    self->mStep = 0;
    self->mTime = 0;
    self->mPoint = 0;
    self->mNext = 1;
    self->mFrom.x = self->mPoints[self->mPoint].x;
    self->mFrom.y = self->mPoints[self->mPoint].y;
    self->mFrom.z = self->mPoints[self->mPoint].z;
    self->mPlace.x = self->mFrom.x;
    self->mPlace.y = self->mFrom.y;
    self->mPlace.z = self->mFrom.z;
    self->mTo.x = self->mPoints[self->mNext].x;
    self->mTo.y = self->mPoints[self->mNext].y;
    self->mTo.z = self->mPoints[self->mNext].z;
    IntsSubtract((s32*)&self->mTo, (s32*)&self->mFrom, (s32*)&way);
    self->mAngles.x = 0;
    self->mAngles.y = YawOf(way.x, way.z) & 0xFFF;
    self->mAngles.z = 0;
    self->mAnglesTo.x = 0;
    self->mAnglesTo.y = YawOf(way.x, way.z) & 0xFFF;
    self->mAnglesTo.z = 0;
}

static void RatComesBack(Rat* self) {
    if (self->mTime >= self->mFrames) {
        RatStart(self);
    }
}

static void RatFindAngles(const Ints4* from, const Ints4* to, Ints4* angles);

static void RatTurn(Rat* self) {
    Ints4 value;
    s32 way;

    self->mTime++;
    switch (self->mStep) {
    case 0:
        RatFindAngles(&self->mFrom, &self->mTo, &value);
        self->mFrames = self->mTurnFrames + RandomUnsigned(16);
        if (self->mFrames == 0) {
            self->mFrames = 1;
        }
        self->mTime = 0;
        self->mStep = 1;
        way = (value.y - self->mAngles.y) & 0xFFF;
        if (way > 0x800) {
            way -= 0x1000;
        }
        self->mTurnYaw = (s16)way / self->mFrames;
        way = (value.x - self->mAngles.x) & 0xFFF;
        if (way > 0x800) {
            way -= 0x1000;
        }
        self->mTurnPitch = (s16)way / self->mFrames;
        break;
    case 1:
        if (self->mTime >= self->mFrames) {
            IntsSubtract((s32*)&self->mTo, (s32*)&self->mFrom, (s32*)&value);
            self->mAngles.x = 0;
            self->mAngles.y = YawOf(value.x, value.z) & 0xFFF;
            self->mAngles.z = 0;
            self->mState = kRatRests;
            self->mStep = 5;
            self->mFrames = self->mRest * Random01() + 5.0f;
            self->mTime = RandomUnsigned(128) + 256;
        } else {
            self->mAngles.y += self->mTurnYaw;
            self->mAngles.x += self->mTurnPitch;
            self->mAnglesTo = self->mAngles;
        }
        break;
    case 10:
        self->mState = kRatTurns;
        self->mStep = 0;
        self->mBody.mObject->mFlags &= ~0x3000;
        break;
    }
}

static void RatFindAngles(const Ints4* from, const Ints4* to, Ints4* angles) {
    Ints4 way;
    s32 height;

    IntsSubtract((s32*)to, (s32*)from, (s32*)&way);
    angles->y = YawOf(way.x, way.z) & 0xFFF;
    height = way.y;
    way.y = 0;
    angles->x = YawOf(IntsLength((s32*)&way), height) & 0xFFF;
    angles->x -= 0x400;
    angles->z = 0;
}

static void RatRun(Rat* self) {
    f32 speed;
    f32 length;

    self->mTime++;
    switch (self->mStep) {
    case 0:
        self->mTime = 0;
        self->mStep = 2;
        speed = 2.0f * Random01() + self->mSpeed;
        self->mVelocity.x = self->mTo.x - self->mFrom.x;
        self->mVelocity.y = self->mTo.y - self->mFrom.y;
        self->mVelocity.z = self->mTo.z - self->mFrom.z;
        length = VecLength(&self->mVelocity);
        VecNormalize(&self->mVelocity, &self->mVelocity);
        PSVEC4Scale(&self->mVelocity, &self->mVelocity, speed);
        self->mFrames = length / VecLength(&self->mVelocity);
        fn_7F042C94(&self->mBody, 0, kRatMotionRuns, 0, 0, 6);
    case 2:
        if (self->mTime % 10 == 0) {
            SoundPlayAt(kRatSoundSteps, &self->mPlace, 0);
        }
        if (self->mTime >= self->mFrames) {
            self->mState = kRatArrives;
            self->mStep = 0;
        } else {
            self->mPlace.x += self->mVelocity.x;
            self->mPlace.y += self->mVelocity.y;
            self->mPlace.z += self->mVelocity.z;
        }
        break;
    case 1:
        break;
    }
}

static void RatArrive(Rat* self) {
    self->mTime++;
    switch (self->mStep) {
    case 0:
    case 4:
        self->mTime = 0;
        self->mState = kRatRests;
        self->mStep = 3;
        self->mFrames = self->mRest * Random01() + 5.0f;
        do {
            self->mPoint = self->mNext;
            self->mNext++;
            if (self->mNext >= self->mPointCount) {
                self->mNext = 0;
            }
        } while (self->mCommands[self->mPoint] == 1);
        self->mFrom.x = self->mPoints[self->mPoint].x;
        self->mFrom.y = self->mPoints[self->mPoint].y;
        self->mFrom.z = self->mPoints[self->mPoint].z;
        self->mPlace.x = self->mFrom.x;
        self->mPlace.y = self->mFrom.y;
        self->mPlace.z = self->mFrom.z;
        self->mTo.x = self->mPoints[self->mNext].x;
        self->mTo.y = self->mPoints[self->mNext].y;
        self->mTo.z = self->mPoints[self->mNext].z;
        fn_7F042C94(&self->mBody, 0, kRatMotionSits, 0, 0, 6);
        break;
    }
}

static void RatRest(Rat* self) {
    self->mTime++;
    switch (self->mStep) {
    case 3:                         /* before it turns, */
        self->mFrames--;
        if (self->mFrames < 0) {
            self->mState = kRatTurns;
            self->mStep = 0;
        }
        break;
    case 4:
        break;
    case 5:                         /* and before it runs */
        self->mFrames--;
        if (self->mFrames < 0) {
            self->mState = kRatRuns;
            self->mStep = 0;
        }
        break;
    }
    self->mTime--;                  /* it was just counted up: it never squeaks (the game's mistake) */
    if (self->mTime < 0) {
        SoundPlayAt(kRatSoundSqueaks, &self->mPlace, 0);
        self->mTime = RandomUnsigned(128) + 256;
    }
}

static void RatLies(Rat* self) {
    self->mStunFrames--;
    if (self->mStunFrames < 0) {
        ActorEnd(self->mMark);
        self->mMark = NULL;
        self->mState = self->mStateBefore;
        self->mStep = self->mStepBefore;
        switch (self->mState) {
        case kRatArrives:
        case kRatRests:
        case 4:
        case kRatStunned:
        case kRatStunned2:
            fn_7F042C94(&self->mBody, 0, kRatMotionSits, 0, 0, 6);
            break;
        case kRatRuns:
            fn_7F042C94(&self->mBody, 0, kRatMotionRuns, 0, 0, 6);
            break;
        }
    }
}

static void RatAct(Rat* self) {
    switch (self->mState) {
    case kRatTurns:
        RatTurn(self);
        break;
    case kRatRuns:
        RatRun(self);
        break;
    case kRatArrives:
        RatArrive(self);
        break;
    case kRatRests:
        RatRest(self);
        break;
    case kRatStunned:
    case kRatStunned2:
        RatLies(self);
        break;
    case kRatDead:
        self->mBody.mObject->mFlags |= 0x3000;
        RatComesBack(self);
        break;
    }
}

static void RatUpdate(Rat* self) {
    s32 words[9];
    Vec4 at;
    Angles down = {0, 0, 0x800, 0};
    s32 i;

    if (self->mIsReady == 1 && (self->mTarget.mHit & 1) && self->mState != kRatDead) {
        self->mTarget.mHit = 0;
        if (self->mTarget.mKind & kRatStuns) {
            if (self->mMark == NULL) {
                self->mStateBefore = self->mState;
                self->mStepBefore = self->mStep;
                self->mState = kRatStunned;
                self->mStep = 0;
                PSMTX44Copy(&self->mBody.mObject->mMatrix, &self->mMarkMatrix);
                self->mMarkMatrix.mRow[3].y -= kRatHalf;
                self->mMark = NewSleepMarks(&self->mMarkMatrix, &self->mControl.mMapBit);
                fn_7F042C94(&self->mBody, 0, kRatMotionSits, 0, 0, 6);
            }
            self->mStunFrames = 500;
        } else if (self->mTarget.mKind & kRatStuns2) {
            if (self->mMark == NULL) {
                self->mStateBefore = self->mState;
                self->mStepBefore = self->mStep;
                self->mState = kRatStunned2;
                self->mStep = 0;
                PSMTX44Copy(&self->mBody.mObject->mMatrix, &self->mMarkMatrix);
                self->mMarkMatrix.mRow[3].y -= kRatHalf;
                self->mMark = NewDizzyStars(&self->mMarkMatrix, &self->mControl.mMapBit);
                fn_7F042C94(&self->mBody, 0, kRatMotionSits, 0, 0, 6);
                self->mStunFrames = 500;
            }
        } else if (self->mTarget.mKind & 0xFFFFFFFF) {
            SoundPlayAt(kRatSoundBursts, &self->mPlace, 0);
            at.x = self->mPlace.x;
            at.y = self->mPlace.y + self->mBody.mHeight;
            at.z = self->mPlace.z;
            fn_7F1E8728(&at, &down, 0);
            for (i = 0; i < 4; i++) {
                fn_7F1D2694(&self->mPlace);
            }
            words[0] = 0;
            words[1] = 1;
            words[2] = 1200;
            words[3] = 1100;
            words[4] = 1200;
            words[5] = 10;
            words[6] = 12;
            words[7] = 4;
            words[8] = 1200;
            PSMTX44Identity(&self->mBitsMatrix);
            MatrixTurnX(&self->mBitsMatrix, &self->mBitsMatrix, -90.0f);
            self->mBitsMatrix.mRow[3] = at;
            ScatterStart(self->mBits[0], 0, words, &self->mBitsMatrix);
            ScatterStart(self->mBits[1], 0, words, &self->mBitsMatrix);
            ScatterStart(self->mBits[2], 0, words, &self->mBitsMatrix);
            ScatterStart(self->mBits[3], 0, words, &self->mBitsMatrix);
            if (self->mMark != NULL) {
                ActorEnd(self->mMark);
            }
            if (self->mFunction != -1) {
                ScriptCall(self->mFunction, NULL);
            }
            if (self->mLives == 0) {
                ActorEnd(self);
            } else {
                self->mTime = 0;
                self->mState = kRatDead;
                self->mStep = 0;
                self->mFrames = RandomUnsigned(25) + 50;
            }
            self->mLives--;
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
    PSMTX44Copy(&self->mBody.mObject->mMatrix, &self->mBitsMatrix);
    self->mBitsMatrix.mRow[3].y = self->mBody.mHeight;
    RatAct(self);
}

static void RatEnd(Rat* self) {
    if (&self->mBody != NULL) {
        fn_7F042AAC(&self->mBody);
    }
    fn_7F023E10(&self->mControl);
    TargetEnd(&self->mTarget);
}

static s32 RatRead(Rat* self) {
    Patrol* patrol;
    PatrolPoint* point;
    s32 i;

    if (ScriptFind('r') != NULL) {
        self->mLives = ScriptNextNumber();
    } else {
        self->mLives = 0;
    }
    if (ScriptFind('t') != NULL) {
        self->mTurnFrames = ScriptNextNumber();
    } else {
        self->mTurnFrames = 8;
    }
    if (ScriptFind('p') != NULL) {
        self->mFunction = ScriptNextNumber();
    } else {
        self->mFunction = -1;
    }
    if (ScriptFind('w') != NULL) {
        self->mRest = ScriptNextNumber();
    } else {
        self->mRest = 10;
    }
    if (ScriptFind('s') != NULL) {
        self->mSpeed = ScriptNextNumber();
    } else {
        self->mSpeed = 8;
    }
    if (ScriptFind('n') != NULL) {
        self->mPatrol = ScriptNextNumber();
    } else {
        self->mPatrol = 0;
    }
    patrol = &gMaps->mWays->mPatrols[self->mPatrol];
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
    RatStart(self);
    {
        Vec4 size = {40.0f, 60.0f, 120.0f, 0.0f};
        Vec4 offset = {0.0f, -20.0f, 70.0f, 0.0f};

        TargetInit(&self->mTarget, 0x2004011, self->mControl.mMap, 2, &size, &offset);
        TargetAdd(&self->mTarget);
    }
    self->mIsReady = 1;
    return 0;
}

static s32 RatInit(Rat* self, s32 name, s32 where) {
    self->mName = name;
    self->mWhere = where;
    fn_7F04272C(&self->mBody, kRatModel, 0x1000122);
    fn_7F042C2C(&self->mBody, 0, kRatName, 0);
    fn_7F042C94(&self->mBody, 0, kRatMotionSits, 0, 0, 6);
    fn_7F042B20(&self->mBody, &self->mLight);
    fn_7F022FB4(&self->mControl, name, 0, 2);
    fn_7F023EA8(&self->mControl);
    RatRead(self);
    self->mBits[0] = NewScatter(&self->mBitsMatrix, 1, 10.0f, 10.0f, 10.0f, 0.5f, 0.5f, -1.0f, 0xC28046);
    self->mBits[1] = NewScatter(&self->mBitsMatrix, 1, 10.0f, 10.0f, 10.0f, 0.5f, 0.5f, -1.0f, 0xC28047);
    self->mBits[2] = NewScatter(&self->mBitsMatrix, 1, 10.0f, 10.0f, 10.0f, 0.5f, 0.5f, -1.0f, 0xC28048);
    self->mBits[3] = NewScatter(&self->mBitsMatrix, 1, 10.0f, 10.0f, 10.0f, 0.5f, 0.5f, -1.0f, 0xC28049);
    return 0;
}

void* NewRat(s32 name, s32 where) {
    Rat* self = ActorNew(4, 0x2000, sizeof(Rat), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RatUpdate, (ActorFunc)RatEnd);
        if (RatInit(self, name, where) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
