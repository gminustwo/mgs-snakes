#include "Game/Escort.h"
#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Light.h"
#include "Engine/Message.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/BoxWatch.h"
#include "Game/DebugLines.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/Hanging.h"
#include "Game/ItemPanels.h"
#include "Game/LifeBar.h"
#include "Game/MapBoxes.h"
#include "Game/Radar.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"
#include "Game/Walker.h"
#include "Game/Watcher.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The actor of Game/Escort.h, made from a script's options. He goes from point to point of a patrol; hits make him flinch, fall or die. In one
 * scene he comes to Snake, who can't move meanwhile, and strikes him (EscortMeet). Names are guesses from what the code does. */

enum { kEscortParts = 21, kPointScripts = 8, kEscortVoices = 4 };

enum {                              /* parts of the body, as far as they are used here */
    kPartHips = 0,
    kPartHand = 10,
    kPartHead = 12,
    kPartEye = 15
};

enum {                              /* mState */
    kEscortWalks = 0,
    kEscortWaits = 1,
    kEscortActs = 2,                /* a motion the script asked for */
    kEscortMeets = 3,
    kEscortFlinches = 4,
    kEscortFalls = 5,               /* from a blow; */
    kEscortLies = 6,
    kEscortFallsShot = 7,           /* the same from the tranquilizer gun */
    kEscortLiesShot = 8,
    kEscortGetsUp = 9,
    kEscortIsDead = 10
};

enum { kEscortOnRadar = 2, kEscortOptionF = 4, kEscortMark4 = 0x80, kEscortMark5 = 0x100 };        /* mOptions */

enum { kLyingTime = 300 };          /* frames */

typedef struct Escort {
    Actor mActor;                   /* 0x0000 */
    Body mBody;                     /* 0x0030 */
    Body mThing;                    /* 0x005C  what he carries, "i" */
    Lighting mLight;                /* 0x0088 */
    u8 x108_[8];
    Control mControl;               /* 0x0110 */
    BoxWatch mWatch;                /* 0x01F0 */
    u8 x298_[8];
    WatcherWay mWay;                /* 0x02A0 */
    WatcherPoint mGoal;             /* 0x0EB4 */
    RadarMark mMark;                /* 0x0ED4 */
    u8 xef8_[8];
    LifeBar mLifeBar;               /* 0x0F00 */
    u8 xf68_[8];
    Target mTarget;                 /* 0x0F70 */
    TargetDamage mDamage;           /* 0x1030 */
    Target mParts[kEscortParts];    /* 0x1050  mName: the part's number */
    s32 mPointScripts[kPointScripts];       /* 0x2010  "p": called at the point */
    u8 mPointNumbers[kPointScripts];        /* 0x2030  of that number */
    s32 mPointScriptCount;          /* 0x2038 */
    s32 mPatrol;                    /* 0x203C  "r" */
    s32 mStart;                     /* 0x2040  the point he begins at */
    s32 mName;                      /* 0x2044 */
    s32 mWalkMotion;                /* 0x2048  "n": this one and those that follow */
    s32 mDieMotion;                 /* 0x204C */
    s32 mHurtMotions[7];            /* 0x2050  by kPartKinds; the last one now and then in place of the second */
    s32 mFallMotion;                /* 0x206C */
    s32 mLieMotion;                 /* 0x2070 */
    s32 mGetUpMotion;               /* 0x2074 */
    s32 mFallShotMotion;            /* 0x2078 */
    s32 mLieShotMotion;             /* 0x207C */
    s32 mGetUpShotMotion;           /* 0x2080 */
    s32 mState;                     /* 0x2084 */
    s32 mOptions;                   /* 0x2088  "s" */
    s32 mTests;                     /* 0x208C  "d": 2: shows his axes */
    s32 x2090_;                     /* 0x2090  "f" */
    s32 mLife;                      /* 0x2094  "l" */
    s32 mFullLife;                  /* 0x2098 */
    s32 mAwake;                     /* 0x209C  what the tranquilizer gun takes away, */
    s32 mSteady;                    /* 0x20A0  and a blow */
    s32 mLieTime;                   /* 0x20A4 */
    u8 x20a8_[4];
    s32 mStateBefore;               /* 0x20AC */
    s32 mVoices[kEscortVoices];     /* 0x20B0  "v": when he is hurt */
    s32 mVoiceCount;                /* 0x20C0 */
    s32 mDieVoice;                  /* 0x20C4 */
    s32 mDieScript;                 /* 0x20C8  "x" */
    s32 mHurtScript;                /* 0x20CC  "a" */
    void* mGear;                    /* 0x20D0  "q" */
    s32 mMeetTime;                  /* 0x20D4 */
    s32 mMeetStep;                  /* 0x20D8 */
    u8 x20dc_[4];
    Target mBlow;                   /* 0x20E0 */
    TargetDamage mBlowDamage;       /* 0x21A0 */
    s32 mTellScript;                /* 0x21C0  "h": how far the meeting has got */
    s32 mUpScript;                  /* 0x21C4  "t": when he is on his feet again */
    s32 mCameraScript;              /* 0x21C8  "c" */
    Vec4 mSnakeAt;                  /* 0x21CC  before the meeting */
    s32 mSnakeYaw;                  /* 0x21DC  the direction to him */
    s32 mAwayYaw;                   /* 0x21E0 */
    s32 x21e4_;                     /* 0x21E4  the message's second word */
    s32 mMarksKind;                 /* 0x21E8 */
    void* mMarks;                   /* 0x21EC  an actor */
    s32 mSplashes;                  /* 0x21F0  "S" */
    void* mScars;                   /* 0x21F4  "b": an actor or NULL */
    s32 mThingPart;                 /* 0x21F8  mThing hangs there, */
    Vec4 mThingAt;                  /* 0x21FC  that far from it */
    s32 mFallTime;                  /* 0x220C */
    s32 mIsQuiet;                   /* 0x2210  "g": no sounds when he falls */
    s8 mDiesFalling;                /* 0x2214 */
    u8 x2215_[0xB];
} Escort;
CHECK_SIZEOF(Escort, 0x2220);
CHECK_OFFSETOF(Escort, mControl, 0x110);
CHECK_OFFSETOF(Escort, mWay, 0x2A0);
CHECK_OFFSETOF(Escort, mGoal, 0xEB4);
CHECK_OFFSETOF(Escort, mTarget, 0xF70);
CHECK_OFFSETOF(Escort, mParts, 0x1050);
CHECK_OFFSETOF(Escort, mState, 0x2084);
CHECK_OFFSETOF(Escort, mBlow, 0x20E0);
CHECK_OFFSETOF(Escort, mMarksKind, 0x21E8);

/* What a hit there does: 0: kills, else which of mHurtMotions he plays. */
static s32 kPartKinds[kEscortParts] = {1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 0, 0, 4, 4, 4, 4, 5, 5, 5, 5};
static Vec4 sBlowWay = {5.0f, 0.0f, 100.0f, 0.0f};
static Vec4 sBlowSize = {4000.0f, 2000.0f, 4000.0f, 0.0f};
static Vec4 sScarFrom = {0.0f, 0.0f, 1000.0f, 0.0f};

static Escort* sEscort;             /* 805816F8 */

static void EscortPlayAnew(Escort* self, s32 motion);
static void EscortMarkHurt(Escort* self);
static void EscortMarkNone(Escort* self);
static void EscortScar(void* scars, s32 part, s32 kind, Target* target, Vec4* from);
static void EscortShowSign(Matrix* head, s32 what);
static void EscortNextPoint(Escort* self);

/* Halfway between Snake and him */
static void EscortMiddle(Escort* self, Vec4* to) {
    Vec4 way;

    PSVEC4Subtract(&gSnakeControl->mPosition, &self->mControl.mPosition, &way);
    PSVECScale(&way, &way, 0.5f);
    PSVEC4Add(&way, &self->mControl.mPosition, &way);
    *(Vec*)to = *(Vec*)&way;
}

/* A place for the camera from which it sees the middle, and then him. */
static void EscortFindEye(Escort* self, Vec4* eye, Vec4* middle) {
    Vec4 at;
    s32 back;

    eye->x = middle->x;
    eye->y = 3500.0f + middle->y;
    for (back = 0; back < 1000; back += 20) {
        eye->z = 1000.0f + middle->z - back;
        if (!fn_7F10B744(gSnakeControl->mMap, eye, middle, 0x8F, 0, 0)) {
            break;
        }
    }
    at = self->mBody.mObject->mParts[kPartEye].mMatrix.mRow[3];
    for (; back < 1000; back += 20) {
        if (!fn_7F10B744(gSnakeControl->mMap, eye, &at, 0x8F, 0, 0)) {
            break;
        }
        eye->z = 1000.0f + middle->z - back;
    }
}

static void EscortTell(Escort* self, s32 what) {
    ScriptArgs args;
    s32 value;

    args.mCount = 1;
    args.mValues = &value;
    value = what;
    if (self->mTellScript != 0) {
        GameScriptCallInPlay(self->mTellScript, &args);
    }
}

static void EscortTellCamera(Escort* self) {
    if (self->mCameraScript != 0) {
        s32 values[6];
        Vec4 eye, middle;
        ScriptArgs args;

        args.mCount = 6;
        args.mValues = values;
        EscortMiddle(self, &middle);
        EscortFindEye(self, &eye, &middle);
        values[0] = eye.x;
        values[1] = eye.y;
        values[2] = eye.z;
        values[3] = middle.x;
        values[4] = middle.y;
        values[5] = middle.z;
        GameScriptCallInPlay(self->mCameraScript, &args);
    }
}

static void EscortFlinch(Escort* self, s32 motion, Target* attack, s32 losesLife) {
    if (self->mState != kEscortFlinches) {
        self->mStateBefore = self->mState;
    }
    self->mState = kEscortFlinches;
    EscortPlayAnew(self, motion);
    if (losesLife) {
        self->mLife--;
    }
    if (self->mHurtScript != 0 && (attack->mSide & 2)) {
        GameScriptCallInPlay(self->mHurtScript, NULL);
    }
}

static void EscortDie(Escort* self) {
    if (self->mState != kEscortFallsShot && self->mState != kEscortLiesShot && self->mState != kEscortFalls && self->mState != kEscortLies) {
        EscortPlayAnew(self, self->mDieMotion);
        self->mDiesFalling = 1;
    }
    EscortMarkNone(self);
    self->mFallTime = 0;
    self->mState = kEscortIsDead;
    self->mTarget.mFlags |= kTargetOff;
    if (self->mDieScript != 0) {
        GameScriptCallInPlay(self->mDieScript, NULL);
    }
}

static void EscortFall(Escort* self, s32 state) {
    if (self->mState != kEscortFallsShot && self->mState != kEscortLiesShot && self->mState != kEscortFalls && self->mState != kEscortLies
        && self->mState != kEscortFlinches) {
        self->mStateBefore = self->mState;
        self->mState = state;
        switch (self->mState) {
        case kEscortFallsShot:
            SoundPlayAt(0x34, &self->mControl.mPosition, 1);
            SoundPlayFull(&self->mControl.mPosition, 0x6BF);
            break;
        case kEscortFalls:
            SoundPlayAt(0x34, &self->mControl.mPosition, 1);
            SoundPlayFull(&self->mControl.mPosition, 0x752);
            break;
        case kEscortLies:
            break;
        }
        EscortPlayAnew(self, self->mState == kEscortFallsShot ? self->mFallShotMotion : self->mFallMotion);
    } else {
        if (state != kEscortFalls) {
            self->mLieTime = 0;
        }
        if (self->mState == kEscortLiesShot || self->mState == kEscortLies) {
            EscortMarkHurt(self);
        }
    }
}

static void EscortStagger(Escort* self, s32 motion);
static void EscortBleed(Escort* self, Vec4* at, TargetDamage* damage, s32 part);
static void EscortStickBolt(Body* body, s32 part, Vec4* way, TargetDamage* damage);

/* A TargetFunc: something has hit him or one of his parts. */
static void EscortHit(Target* attack, Target* target, void* data) {
    Escort* self = data;

    if ((target->mHit & 1) && (attack->mFlags & 1)) {
        if (target->mKind & 0x80002LL) {
            EscortStickBolt(&self->mBody, target->mName, &target->x80_, attack->mDamage);
            self->mAwake -= self->mFullLife >> 2;
            if (kPartKinds[target->mName] == 0 || self->mAwake <= 0 || self->mSteady <= 0) {
                self->mAwake = 0;
                self->mFallTime = 0;
                EscortFall(self, kEscortFallsShot);
            } else {
                s32 kind = kPartKinds[target->mName];

                self->mAwake--;
                if (kind == 1 && (rand() & 1)) {
                    kind = 6;
                }
                EscortFlinch(self, self->mHurtMotions[kind], attack, 0);
            }
        } else if (target->mKind & 0x800) {
            self->mSteady = 0;
            self->mFallTime = 0;
            EscortFall(self, kEscortFalls);
        } else if (target->mKind & 0x80000000683FCLL) {
            EscortScar(self->mScars, target->mName, target->mKind, target, &attack->mPosition);
            if (kPartKinds[target->mName] == 0) {
                self->mLife = 0;
            } else if (self->mState < kEscortFlinches) {
                s32 kind = kPartKinds[target->mName];

                if (kind == 1 && (rand() & 1)) {
                    kind = 6;
                }
                EscortFlinch(self, self->mHurtMotions[kind], attack, 1);
            } else {
                self->mLife--;
            }
            EscortBleed(self, &target->mPosition, attack->mDamage, target->mName);
        } else if (target->mKind & 0x30211000000LL) {
            EscortStagger(self, self->mHurtMotions[1]);
            if (target->mKind & 0x210000000LL) {
                SoundPlayAt(0x35, &self->mControl.mPosition, 0);
            } else {
                SoundPlayAt(0x34, &self->mControl.mPosition, 0);
            }
        }
        if (!(target->mKind & 0x400000080802LL)) {
            if (self->mLife <= 0) {
                EscortDie(self);
                if (self->mDieVoice != 0) {
                    SoundPlayAt(self->mDieVoice, &self->mControl.mPosition, 1);
                }
            } else if (self->mVoiceCount > 0 && self->mState != kEscortFallsShot && self->mState != kEscortLiesShot
                       && self->mState != kEscortLies && self->mState != kEscortFalls) {
                SoundPlayAt(self->mVoices[((u32)Random() >> 8) % self->mVoiceCount], &self->mControl.mPosition, 1);
            }
        } else if (kPartKinds[target->mName] != 0 && !(target->mKind & 0x400000000800LL) && self->mState != kEscortFallsShot
                   && self->mState != kEscortLiesShot && self->mState != kEscortLies && self->mState != kEscortFalls
                   && self->mVoiceCount > 0) {
            SoundPlayAt(self->mVoices[((u32)Random() >> 8) % self->mVoiceCount], &self->mControl.mPosition, 1);
        }
    }
    target->mKind = 0;
}

static void EscortStagger(Escort* self, s32 motion) {
    if (self->mState != kEscortFlinches) {
        self->mStateBefore = self->mState;
    }
    self->mState = kEscortFlinches;
    EscortPlayAnew(self, motion);
    if (self->mHurtScript != 0) {
        GameScriptCallInPlay(self->mHurtScript, NULL);
    }
}

static void EscortBleed(Escort* self, Vec4* at, TargetDamage* damage, s32 part) {
    ActorLink(self, fn_7F1E50F0(&self->mBody.mObject->mParts[part].mMatrix, at, &damage->x00_, 0, 0));
}

/* The bolt of the tranquilizer gun sticks where it hit: the same as fn_7F03FE14 (Game/Ocelot.c). */
static void EscortStickBolt(Body* body, s32 part, Vec4* way, TargetDamage* damage) {
    Vec4 at;
    Vec4 direction;
    Angles angles;

    FindNearestVertex(&at, &direction, body->mObject, part, way);
    fn_7F174234(&direction, &angles);
    angles.x -= 0x400;
    fn_7F2F7610(0x26585C, 0, &angles, body, part, &at, 0x200, 4);
}

static void EscortMoveTargets(Escort* self) {
    Matrix matrix;
    s32 i;

    matrix = self->mBody.mObject->mParts[1].mMatrix;
    TargetSetMatrix(&self->mTarget, &matrix, gCurrentMap);
    for (i = 0; i < kEscortParts; i++) {
        matrix = self->mBody.mObject->mParts[i].mMatrix;
        TargetSetMatrix(&self->mParts[i], &matrix, gCurrentMap);
    }
}

static void EscortCallPoint(Escort* self) {
    s32 i;

    if (self->mPointScriptCount > 0) {
        for (i = 0; i < self->mPointScriptCount; i++) {
            if (self->mPointNumbers[i] == self->mWay.mNow) {
                GameScriptCallInPlay(self->mPointScripts[i], NULL);
            }
        }
    }
}

/* What to do at the point he goes to */
static void EscortReadPoint(WatcherWay* way) {
    way->xc00_ = way->mCommands[way->mNow];
    way->xc02_ = way->x980_[way->mNow];
    if (way->x980_[way->mNow] > 0) {
        way->xc02_ = way->x980_[way->mNow];
    } else {
        way->xc02_ = way->x980_[way->mNow];
    }
    way->xc04_ = way->mYaws[way->mNow];
    way->xc06_ = way->xa80_[way->mNow];
    way->xc08_ = way->xb00_[way->mNow];
}

static s32 EscortIsNear(Escort* self, f32 range) {
    Vec4 way;

    if (self->mWay.xc08_ & 0x40) {
        return 1;
    }
    PSVEC4Subtract(&self->mGoal.mAt, &self->mControl.mPosition, &way);
    way.y = 0.0f;
    return fn_7F174108(&way) < range ? 1 : 0;
}

static void EscortReadMessages(Escort* self) {
    Message* message;
    s32 count;

    count = self->mControl.mMessageCount;
    message = self->mControl.mMessages;
    for (; count-- > 0; message++) {
        switch (message->mWords[0]) {
        case 0:
            break;
        case 1:
            self->mPatrol = message->mWords[1];
            fn_7F12FFA8(&self->mWay, self->mPatrol, 0);
            EscortReadPoint(&self->mWay);
            self->mGoal.mAt = self->mWay.mPoints[0];
            self->mGoal.mMap = self->mWay.mMaps[0];
            self->mGoal.mPlace = fn_7F1025F8(self->mGoal.mMap, &self->mGoal.mAt, -1);
            if (EscortIsNear(self, 250.0f)) {
                EscortNextPoint(self);
            } else {
                self->mState = kEscortWalks;
            }
            break;
        case 4:
            self->mPatrol = message->mWords[1];
            self->mStart = message->mWords[2];
            fn_7F12FFA8(&self->mWay, self->mPatrol, self->mStart);
            EscortReadPoint(&self->mWay);
            self->mGoal.mAt = self->mWay.mPoints[self->mStart];
            self->mGoal.mMap = self->mWay.mMaps[self->mStart];
            self->mGoal.mPlace = fn_7F1025F8(self->mGoal.mMap, &self->mGoal.mAt, -1);
            if (EscortIsNear(self, 250.0f)) {
                EscortNextPoint(self);
            } else {
                self->mState = kEscortWalks;
            }
            break;
        case 2:
            if (self->mWay.xc02_ == -3) {
                self->mWay.xc02_ = 0;
            }
            break;
        case 3:
            EscortShowSign(&self->mBody.mObject->mParts[kPartHead].mMatrix, 5);
            break;
        case 7:
            self->mState = kEscortActs;
            EscortPlayAnew(self, message->mWords[1]);
            self->mControl.mTurn.y = message->mWords[2];
            break;
        case 6:
            EscortShowSign(&self->mBody.mObject->mParts[kPartHead].mMatrix, 0);
            break;
        case 5: {
            Vec4 at;

            self->mPatrol = message->mWords[1];
            self->mStart = message->mWords[2];
            fn_7F12FFA8(&self->mWay, self->mPatrol, self->mStart);
            EscortReadPoint(&self->mWay);
            self->mGoal.mAt = self->mWay.mPoints[self->mStart];
            self->mGoal.mMap = self->mWay.mMaps[self->mStart];
            self->mGoal.mPlace = fn_7F1025F8(self->mGoal.mMap, &self->mGoal.mAt, -1);
            self->mState = kEscortWalks;
            at = self->mGoal.mAt;
            at.y += 1000.0f;
            fn_7F024198(&self->mControl, &at, self->mGoal.mMap);
            break;
        }
        case 8:
            self->mWalkMotion = message->mWords[1];
            break;
        case 9:
            TargetHide(&self->mTarget);
            break;
        case 10:
            TargetShow(&self->mTarget);
            break;
        case 11:
            self->mControl.mTurn.y = message->mWords[1];
            break;
        case 12:
            sEscort = self;
            break;
        case 13: {
            Vec4 way;

            VecSubtract(&gSnakeControl->mPosition, &self->mControl.mPosition, &way);
            self->mAwayYaw = VecYaw(&way) + 0x800;
            self->x21e4_ = message->mWords[1];
            self->mPatrol = 5;
            fn_7F12FFA8(&self->mWay, self->mPatrol, 0);
            EscortReadPoint(&self->mWay);
            self->mGoal.mAt = self->mWay.mPoints[0];
            self->mGoal.mMap = self->mWay.mMaps[0];
            self->mGoal.mPlace = fn_7F1025F8(self->mGoal.mMap, &self->mGoal.mAt, -1);
            self->mState = kEscortMeets;
            self->mMeetTime = 0;
            self->mMeetStep = 0;
            self->mSnakeAt = gSnakePosition;
            TargetHide(&self->mTarget);
            PadOff(0);
            EscortTell(self, 1);
            break;
        }
        case 14:
            self->mLife = message->mWords[1];
            break;
        case 15:
            self->mState = message->mWords[1];
            break;
        }
    }
}

static void EscortShowSign(Matrix* head, s32 what) {
    fn_7F219808(head, what);
    fn_7F219808(head, what | 0x4000);
}

Vec4* fn_7F37E8A4(void) {
    if (sEscort != NULL) {
        return &sEscort->mControl.mPosition;
    }
    return NULL;
}

Control* fn_7F37E8C8(void) {
    if (sEscort != NULL) {
        return &sEscort->mControl;
    }
    return NULL;
}

s32 EscortIsUpCommand(void) {
    s32 isUp = 0;

    if (sEscort != NULL && sEscort->mState != kEscortFallsShot && sEscort->mState != kEscortLiesShot && sEscort->mState != kEscortFalls
        && sEscort->mState != kEscortLies && sEscort->mState != kEscortGetsUp && sEscort->mState != kEscortIsDead) {
        isUp = 1;
    }
    return isUp != 0;
}

/* A motion, if it isn't the one he plays already */
static void EscortPlay(Escort* self, s32 motion) {
    if (self->mBody.mMotion->mLayers->mNumber != motion) {
        if (self->mBody.mMotion->mLayers->mData->mFlags & 8) {
            self->mControl.mTurn.y = self->mControl.mRotation.y = fn_7F173D6C(&self->mBody.mObject->mParts[kPartHips].mMatrix);
        }
        fn_7F042C94(&self->mBody, 0, motion, 0, 0xFFFFF, 50);
    }
}

static void EscortPlayAnew(Escort* self, s32 motion) {
    if (self->mBody.mMotion->mLayers->mData->mFlags & 8) {
        self->mControl.mTurn.y = self->mControl.mRotation.y = fn_7F173D6C(&self->mBody.mObject->mParts[kPartHips].mMatrix);
    }
    fn_7F042C94(&self->mBody, 0, motion, 0, 0xFFFFF, 100);
}

static void EscortNextPoint(Escort* self) {
    EscortCallPoint(self);
    if (self->mWay.xc02_ == 0) {
        fn_7F12D748(&self->mWay, &self->mGoal);
        EscortReadPoint(&self->mWay);
        if (self->mState != kEscortMeets) {
            self->mState = kEscortWalks;
        }
    } else {
        self->mState = kEscortWaits;
    }
}

/* Returns 1 at the last point. */
static s32 EscortWalk(Escort* self) {
    Vec4 way;
    f32 speed;

    way = self->mControl.mStep;
    way.w = way.y = 0.0f;
    speed = VecLength(&way);
    if (fn_7F12D2EC(&self->mGoal, &self->mControl.mPosition, 250) < 0 || (self->mWay.xc08_ & 0x40)) {
        if (self->mWay.xc08_ & 0x20) {
            s32 yaw;
            f32 length;

            PSVEC4Subtract(&self->mGoal.mAt, &self->mControl.mPosition, &way);
            way.y = 0.0f;
            yaw = fn_7F174188(&way);
            length = fn_7F174108(&way);
            self->mGoal.x10_ = yaw;
            self->mGoal.x14_ = length;
            if (length < 2.0f * speed || (self->mWay.xc08_ & 0x40)) {
                self->mBody.mFlags |= 1;
                self->mControl.mStep.z = self->mControl.mStep.x = 0.0f;
                self->mControl.mPosition.x = self->mGoal.mAt.x;
                self->mControl.mPosition.z = self->mGoal.mAt.z;
                EscortPlay(self, self->mWalkMotion);
                EscortNextPoint(self);
            } else {
                EscortPlay(self, self->mWalkMotion);
                self->mControl.mTurn.y = self->mGoal.x10_;
                self->mControl.mRotation.y = self->mGoal.x10_;
                self->mBody.mFlags |= 1;
                self->mControl.mStep.x = speed * fn_7F174330(yaw);
                self->mControl.mStep.z = speed * fn_7F17438C(yaw);
            }
        } else {
            EscortNextPoint(self);
        }
    } else {
        EscortPlay(self, self->mWalkMotion);
        if (self->mWalkMotion != 0) {
            self->mControl.mTurn.y = self->mGoal.x10_;
        }
    }
    return self->mWay.mNow == self->mWay.mCount - 1;
}

/* The motion has come to its end. */
#define MOTION_IS_OVER(self) ((self)->mBody.mMotion->mLayers->mFlags & 5)

static void EscortFalls(Escort* self) {
    self->mFallTime++;
    if (self->mIsQuiet == 0) {
        switch (self->mState) {
        case kEscortFallsShot:
            if (self->mFallTime == 88) {
                SoundPlayAt(0x33, &self->mControl.mPosition, 1);
            }
            break;
        case kEscortFalls:
            if (self->mFallTime == 102) {
                SoundPlayAt(0x51, &self->mControl.mPosition, 1);
            }
            if (self->mFallTime == 157) {
                SoundPlayAt(0x33, &self->mControl.mPosition, 1);
            }
            break;
        case kEscortLies:
            break;
        }
    }
    if (MOTION_IS_OVER(self)) {
        if (self->mState == kEscortFallsShot) {
            self->mState = kEscortLiesShot;
            EscortPlayAnew(self, self->mLieShotMotion);
        } else {
            self->mState = kEscortLies;
            EscortPlayAnew(self, self->mLieMotion);
        }
        EscortMarkHurt(self);
    }
    if (self->mLieTime > kLyingTime) {
        EscortPlayAnew(self, self->mState == kEscortLiesShot ? self->mGetUpShotMotion : self->mGetUpMotion);
        self->mState = kEscortGetsUp;
        self->mLieTime = 0;
        self->mTarget.mFlags |= kTargetOff;
        EscortMarkNone(self);
    } else {
        self->mLieTime = 0;
        self->mControl.mStep.x = self->mControl.mStep.z = 0.0f;
    }
}

static void EscortLies(Escort* self) {
    if (self->mLieTime > kLyingTime) {
        fn_7F2F6FA4(4, &self->mBody, 0, 0xB4, 0x10);
        EscortPlayAnew(self, self->mState == kEscortLiesShot ? self->mGetUpShotMotion : self->mGetUpMotion);
        self->mState = kEscortGetsUp;
        self->mLieTime = 0;
        self->mTarget.mFlags |= kTargetOff;
        EscortMarkNone(self);
    } else {
        self->mLieTime++;
    }
    self->mControl.mStep.x = self->mControl.mStep.z = 0.0f;
}

/* Whether the blow would kill Snake, who may have a ration or something else in his hand (guesses) */
static s32 EscortSnakeIsWeak(Escort* self) {
    if (gState->mItem != 1 || (fn_7F19A93C() & kPanelRationFrozen)) {
        if (gState->mItem != 7) {
            if (gState->mLife <= 16) {
                return 1;
            }
        } else {
            if (gState->mLife <= 8) {
                return 1;
            }
        }
    }
    return 0;
}

static s32 EscortInitBlow(Escort* self) {
    Target* blow = &self->mBlow;
    Vec4 way;

    TargetInit(blow, kTargetAttacks, 0, 1, &sBlowSize, &lbl_7F493220);
    TargetSetKind(blow, 0x1000000100000000LL);
    TargetSetMatrixPlace(blow, &self->mBody.mObject->mParts[kPartHand].mMatrix, gCurrentMap);
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    TransformDirections(&sBlowWay, &way, 1);
    TargetSetName(blow, 0xB23BC2);
    TargetSetDamage(blow, &self->mBlowDamage, 0, 0xFF, 0, 0x10, &way);
    TargetAdd(blow);
    return 1;
}

/* Returns 1 when it is over. */
static s32 EscortStrike(Escort* self) {
    if (self->mMeetTime == 0) {
        EscortPlay(self, 13);
    } else if (self->mMeetTime == 2) {
        gSnakeControl->mTurn.y = self->mControl.mRotation.y + 0x800;
    } else if (self->mMeetTime == 169) {
        if (EscortInitBlow(self) && EscortSnakeIsWeak(self)) {
            gState->x15dc_ = 3;
        }
    } else if (self->mMeetTime >= 170) {
        TargetHide(lbl_80580B44);
    }
    if (self->mBody.mMotion->mLayers->mFlags & 4) {
        EscortPlay(self, 0);
        self->mMeetTime = 0;
        return 1;
    }
    self->mMeetTime++;
    return 0;
}

static s32 EscortSnakeIsWithin(Escort* self, s32 range) {
    Vec4 way;
    s32 x, z;

    x = lbl_80580A90.x - self->mControl.mPosition.x;
    way.x = x;
    z = lbl_80580A90.z - self->mControl.mPosition.z;
    way.z = z;
    self->mSnakeYaw = VecYaw(&way);
    if (x > -range && x < range && z > -range && z < range) {
        return 1;
    }
    return 0;
}

static s32 EscortNearestPoint(Escort* self) {
    WatcherWay* path = &self->mWay;
    s32 i;
    s32 nearest = 0;
    f32 least = 99999.9f;

    for (i = 0; i < path->mCount; i++) {
        Vec4 way;
        f32 distance;

        PSVEC4Subtract(&path->mPoints[i], &self->mControl.mPosition, &way);
        way.y = 0.0f;
        distance = fn_7F174108(&way);
        if (least > distance) {
            least = distance;
            nearest = i;
        }
    }
    return nearest;
}

/* He comes to Snake, strikes him, and walks away. */
static void EscortMeet(Escort* self) {
    switch (self->mMeetStep) {
    case 0:
        self->mWalkMotion = 1;
        self->mTarget.mFlags |= kTargetOff;
        if (EscortWalk(self) || EscortSnakeIsWithin(self, 1000)) {
            self->mMeetStep = 1;
            EscortPlay(self, 0);
        }
        break;
    case 1:
        if (EscortSnakeIsWithin(self, 1000)) {
            self->mMeetStep = 2;
            EscortTell(self, 2);
            EscortTellCamera(self);
        } else {
            self->mControl.mTurn.y = self->mSnakeYaw;
            EscortPlay(self, 1);
        }
        break;
    case 2:
        if (EscortStrike(self)) {
            self->mMeetStep = 3;
            self->mMeetTime = 0;
        }
        break;
    case 3:
        if (self->mMeetTime == 0) {
            EscortPlay(self, 0);
            EscortTell(self, 5);
            self->mMeetTime++;
        } else if (self->mMeetTime <= 100) {
            self->mMeetTime++;
        } else if (self->mMeetTime > 100) {
            self->mMeetStep = 4;
            self->mMeetTime = 0;
        }
        break;
    case 4:
        if (self->mMeetTime == 0) {
            s32 nearest;

            self->mControl.mTurn.y = self->mSnakeYaw + self->mAwayYaw;
            EscortPlay(self, 1);
            EscortTell(self, 3);
            self->mPatrol = 1;
            self->mStart = 18;
            fn_7F12FFA8(&self->mWay, self->mPatrol, 0);
            EscortReadPoint(&self->mWay);
            nearest = EscortNearestPoint(self);
            self->mWay.mNow = nearest;
            self->mGoal.mAt = self->mWay.mPoints[nearest];
            self->mGoal.mMap = self->mWay.mMaps[nearest];
            self->mGoal.mPlace = fn_7F1025F8(self->mGoal.mMap, &self->mGoal.mAt, -1);
        } else if (self->mMeetTime <= 299) {
            EscortWalk(self);
        } else if (self->mMeetTime == 300) {
            self->mControl.mPosition = self->mWay.mPoints[self->mStart];
            self->mWalkMotion = 0;
            EscortPlay(self, 0);
            self->mControl.mRotation.y = 0;
            self->mControl.mTurn.y = 0;
        } else if (self->mMeetTime > 350) {
            gSnakeControl->mPosition = self->mSnakeAt;
            TargetShow(&self->mTarget);
            TargetShow(lbl_80580B44);
            PadOn(0);
            self->mState = kEscortWalks;
            EscortTell(self, 4);
        }
        self->mMeetTime++;
        break;
    }
}

static void VecSet(Vec4* to, f32 x, f32 y, f32 z);
static void EscortIsDead(Escort* self);
static void EscortGetsUp(Escort* self);
static void EscortFlinches(Escort* self);
static void EscortWaits(Escort* self);

static void EscortUpdate(Escort* self) {
    Control* control;
    Body* body;

    EscortMoveTargets(self);
    body = &self->mBody;
    control = &self->mControl;
    self->mLifeBar.mLife = self->mLife;
    self->mBody.mFlags &= ~1;
    switch (self->mState) {
    case kEscortWaits:
        EscortWaits(self);
        break;
    case kEscortWalks:
        EscortWalk(self);
        break;
    case kEscortFlinches:
        EscortFlinches(self);
        break;
    case kEscortFalls:
    case kEscortFallsShot:
        EscortFalls(self);
        break;
    case kEscortLies:
    case kEscortLiesShot:
        EscortLies(self);
        break;
    case kEscortGetsUp:
        EscortGetsUp(self);
        break;
    case kEscortIsDead:
        EscortIsDead(self);
        break;
    case kEscortMeets:
        EscortMeet(self);
        break;
    }
    gState->x1b5e_ = self->mState;
    fn_7F023170(control);
    LightsAt(&control->mPosition, &self->mLight, &self->mBody.mObject->mLights);
    TransformMake(&control->mPosition, &control->mRotation);
    fn_7F0427FC(body);
    if (self->mThing.mObject != NULL) {
        TransformSet(&self->mBody.mObject->mParts[self->mThingPart].mMatrix);
        TransformMove(&self->mThingAt);
        TransformToObject(self->mThing.mObject);
    }
    if (self->mOptions & kEscortOnRadar) {
        self->mMark.mAngle = fn_7F173D6C(&self->mBody.mObject->mParts[kPartHead].mMatrix);
    }
    if (control->mFound != 0) {
        control->mStep.y = -32.0f;
        control->mPosition.y = control->mGround + self->mBody.mMotion->mHeight;
        fn_7F023FB4(control, 500.0f, control->mGround);
    } else {
        control->mStep.y -= 16.0f;
    }
    control->mHeight = self->mBody.mMotion->mHeight;
    EscortReadMessages(self);
    if (self->mTests & 2) {
        Matrix matrix;

        TransformMake(&control->mPosition, &control->mTurn);
        TransformGet2(&matrix);
        DebugAxes(&matrix, 1000.0f);
    }
    VecSet(&lbl_805816FC, self->mBody.mObject->mParts[kPartHips].mMatrix.mRow[3].x, self->mBody.mObject->mParts[kPartHips].mMatrix.mRow[3].y,
           self->mBody.mObject->mParts[kPartHips].mMatrix.mRow[3].z);
}

static void VecSet(Vec4* to, f32 x, f32 y, f32 z) {
    to->x = x;
    to->y = y;
    to->z = z;
}

static void EscortIsDead(Escort* self) {
    self->mFallTime++;
    if (self->mIsQuiet == 0 && self->mDiesFalling != 0 && self->mFallTime == 88) {
        SoundPlayAt(0x33, &self->mControl.mPosition, 1);
    }
    if (MOTION_IS_OVER(self)) {
        self->mBody.mMotion->mLayers->mFlags |= 2;
    }
}

static void EscortGetsUp(Escort* self) {
    if (MOTION_IS_OVER(self)) {
        self->mState = self->mStateBefore;
        self->mTarget.mFlags &= ~kTargetOff;
        if (self->mAwake <= 0) {
            self->mAwake = self->mFullLife;
        }
        if (self->mSteady <= 0) {
            self->mSteady = self->mFullLife;
        }
        if (self->mUpScript != 0) {
            GameScriptCallInPlay(self->mUpScript, NULL);
        }
    }
    self->mControl.mStep.x = self->mControl.mStep.z = 0.0f;
}

static void EscortFlinches(Escort* self) {
    if (MOTION_IS_OVER(self)) {
        self->mState = self->mStateBefore;
    }
    self->mControl.mStep.x = self->mControl.mStep.z = 0.0f;
}

/* At a point: xc02_ says how long, -3: until a message comes, other numbers below 0: until the motion is over. */
static void EscortWaits(Escort* self) {
    EscortPlay(self, self->mWay.xc00_);
    if (self->mWay.xc04_ >= 0) {
        self->mControl.mTurn.y = self->mWay.xc04_;
    }
    if (self->mWay.xc02_ > 0) {
        self->mWay.xc02_--;
    } else if (self->mWay.xc02_ == 0) {
        fn_7F12D748(&self->mWay, &self->mGoal);
        EscortReadPoint(&self->mWay);
        if (fn_7F12D2EC(&self->mGoal, &self->mControl.mPosition, 250) < 0 || (self->mWay.xc08_ & 0x40)) {
            EscortCallPoint(self);
            self->mState = kEscortWaits;
            EscortPlay(self, self->mWay.xc00_);
        } else {
            self->mState = kEscortWalks;
            EscortPlay(self, self->mWalkMotion);
        }
    } else if (self->mWay.xc02_ == -3) {
        if (MOTION_IS_OVER(self)) {
            EscortPlayAnew(self, self->mWay.xc00_);
        }
    } else if (MOTION_IS_OVER(self)) {
        fn_7F12D748(&self->mWay, &self->mGoal);
        EscortReadPoint(&self->mWay);
        if (fn_7F12D2EC(&self->mGoal, &self->mControl.mPosition, 250) < 0 || (self->mWay.xc08_ & 0x40)) {
            EscortCallPoint(self);
            self->mState = kEscortWaits;
            EscortPlayAnew(self, self->mWay.xc00_);
        } else {
            self->mState = kEscortWalks;
            EscortPlay(self, self->mWalkMotion);
        }
    }
}

/* The wound of a bullet, or a larger one on the side that a blast came from. kind: bits of the weapon */
static void EscortScar(void* scars, s32 part, s32 kind, Target* target, Vec4* from) {
    if (scars != NULL) {
        if (kind & 0x203E0LL) {
            Vec4 way;
            Angles angles;

            PSVEC4Subtract(&target->mPosition, from, &way);
            fn_7F174234(&way, &angles);
            TransformMake(&target->mPosition, &angles);
            TransformPoints(&sScarFrom, &way, 1);
            fn_7F2D8350(scars, part, &way, 900.0f);
        } else {
            fn_7F2D8350(scars, part, &target->x80_, 90.0f);
        }
    }
}

static void EscortMarkHurt(Escort* self) {
    if (self->mAwake <= 0) {
        if ((self->mMarksKind & 0x7FFF) != 6) {
            self->mMarksKind = 0x20000006;
            fn_7F22DA88(self->mMarks, self->mMarksKind);
        }
    } else if ((self->mMarksKind & 0x7FFF) != 5 && (self->mMarksKind & 0x7FFF) != 6) {
        self->mMarksKind = 0x20000005;
        fn_7F22DA88(self->mMarks, self->mMarksKind);
    }
}

static void EscortMarkNone(Escort* self) {
    self->mMarksKind = 0x60000000;
    fn_7F22DA88(self->mMarks, self->mMarksKind);
}

/* If he lies on the floor he gets up now. */
void EscortGetUpCommand(void) {
    if (sEscort != NULL) {
        sEscort->mLieTime = kLyingTime + 1;
    }
}

static void EscortInitLifeBar(Escort* self, LifeBarSetup* setup, const char* name) {
    s32 i;

    setup->mBar = &self->mLifeBar;
    memset(setup->mBar, 0, sizeof(LifeBar));
    for (i = 0; i < 5; i++) {
        setup->mLife[i] = self->mLife;
        setup->mMaxLife[i] = self->mLife;
    }
    setup->mX = 16;
    setup->mY = 100;
    setup->mWidth = 4;
    setup->x38_ = 0;
    setup->x3c_ = 30;
    setup->x40_ = 6;
    setup->mColor = 4;
    setup->mShown = 1;
    setup->mHasStamina = 0;
    setup->mStamina = 0;
    setup->x54_ = 0;
    setup->mMaxStamina = 0;
    fn_7F0DCDF4(setup, name);
}

static void EscortEnd(Escort* self) {
    sEscort = NULL;
    VecSet(&lbl_805816FC, self->mBody.mObject->mParts[kPartHips].mMatrix.mRow[3].x, self->mBody.mObject->mParts[kPartHips].mMatrix.mRow[3].y,
           self->mBody.mObject->mParts[kPartHips].mMatrix.mRow[3].z);
    fn_7F27E1C0(&self->mLifeBar);
    TargetEnd(&self->mTarget);
    if (self->mOptions & kEscortOnRadar) {
        RadarRemove(&self->mMark);
    }
    fn_7F10574C(self->mControl.mMap, &self->mWatch);
    if (!ActorIsEndedByLevel(self)) {
        if (self->mScars != NULL) {
            ActorEndNow(self->mScars);
        }
    }
    if (self->mThing.mObject != NULL) {
        ObjectDetach(self->mBody.mObject, self->mThing.mObject);
        fn_7F042AAC(&self->mThing);
    }
    fn_7F042AAC(&self->mBody);
    fn_7F023E10(&self->mControl);
    if (self->mGear != NULL) {
        ActorEndIfAlive(self->mGear);
    }
}

static void EscortInitTargets(Escort* self);

/* The option "H", as in Game/Walker.c */
enum { kHairMeryl = 1, kHairMeryl2 = 2, kHairNone = 3, kHairOtacon = 4 };

/* Returns 0 when an option is missing. */
static s32 EscortInit(Escort* self, s32 name, s32 map) {
    s32 model, motions;
    s32 i;

    self->mName = name;
    self->mOptions = ScriptNumber('s', 0);
    if (ScriptFind('f') != NULL) {
        self->mOptions |= kEscortOptionF;
        self->x2090_ = ScriptNextNumber();
    }
    fn_7F022FB4(&self->mControl, name, map, 0);
    fn_7F024034(&self->mControl);
    fn_7F023F7C(&self->mControl, 500, 496, 500);
    fn_7F023FCC(&self->mControl);
    fn_7F023FEC(&self->mControl);
    self->mControl.x30_ = 4;
    self->mControl.xb4_ |= 0x10;
    if (ScriptFind('z') != NULL) {
        self->mControl.mFlags |= 1;
    }
    if (ScriptFind('l') != NULL) {
        self->mLife = ScriptNextNumber();
        if (ScriptFind('o') == NULL) {
            LifeBarSetup setup;

            if (ScriptFind('u') == NULL) {
                EscortInitLifeBar(self, &setup, "Meryl");
            } else {
                EscortInitLifeBar(self, &setup, "Otacon");
            }
        }
        self->mFullLife = self->mLife;
        self->mAwake = self->mLife;
        self->mSteady = self->mLife;
    }
    if (ScriptFind('k') != NULL) {
        model = ScriptNextNumber();
    } else {
        return 0;
    }
    if (ScriptFind('m') != NULL) {
        motions = ScriptNextNumber();
    } else {
        return 0;
    }
    self->mWalkMotion = 1;
    if (ScriptFind('n') != NULL) {
        self->mWalkMotion = ScriptNextNumber();
        self->mDieMotion = ScriptNextNumber();
        self->mHurtMotions[0] = self->mDieMotion;
        if (ScriptMore() != NULL) {
            self->mHurtMotions[1] = ScriptNextNumber();
        }
        if (ScriptMore() != NULL) {
            self->mHurtMotions[2] = ScriptNextNumber();
        }
        if (ScriptMore() != NULL) {
            self->mHurtMotions[3] = ScriptNextNumber();
        }
        if (ScriptMore() != NULL) {
            self->mHurtMotions[4] = ScriptNextNumber();
        }
        if (ScriptMore() != NULL) {
            self->mHurtMotions[5] = ScriptNextNumber();
        }
        if (ScriptMore() != NULL) {
            self->mHurtMotions[6] = ScriptNextNumber();
        } else {
            self->mHurtMotions[6] = self->mHurtMotions[1];
        }
        if (ScriptMore() != NULL) {
            self->mFallMotion = ScriptNextNumber();
        }
        if (ScriptMore() != NULL) {
            self->mLieMotion = ScriptNextNumber();
        }
        if (ScriptMore() != NULL) {
            self->mGetUpMotion = ScriptNextNumber();
        }
        if (ScriptMore() != NULL) {
            self->mFallShotMotion = ScriptNextNumber();
        }
        if (ScriptMore() != NULL) {
            self->mLieShotMotion = ScriptNextNumber();
        }
        if (ScriptMore() != NULL) {
            self->mGetUpShotMotion = ScriptNextNumber();
        }
    } else {
        return 0;
    }
    self->mStart = 0;
    if (ScriptFind('r') != NULL) {
        self->mPatrol = ScriptNextNumber();
        if (ScriptMore() != NULL) {
            self->mStart = ScriptNextNumber();
        }
        fn_7F12FFA8(&self->mWay, self->mPatrol, self->mStart);
        EscortReadPoint(&self->mWay);
    } else {
        return 0;
    }
    self->mControl.mPosition = self->mWay.mPoints[self->mStart];
    self->mGoal.mAt = self->mControl.mPosition;
    self->mControl.mTurn.y = self->mControl.mRotation.y = self->mWay.mYaws[self->mStart];
    self->mTests = ScriptNumber('d', 0);
    fn_7F04272C(&self->mBody, model, 0x1000122);
    if (ScriptFind('i') != NULL) {
        s32 thing = ScriptNextNumber();

        self->mThingPart = ScriptNextNumber();
        self->mThingAt.x = ScriptNextNumber();
        self->mThingAt.y = ScriptNextNumber();
        self->mThingAt.z = ScriptNextNumber();
        fn_7F04272C(&self->mThing, thing, 0x12);
        fn_7F042B20(&self->mThing, &self->mLight);
        ObjectAttach(self->mBody.mObject, self->mThing.mObject);
    } else {
        self->mThing.mObject = NULL;
    }
    fn_7F023E5C(&self->mControl, &self->mBody);
    fn_7F042B6C(&self->mBody, &self->mControl.mStep);
    fn_7F042C2C(&self->mBody, 0, motions, 0x20000);
    fn_7F042C94(&self->mBody, 0, self->mWay.mCommands[self->mStart], 0, 0xFFFFF, 0);
    fn_7F042B20(&self->mBody, &self->mLight);
    fn_7F04291C(&self->mBody);
    fn_7F023EA8(&self->mControl);
    self->mControl.mPosition.y += self->mBody.mMotion->mHeight;
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    TransformToObject(self->mBody.mObject);
    self->mState = kEscortWaits;
    ActorEndOn(self, name);
    if (self->mOptions & kEscortOnRadar) {
        RadarAdd(&self->mMark, &self->mControl.mPosition, 3, self->mControl.mMapBit);
        self->mMark.mWidth = 0x400;
        if (self->mOptions & kEscortMark4) {
            self->mMark.xa_ = 4;
        } else if (self->mOptions & kEscortMark5) {
            self->mMark.xa_ = 5;
            self->mMark.mWidth = 0x200;
            self->mMark.mFlags |= 8;
            self->mMark.mLength = 3000.0f;
        } else {
            self->mMark.xa_ = 1;
        }
        fn_7F03C1DC(&self->mMark, 3000.0f, -3000.0f);
    }
    self->mPointScriptCount = 0;
    if (ScriptFind('p') != NULL) {
        for (self->mPointScriptCount = 0; self->mPointScriptCount < kPointScripts; self->mPointScriptCount++) {
            if (ScriptMore() == NULL) {
                break;
            }
            self->mPointScripts[self->mPointScriptCount] = ScriptNextNumber();
            self->mPointNumbers[self->mPointScriptCount] = ScriptNextNumber();
        }
    }
    self->mDieScript = ScriptNumber('x', 0);
    self->mHurtScript = ScriptNumber('a', 0);
    self->mUpScript = ScriptNumber('t', 0);
    self->mTellScript = ScriptNumber('h', 0);
    self->mCameraScript = ScriptNumber('c', 0);
    EscortInitTargets(self);
    self->mVoiceCount = 0;
    self->mDieVoice = 0;
    if (ScriptFind('v') != NULL) {
        self->mDieVoice = ScriptNextNumber();
        for (i = 0; i < kEscortVoices; i++) {
            if (ScriptMore() == NULL) {
                break;
            }
            self->mVoices[i] = ScriptNextNumber();
            self->mVoiceCount = i + 1;
        }
    }
    self->mGear = NULL;
    if (ScriptFind('q') != NULL) {
        self->mGear = WalkerGear(&self->mBody, ScriptNextNumber());
    }
    if (ScriptFind('H') != NULL) {
        switch (ScriptNextNumber()) {
        case kHairMeryl:
            ActorLink(self, HairNew(0x3BF8E, 0x2916F0, 14, &self->mBody, &lbl_7F493220, &gNoAngles, 0, 0, 0xF6172D, 1.5f));
            break;
        case kHairMeryl2:
            ActorLink(self, HairNew(0x3BF8E, 0x79F80D, 14, &self->mBody, &lbl_7F493220, &gNoAngles, 0, 0, 0xF6172D, 1.5f));
            break;
        case kHairNone:
            break;
        case kHairOtacon:
            ActorLink(self, HairNew(0xFBF96F, 0x29275E, 10, &self->mBody, &lbl_7F493220, &gNoAngles, 0, 0, 0xD61834, 1.6f));
            break;
        case 8:
            ActorLink(self, HairNew(0xC72CB4, 0x480647, 7, &self->mBody, &lbl_7F493220, &gNoAngles, 0, 0, 0x3ABD31, 1.2f));
            ActorLink(self, HairNew(0xC72CB4, 0xEF0941, 4, &self->mBody, &lbl_7F493220, &gNoAngles, 0, 0, 0x3ABD31, 1.3f));
            break;
        case 16:
            ActorLink(self, HairNew(0xC72CB4, 0x480647, 7, &self->mBody, &lbl_7F493220, &gNoAngles, 0, 0, 0x3ABD31, 1.2f));
            break;
        case 32:
            ActorLink(self, HairNew(0xC6708C, 0x731910, 17, &self->mBody, &lbl_7F493220, &gNoAngles, 0, 0, 0xFAB74F, 1.0f));
            break;
        case 64:
            ActorLink(self, HairNew(0xC6708C, 0x731910, 17, &self->mBody, &lbl_7F493220, &gNoAngles, 0, 0, 0xFAB74F, 1.0f));
            ActorLink(self, HairNew(0x1EA9C7, 0xE346C1, 0, &self->mBody, &lbl_7F493220, &gNoAngles, 0, 0, 0xFAB74F, 1.4f));
            break;
        }
    }
    switch (self->mBody.mObject->mModel->mResource) {
    case 0xF38941:
    case 0x40A37B:
        ObjectSimplifyWeights(self->mBody.mObject);
        break;
    }
    ActorLink(self, self->mMarks = fn_7F22DD68(&self->mBody.mObject->mParts[kPartHead], &self->mTarget, &self->mControl));
    self->mSplashes = ScriptNumber('S', 0);
    if (self->mSplashes != 0) {
        ActorLink(self, fn_7F1F6378(&self->mBody, &self->mControl));
    }
    if (ScriptFind('b') != NULL) {
        s32 scars = ScriptNextNumber();

        self->mScars = fn_7F2D8CF0(self->mBody.mObject, scars);
    } else {
        self->mScars = NULL;
    }
    self->mIsQuiet = ScriptNumber('g', 0);
    self->mFallTime = 0;
    self->mDiesFalling = 0;
    return 1;
}

static void EscortInitParts(Escort* self);

static void EscortInitTargets(Escort* self) {
    Vec4 size = {500.0f, 1000.0f, 500.0f, 1.0f};
    Vec4 offset = {0.0f, 0.0f, 150.0f, 1.0f};

    gCurrentMap = self->mControl.mMapBit;
    TargetInit(&self->mTarget, 0x2024011, gCurrentMap, 3, &size, &offset);
    TargetSetFunc(&self->mTarget, EscortHit, self);
    TargetSetKind(&self->mTarget, 0);
    TargetSetDamage(&self->mTarget, &self->mDamage, 1, 5, 3, 3, &lbl_7F493220);
    TargetAdd(&self->mTarget);
    self->mTarget.mName = 1;
    EscortInitParts(self);
    TargetAddParts(&self->mTarget, self->mParts, kEscortParts, 0);
}

/* A box around each part of the body */
static void EscortInitParts(Escort* self) {
    s32 map = self->mControl.mMapBit;
    s32 i;

    for (i = 0; i < kEscortParts; i++) {
        ObjectPart* part = &self->mBody.mObject->mParts[i];
        Vec4 size, offset;

        size.x = (part->mMax.x - part->mMin.x) / 2.0f;
        size.y = (part->mMax.y - part->mMin.y) / 2.0f;
        size.z = (part->mMax.z - part->mMin.z) / 2.0f;
        offset.x = size.x + part->mMin.x;
        offset.y = size.y + part->mMin.y;
        offset.z = size.z + part->mMin.z;
        TargetInit(&self->mParts[i], 0x2004011, map, 3, &size, &offset);
        TargetSetFunc(&self->mParts[i], EscortHit, self);
        TargetSetKind(&self->mParts[i], 0);
        self->mParts[i].mName = i;
    }
}

void* NewEscort(s32 name, s32 map) {
    Escort* self = ActorNew(6, 0x4000, sizeof(Escort), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)EscortUpdate, (ActorFunc)EscortEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (EscortInit(self, name, map) == 0) {
            ActorEnd(self);
            return NULL;
        }
        if (gState->x15b0_ == 20) {
            Vec4 at;

            at.x = 0.0f;
            at.y = -30.0f;
            at.z = 130.0f;
            at.w = 1.0f;
            fn_7F2C5C9C(self, 0x69F7B4, &self->mBody, kPartHead, &at, 0x7C, 0);
        }
    }
    return self;
}
