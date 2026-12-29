#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/BoxWatch.h"
#include "Game/Control.h"
#include "Game/GameTask.h"
#include "Game/Map.h"
#include "Game/MapBoxes.h"
#include "Game/MotionStream.h"
#include "Game/Radar.h"

/* A figure that a script puts somewhere and moves by messages: "locker_cp" is the file of its motions unless the script names another. */

enum {                              /* PutFigure.mOptions, option 's' and what the other options add */
    kPutStands = 1,                 /* its steps don't count */
    kPutFalls = 2,                  /* no ground below; always set */
    kPutNoWalls = 4,                /* the same */
    kPutStops = 8,                  /* stands still from the start (and its steps don't count) */
    kPutStaysPut = 0x10,            /* each motion begins where it was put */
    kPutAtOnce = 0x20,              /* motions change without going over into each other */
    kPutUnlit = 0x40,
    kPutHidden = 0x80,              /* from the start */
    kPutModel100 = 0x100,           /* goes into the flags of its model */
    kPutPosed = 0x400,              /* takes its pose from the stream mPose */
    kPutOnRadar = 0x800,
    kPutModel200 = 0x1000,          /* as kPutModel100 */
    kPutTall = 0x2000               /* its motions are ten times as high */
};

enum {                              /* PutFigure.mState */
    kFigureOnce = 1,                /* plays mOnce, then goes back to mNumber */
    kFigureHasMore = 2,             /* mMore is there */
    kFigureReturns = 4,             /* goes back to where it was put after mOnce */
    kFigureWaits = 8                /* only for the end of its motion */
};

typedef struct PutFigure {
    Actor mActor;                   /* 0x000 */
    Control mControl;               /* 0x030 */
    BoxWatch mWatch;                /* 0x110 */
    u8 x1b8_[8];
    Body mBody;                     /* 0x1C0 */
    Body mMore;                     /* 0x1EC  something that hangs on it */
    Lighting mLighting;             /* 0x218 */
    Vec4 mStart;                    /* 0x298 */
    s32 mName;                      /* 0x2A8 */
    s32 mNumber;                    /* 0x2AC  its motion, */
    s32 mOnce;                      /* 0x2B0  and one that is played in between */
    s16 mOptions;                   /* 0x2B4 */
    s16 mState;                     /* 0x2B6 */
    s32 mScript;                    /* 0x2B8  called when mOnce is over, 0: none */
    s32 mPose;                      /* 0x2BC */
    void* mLights;                  /* 0x2C0  its map's */
    RadarMark mRadar;               /* 0x2C4 */
    s32 mTime;                      /* 0x2E8 */
    s32 mModel;                     /* 0x2EC */
    s32 x2f0_;                      /* 0x2F0  option 't' */
    u8 x2f4_[0xC];
} PutFigure;
CHECK_SIZEOF(PutFigure, 0x300);
CHECK_OFFSETOF(PutFigure, mBody, 0x1C0);
CHECK_OFFSETOF(PutFigure, mStart, 0x298);
CHECK_OFFSETOF(PutFigure, mRadar, 0x2C4);

/* Stands as high as its motion says above "from". */
#define STAND_ABOVE(self, y, from)                                          \
    if ((self)->mOptions & kPutTall) {                                      \
        y = from + 10.0f * (self)->mBody.mMotion->mHeight;                  \
    } else {                                                                \
        y = from + (self)->mBody.mMotion->mHeight;                          \
    }

#define TO_START(self)                                                      \
    (self)->mControl.mPosition = (self)->mStart;                            \
    STAND_ABOVE(self, (self)->mControl.mPosition.y, (self)->mStart.y)

#define HIDE(self)                                                          \
    if ((self)->mBody.mShadow != NULL) {                                    \
        (self)->mBody.mShadow->mFlags |= 0x300;                             \
    } else {                                                                \
        (self)->mBody.mObject->mFlags |= 0x3000;                            \
    }                                                                       \
    if ((self)->mState & kFigureHasMore) {                                  \
        (self)->mMore.mObject->mFlags |= 0x3000;                            \
    }

/* Its motion stands still. */
static void PutFigureStop(PutFigure* self) {
    self->mBody.mMotion->mLayers->mFlags |= 2;
    self->mOptions |= kPutStops;
}

static void PutFigureGoOn(PutFigure* self) {
    self->mBody.mMotion->mLayers->mFlags &= ~2;
    self->mOptions &= ~kPutStops;
}

static void PutFigurePlay(PutFigure* self, s32 number) {
    s32 frames = 30;

    if (self->mOptions & kPutAtOnce) {
        frames = 0;
    }
    if (self->mBody.mMotion->mLayers->mNumber != number) {
        fn_7F042C94(&self->mBody, 0, number, 0, 0xFFFFF, frames);
    }
    if (self->mOptions & kPutStaysPut) {
        TO_START(self)
    }
}

/* The same, but from its beginning if it plays already. */
static void PutFigurePlayAgain(PutFigure* self, s32 number) {
    s32 frames = 30;

    if (self->mOptions & kPutAtOnce) {
        frames = 0;
    }
    fn_7F042C94(&self->mBody, 0, number, 0, 0xFFFFF, frames);
    if (self->mOptions & kPutStaysPut) {
        TO_START(self)
    }
}

static void PutFigureShow(PutFigure* self) {
    if (self->mBody.mShadow != NULL) {
        self->mBody.mShadow->mFlags &= ~0x300;
    } else {
        self->mBody.mObject->mFlags &= ~0x3000;
    }
    if (self->mState & kFigureHasMore) {
        self->mMore.mObject->mFlags &= ~0x3000;
    }
    if (self->mOptions & kPutOnRadar) {
        self->mRadar.mFlags |= 1;
    }
}

static void PutFigureMessages(PutFigure* self) {
    Message* message;
    s32 count, motions;

    count = self->mControl.mMessageCount;
    message = self->mControl.mMessages;
    motions = self->mBody.mMotion->mFile->mCount;

    for (; count-- > 0; message++) {
        s32* words = message->mWords;

        switch (words[0]) {
        case 1:
            self->mOnce = words[1];
            self->mState &= ~kFigureOnce;
            PutFigureGoOn(self);
            PutFigurePlay(self, self->mOnce);
            PutFigureShow(self);
            break;
        case 2:
            self->mNumber++;
            if (self->mNumber >= motions) {
                self->mNumber = 0;
            }
            self->mState &= ~kFigureOnce;
            PutFigureGoOn(self);
            PutFigurePlay(self, self->mNumber);
            PutFigureShow(self);
            break;
        case 3:
            self->mNumber--;
            self->mState &= ~kFigureOnce;
            PutFigureGoOn(self);
            if (self->mNumber < 0) {
                self->mNumber = motions - 1;
            }
            PutFigurePlay(self, self->mNumber);
            PutFigureShow(self);
            break;
        case 10:
            self->mNumber = words[1];
            break;
        case 4:
            TO_START(self)
            break;
        case 5:
            self->mControl.mTurn.y = words[1] & 0xFFF;
            break;
        case 6:
            self->mOnce = words[1];
            self->mState |= kFigureOnce;
            PutFigureGoOn(self);
            PutFigurePlayAgain(self, self->mOnce);
            PutFigureShow(self);
            break;
        case 11:
            self->mOnce = words[1];
            self->mState &= ~kFigureOnce;
            self->mState |= kFigureWaits;
            PutFigureGoOn(self);
            PutFigurePlayAgain(self, self->mOnce);
            PutFigureShow(self);
            break;
        case 7:
            HIDE(self)
            if (self->mOptions & kPutOnRadar) {
                self->mRadar.mFlags &= ~1;
            }
            break;
        case 8:
            if (self->mBody.mShadow != NULL) {
                self->mBody.mShadow->mFlags &= ~0x300;
            } else {
                PutFigureShow(self);
            }
            if (self->mState & kFigureHasMore) {
                self->mMore.mObject->mFlags &= ~0x3000;
            }
            if (self->mOptions & kPutOnRadar) {
                self->mRadar.mFlags |= 1;
            }
            break;
        case 9:
            self->mOnce = words[1];
            self->mState |= kFigureOnce;
            self->mState |= kFigureReturns;
            PutFigureGoOn(self);
            PutFigurePlay(self, self->mOnce);
            PutFigureShow(self);
            break;
        case 12:
            ActorEnd(self);
            break;
        }
    }
}

static void PutFigureUpdate(PutFigure* self) {
    Body* body = &self->mBody;
    Control* control = &self->mControl;

    if (self->mOptions & kPutStands || self->mOptions & kPutStops) {
        self->mControl.mStep.z = self->mControl.mStep.x = 0.0f;
    }
    fn_7F023170(&self->mControl);
    if (!(self->mOptions & kPutUnlit)) {
        LightsAt(&self->mControl.mPosition, &self->mLighting, NULL);
    }
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    fn_7F0427FC(body);
    MotionSetSounds(self->mBody.mMotion, self->mControl.mMapBit, 1, 0xFFFF, 0xFFFF);
    if (self->mOptions & kPutPosed) {
        StreamedPoseApply(self->mPose, (PosedFigure*)self->mBody.mShadow);
    }
    if (self->mOptions & kPutFalls) {
        STAND_ABOVE(self, self->mControl.mPosition.y, self->mStart.y)
    } else if (control->mFound != 0) {
        control->mStep.y = 0.0f;
        STAND_ABOVE(self, control->mPosition.y, control->mGround)
        fn_7F023FB4(control, 500.0f, control->mGround);
    } else {
        control->mStep.y -= 16.0f;
    }
    if (self->mOptions & kPutTall) {
        self->mControl.mHeight = 10.0f * self->mBody.mMotion->mHeight;
    } else {
        self->mControl.mHeight = self->mBody.mMotion->mHeight;
    }
    if (self->mState & (kFigureOnce | kFigureWaits) && body->mMotion->mLayers->mFlags & 4) {
        if (self->mState & kFigureOnce) {
            PutFigureStop(self);
        }
        if (self->mState & kFigureReturns) {
            self->mState &= ~kFigureReturns;
            TO_START(self)
        }
        if (self->mScript != 0) {
            GameScriptCallInPlay(self->mScript, NULL);
        }
        self->mState &= ~kFigureOnce;
        self->mState &= ~kFigureWaits;
    }
    if (body->mMotion->mLayers->mFlags & 1) {
        PutFigurePlay(self, self->mNumber);
    }
    self->mTime++;
    PutFigureMessages(self);
}

static void PutFigureEnd(PutFigure* self) {
    fn_7F10574C(self->mControl.mMap, &self->mWatch);
    if (self->mState & kFigureHasMore) {
        ObjectDetach(self->mBody.mObject, self->mMore.mObject);
        fn_7F042AAC(&self->mMore);
    }
    fn_7F042AAC(&self->mBody);
    if (self->mOptions & kPutOnRadar) {
        RadarRemove(&self->mRadar);
    }
    fn_7F023E10(&self->mControl);
}

/* "k" the model, "m" the file of its motions, "n" the first of them, "p" where, "a" added to that, "x", "d" its turn, "i" a model that
 * hangs on it and on which part, "e" another model that it is told of, "f" the stream of its pose, "C" what is called after a motion */
static s32 PutFigureInit(void* actor, s32 name, u32 maps) {
    s32 numbers[4];
    Vec4 offset;
    s32 part = -1;
    s32 flags2 = 0;
    s32 map = maps;
    PutFigure* self = actor;
    s32 model, motions, other, hasOther, more, flags;

    self->mName = name;
    self->mLights = MapOfBits(map)->mLights;
    self->mOptions = ScriptNumber('s', 0);
    self->mOptions |= kPutFalls | kPutNoWalls;
    if (ScriptFind('f') != NULL) {
        self->mOptions |= kPutPosed;
        self->mPose = ScriptNextNumber();
    }
    if (ScriptFind('t') != NULL) {
        self->x2f0_ = ScriptNextNumber();
    } else {
        self->x2f0_ = 0;
    }
    self->mState = 0;
    fn_7F022FB4(&self->mControl, name, map, 0);
    fn_7F024034(&self->mControl);
    fn_7F023FEC(&self->mControl);
    self->mControl.x9c_ |= 0x10;
    self->mControl.xb4_ |= 0x10;
    if (self->mOptions & kPutNoWalls) {
        self->mControl.mFlags |= 1;
    }
    if (self->mOptions & kPutFalls) {
        self->mControl.mFlags |= 2;
    }
    self->mControl.mTurn.y = ScriptNumber('d', 0);
    self->mControl.mTurn.x = ScriptNumber('x', 0);
    self->mControl.mRotation.x = self->mControl.mTurn.x;
    self->mControl.mRotation.y = self->mControl.mTurn.y;
    self->mControl.mRotation.z = 0;
    if (ScriptFind('p') != NULL) {
        ScriptInts(ScriptMore(), numbers);
        IntsToVec4(numbers, &self->mControl.mPosition);
    } else {
        self->mControl.mPosition = lbl_7F493220;
    }
    if (ScriptFind('a') != NULL) {
        ScriptInts(ScriptMore(), numbers);
        IntsToVec4(numbers, &offset);
    } else {
        offset = lbl_7F493220;
    }
    self->mStart = self->mControl.mPosition;
    fn_7F023EA8(&self->mControl);
    if (ScriptFind('k') == NULL) {
        model = NameHash("sna_def");
    } else {
        model = ScriptNextNumber();
    }
    self->mModel = model;
    if (ScriptFind('e') == NULL) {
        other = -1;
        hasOther = 0;
    } else {
        other = ScriptNextNumber();
        hasOther = 1;
    }
    if (ScriptFind('m') == NULL) {
        motions = NameHash("locker_cp");
    } else {
        motions = ScriptNextNumber();
    }
    self->mNumber = 0;
    if (ScriptFind('n') != NULL) {
        self->mNumber = ScriptNextNumber();
    }
    self->mOnce = 0;
    more = -1;
    if (ScriptFind('i') != NULL) {
        more = ScriptNextNumber();
        part = ScriptNextNumber();
    }
    flags = self->mOptions & kPutUnlit ? 0x29 : 0x22;
    if (self->mOptions & kPutModel100) {
        flags |= 0x100;
        flags2 |= 0x10;
    }
    if (self->mOptions & kPutModel200) {
        flags |= 0x200;
        flags2 |= 0x20;
    }
    if (hasOther) {
        fn_7F04272C(&self->mBody, model, flags);
        self->mBody.mObject->mFlags |= 0x3000;
        BodyNothing(&self->mBody, other, flags2);
    } else {
        fn_7F04272C(&self->mBody, model, flags);
    }
    if (more != -1) {
        self->mState |= kFigureHasMore;
        fn_7F04272C(&self->mMore, more, 0x12);
        fn_7F042B74(&self->mMore, &self->mBody, part);
        if (!(self->mOptions & kPutUnlit)) {
            fn_7F042B20(&self->mMore, &self->mLighting);
        }
        ObjectAttach(self->mBody.mObject, self->mMore.mObject);
    }
    if (self->mOptions & kPutHidden) {
        HIDE(self)
    }
    if (ScriptFind('C') != NULL) {
        self->mScript = ScriptNextNumber();
    }
    fn_7F023E5C(&self->mControl, &self->mBody);
    fn_7F042B6C(&self->mBody, &self->mControl.mStep);
    fn_7F042C2C(&self->mBody, 0, motions, 0x20000);
    fn_7F042C94(&self->mBody, 0, self->mNumber, 0, 0xFFFFF, 0);
    fn_7F04291C(&self->mBody);
    STAND_ABOVE(self, self->mControl.mPosition.y, self->mStart.y)
    self->mControl.mPosition.x += offset.x;
    self->mControl.mPosition.y += offset.y;
    self->mControl.mPosition.z += offset.z;
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    fn_7F0429C4(&self->mBody);
    if (!(self->mOptions & kPutUnlit)) {
        fn_7F042B20(&self->mBody, &self->mLighting);
    }
    if (more != -1) {
        ObjectUseTextures(self->mMore.mObject, map);
        if (!(self->mOptions & kPutUnlit)) {
            fn_7F042B20(&self->mMore, &self->mLighting);
        }
    }
    if (self->mOptions & kPutStops) {
        PutFigureStop(self);
    }
    if (self->mOptions & kPutOnRadar) {
        RadarAdd(&self->mRadar, &self->mControl.mPosition, 1, self->mControl.mMapBit);
        self->mRadar.xa_ = 0;
        fn_7F03C1DC(&self->mRadar, 3000.0f, -3000.0f);
    }
    return 1;
}

void* NewPutFigure(s32 name, s32 map) {
    PutFigure* self = ActorNew(6, 0x4000, sizeof(PutFigure), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)PutFigureUpdate, (ActorFunc)PutFigureEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (PutFigureInit(self, name, map) == 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
