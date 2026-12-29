#include "Game/Wind.h"
#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/VectorWork.h"
#include "Game/EffectTools.h"
#include "Sdk/MTX.h"

/* A stage's wind: it wavers about its direction, and now and then a gust turns it all the way round. */

enum { kWindOff = 0, kWindOn = 1, kWindLeft = 2 };

typedef struct Wind {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    s32 mScript;                    /* 0x34 */
    s32 mState;                     /* 0x38 */
    Vec4 mNow;                      /* 0x3C  angles, as all below that aren't said to be ways */
    Vec4 mGoal;                     /* 0x4C */
    Vec4 mWay;                      /* 0x5C  before it is turned; -y is its strength */
    u8 x6c_[4];
    Vec4 mAngles;                   /* 0x70 */
    Vec4 mSwing;                    /* 0x80  of a gust, only y */
    Vec4 mWaver;                    /* 0x90 */
    Vec4 mCalmWay;                  /* 0xA0 */
    f32 mGust;                      /* 0xB0 */
    f32 mRange;                     /* 0xB4 */
    f32 mChance;                    /* 0xB8 */
    f32 mTime;                      /* 0xBC  of the gust that is left */
    f32 mLength;                    /* 0xC0 */
    s32 mWaverTime;                 /* 0xC4 */
    s32 mIsGust;                    /* 0xC8 */
    s32 mPhase;                     /* 0xCC  of the wavering or of the gust */
    f32 mTurn;                      /* 0xD0  a frame, in a gust */
    s32 mFrame;                     /* 0xD4 */
} Wind;
CHECK_SIZEOF(Wind, 0xD8);

#define PI 3.1415937f
#define kGustEnds 90.0f             /* so many frames before its end a gust gets weaker */

static void WindRead(Wind* self) {
    s32 angles[4];

    self->mCalmWay = lbl_7F493220;
    if (ScriptFind('i') != NULL) {
        self->mCalmWay.x = 0.0f;
        self->mCalmWay.y = -(f32)ScriptNextNumber();
        self->mCalmWay.z = 0.0f;
        self->mCalmWay.w = 0.0f;
    }
    self->mGust = 0.0f;
    if (ScriptFind('j') != NULL) {
        self->mGust = ScriptNextNumber();
    }
    self->mAngles = lbl_7F493220;
    if (ScriptFind('r') != NULL) {
        ScriptNextVector(angles);
        self->mAngles.x = angles[0] & 0xFFF;
        self->mAngles.y = angles[1] & 0xFFF;
        self->mAngles.z = angles[2] & 0xFFF;
    }
    self->mRange = 0.0f;
    if (ScriptFind('a') != NULL) {
        self->mRange = ScriptNextNumber();
    }
    self->mChance = 100.0f;
    if (ScriptFind('b') != NULL) {
        self->mChance = 1.0f / ScriptNextNumber();
    }
    self->mLength = 100.0f;
    if (ScriptFind('c') != NULL) {
        self->mLength = ScriptNextNumber();
    }
}

/* returns 1 when a gust begins */
static s32 WindWaver(Wind* self) {
    switch (self->mPhase) {
    case 0:
        self->mWaverTime = 30;
        self->mWaver.x = self->mRange * RandomBothWays();
        self->mWaver.y = self->mRange * RandomBothWays();
        self->mWaver.z = self->mRange * RandomBothWays();
        self->mPhase = 1;
        break;
    case 1:
        self->mWaverTime--;
        if (self->mWaverTime < 0) {
            self->mPhase = 0;
        }
        break;
    }
    PSVEC4Scale(&self->mWaver, &self->mWaver, 0.99f);
    PSVEC4Add(&self->mAngles, &self->mWaver, &self->mGoal);
    self->mWay = self->mCalmWay;
    if (Random01() < self->mChance) {
        self->mTime = kGustEnds + (0.5f * self->mLength + 0.5f * (self->mLength * Random01()));
        /* the game's mistake: without a sign, half of the time it is 4294967296 more */
        self->mSwing.y = self->mAngles.y + ((u32)Random() % 1024 - 512);
        self->mPhase = 0;
        self->mTurn = 0.125f * ((u32)Random() % 32 + 4);
        if (Random() & 1) {
            self->mTurn *= -1.0f;
        }
        return 1;
    }
    return 0;
}

/* returns 0 when the gust is over */
static s32 WindGust(Wind* self) {
    Vec4 way = lbl_7F493220;

    self->mTime -= 1.0f;
    switch (self->mPhase) {
    case 0:
        lbl_80575904 = 1;
        way.y = -self->mGust;
        self->mSwing.y += self->mTurn;
        if (self->mTime <= kGustEnds) {
            self->mPhase = 1;
        }
        break;
    case 1:
        lbl_80575904 = 1;
        way.y = -self->mGust * self->mTime / kGustEnds;
        self->mSwing.y += self->mTurn;
        if (self->mTime <= 0.0f) {
            self->mPhase = 0;
            return 0;
        }
        break;
    }
    PSVEC4Add(&self->mAngles, &self->mSwing, &self->mGoal);
    PSVEC4Add(&way, &self->mCalmWay, &self->mWay);
    return 1;
}

static void WindUpdate(Wind* self) {
    Message* message;
    Angles goal;
    f32 wave, strength, part;
    s32 count = MessagesFor(self->mName, &message);

    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 0:
            self->mState = kWindOff;
            break;
        case 2:
            self->mState = kWindLeft;
            break;
        case 1:
        default:
            self->mState = kWindOn;
            break;
        }
        message--;
    }
    if (self->mState == kWindLeft) {
        return;
    }
    if (self->mState == kWindOn) {
        lbl_80575904 = 0;
        switch (self->mIsGust) {
        case 0:
            self->mIsGust = WindWaver(self);
            break;
        case 1:
            self->mIsGust = WindGust(self);
            break;
        }
        PlaceToShorts((f32*)&self->mNow, (s16*)&lbl_7F47ED38);
        PlaceToShorts((f32*)&self->mGoal, (s16*)&goal);
        fn_7F1C6D5C(&lbl_7F47ED38, &goal, 0.9f + 0.1f * (1.0f - lbl_80575D68));
        ShortsToPlace((s16*)&lbl_7F47ED38, (f32*)&self->mNow);
        TransformMake(&lbl_7F493220, &lbl_7F47ED38);
        TransformGet2(&lbl_80575908);
        TransformPoints(&self->mWay, &lbl_7F47ED28, 1);
        lbl_7F47ED40 = (s32)self->mGust;
        wave = 0.5f * (sinf(0.02f * (PI * self->mFrame)) + sinf(0.0090001f * (PI * self->mFrame)));
        wave = wave > 0.0f ? wave : -wave;
        strength = self->mWay.y * wave;
        part = 0.6f * lbl_80575D68 * lbl_80575D68 * lbl_80575D68;
        lbl_80575900 = part * strength + lbl_80575900 * (1.0f - part);
        lbl_80575900 = lbl_80575900 > lbl_7F47ED40 ? lbl_7F47ED40 : lbl_80575900;
        if (lbl_80575900 < 0) {
            lbl_80575900 = -lbl_80575900;
        }
    } else {
        lbl_7F47ED28 = lbl_7F493220;
        lbl_7F47ED38.x = 0;
        lbl_7F47ED38.y = 0;
        lbl_7F47ED38.z = 0;
        lbl_80575900 = 0;
        lbl_7F47ED40 = 1;
        lbl_80575904 = 0;
        lbl_80575908 = kIdentity;
    }
    self->mFrame += 1.0f;
}

static void WindEnd(Wind* self) {
}

static s32 WindInit(Wind* self) {
    Angles angles;

    self->mFrame = 0;
    self->mState = kWindOn;
    WindRead(self);
    gVuVec2 = self->mAngles;
    self->mGoal = gVuVec;
    self->mNow = gVuVec;
    self->mIsGust = 0;
    self->mPhase = 0;
    self->mWaverTime = 0;
    self->mTime = 0.0f;
    PlaceToShorts((f32*)&self->mAngles, (s16*)&angles);
    TransformMake(&lbl_7F493220, &angles);
    TransformPoints(&self->mCalmWay, &lbl_7F47ED28, 1);
    return 0;
}

void* NewWind(s32 name, s32 script) {
    Wind* self = ActorNew(4, kActorNoLowMemory, sizeof(Wind), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WindUpdate, (ActorFunc)WindEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        self->mScript = script;
        if (WindInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
