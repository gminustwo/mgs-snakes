#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/Breath.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/SnakeActor.h"

/* Lets somebody breathe in the cold, a puff (Game/Breath.c) every so many frames. While Snake does certain things his breath goes with
   the motion. */
typedef struct Breather {
    Actor mActor;                   /* 0x00 */
    Vec4 mOffset;                   /* 0x30  his mouth, seen from mPart */
    Body* mBody;                    /* 0x40 */
    s32 mName;                      /* 0x44 */
    s32 mFlags;                     /* 0x48  kBreath.., the puffs look at it */
    s32 mIsOn;                      /* 0x4C */
    s32 mPart;                      /* 0x50 */
    s32 mTime;                      /* 0x54 */
    s32 mInterval;                  /* 0x58 */
    s32 mIsFollowed;                /* 0x5C  1: the puffs stay at the mouth and can be stopped by mPuffName */
    s32 mPuffName;                  /* 0x60 */
    f32 mRound;                     /* 0x64  how far his motion was, 0 to 1 */
} Breather;
CHECK_SIZEOF(Breather, 0x68);

enum { kPuffName = 0x541373 };      /* and the puff's number in the top byte */

static void BreatherUpdate(Breather* self) {
    Message* message;
    s32 isEven = 1;
    s32 count = MessagesFor(self->mName, &message);
    f32 round = 0.0f;

    while (--count >= 0) {
        s32 what = message->mWords[0];

        if (what == 1) {
            fn_7F2C5DC0(self);
        } else if (what == 2) {
            self->mIsOn = 1;
            self->mFlags |= kBreathShown | kBreathStill;
        } else {
            fn_7F2C5DE0(self);
        }
        message++;
    }
    if (self->mIsOn) {
        if (self->mBody->mObject->mFlags & 0x3000) {
            self->mFlags &= ~kBreathShown;
            return;
        }
        self->mFlags |= kBreathShown;
        if (self->mFlags & kBreathOfSnake) {
            if (gState->mLife <= 0) {
                self->mFlags &= ~kBreathShown;
                return;
            }
            if (lbl_80580B64->mActName == 0x42D644 || lbl_80580B64->mActName == 0x407324 || lbl_80580B64->mActName == 0x1E7764
                || lbl_80580B64->mActName == 0xA5D059 || lbl_80580B64->mActName == 0x8CD046) {
                MotionLayer* layer = self->mBody->mMotion->mLayers;

                isEven = 0;
                round = layer->mTime / layer->mLength;
                if (self->mRound < 0.75f && round >= 0.75f) {
                    fn_7F20C798(&self->mBody->mObject->mParts[self->mPart].mMatrix, &self->mOffset, &self->mFlags);
                }
                self->mRound = round;
                self->mTime = 0;
            }
        }
        if (isEven) {
            if (++self->mTime == self->mInterval) {
                if (self->mIsFollowed) {
                    s32 number = BreathNumberTake();

                    self->mPuffName = kPuffName | number << 24;
                    if (NewBreathOf(self->mPuffName, number, &self->mBody->mObject->mParts[self->mPart].mMatrix, &self->mOffset,
                                    &self->mFlags) == NULL) {
                        BreathNumberFree(number);
                    }
                } else {
                    fn_7F20C798(&self->mBody->mObject->mParts[self->mPart].mMatrix, &self->mOffset, &self->mFlags);
                }
                self->mTime = 0;
            }
            self->mRound = 0.0f;
        }
    }
}

static s32 BreatherInit(Breather* self, s32 name, Body* body) {
    s32 offset[3];

    self->mName = name;
    ScriptFind('o');
    self->mPart = ScriptNextNumber();
    ScriptFind('s');
    ScriptNextVector(offset);
    IntsToFloats(offset, &self->mOffset.x, 3);
    self->mInterval = ScriptNumber('i', 0);
    self->mBody = body;
    self->mFlags = 0;
    if (self->mBody == SnakeActorPtr) {
        self->mFlags |= kBreathOfSnake;
    }
    self->mIsOn = 1;
    self->mTime = 0;
    return 0;
}

void* NewBreather(s32 name) {
    Breather* self;
    Body* body;

    ScriptFind('n');
    body = ControlFind(ScriptNextNumber())->mBody;
    self = ActorNew(9, 0x2000, sizeof(Breather), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BreatherUpdate, NULL);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BreatherInit(self, name, body) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mIsFollowed = 0;
        if ((self->mFlags & kBreathOfSnake) && lbl_80580B64 != NULL) {
            ActorLink(lbl_80580B64, self);
        }
    }
    return self;
}

void* fn_7F2C5C9C(void* owner, s32 name, Body* body, s32 part, Vec4* at, s32 r8, s32 r9) {
    Breather* self = ActorNew(9, 0x2000, sizeof(Breather), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BreatherUpdate, NULL);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        self->mPart = part;
        self->mOffset = *at;
        self->mInterval = r8;
        self->mBody = body;
        self->mFlags = r9;
        self->mIsOn = 1;
        self->mTime = 0;
        self->mIsFollowed = 1;
        self->mPuffName = 0;
        ActorLink(owner, self);
    }
    return self;
}

s32* fn_7F2C5D88(void* breath) {
    Breather* self = breath;
    s32* number = NULL;

    if (self != NULL) {
        number = &self->mPuffName;
    }
    return number;
}

void fn_7F2C5DA0(void* breath) {
    Breather* self = breath;

    self->mFlags &= ~kBreathStill;
}

void fn_7F2C5DB0(void* breath) {
    Breather* self = breath;

    self->mFlags |= kBreathStill;
}

void fn_7F2C5DC0(void* breath) {
    Breather* self = breath;

    if (self != NULL) {
        self->mIsOn = 0;
        self->mFlags &= ~kBreathShown;
    }
}

void fn_7F2C5DE0(void* breath) {
    Breather* self = breath;

    if (self != NULL) {
        self->mIsOn = 1;
        self->mFlags &= ~kBreathStill;
        self->mFlags |= kBreathShown;
    }
}
