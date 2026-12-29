#include "Engine/ObjectFlags.h"
#include "Engine/System.h"
#include "Game/SceneFx.h"

/* Makes somebody's body transparent in a cutscene, and back. */
typedef struct SceneBodyFade {
    Actor mActor;                   /* 0x00 */
    Body* mBody;                    /* 0x30 */
    s32 mFrom, mTo;                 /* 0x34  0 to 255 */
    s32 mNow;                       /* 0x3C */
    s32 mTime;                      /* 0x40  300 a second */
    s32 mLength;                    /* 0x44 */
    s32 mBefore;                    /* 0x48  its alpha before */
} SceneBodyFade;
CHECK_SIZEOF(SceneBodyFade, 0x4C);


static void SceneBodyFadeUpdate(SceneBodyFade* self) {
    if (self->mTime != self->mLength) {
        self->mTime++;
        self->mTime += (gFrameTicks + 1) * 5;
        if (self->mTime > self->mLength) {
            self->mTime = self->mLength;
        }
        FadeValue(&self->mNow, self->mFrom, self->mTo, self->mTime, self->mLength);
        self->mBody->mObject->mColor.a = self->mNow;
    }
}

static void SceneBodyFadeEnd(SceneBodyFade* self) {
    self->mBody->mObject->mColor.a = self->mBefore;
}

static void SceneBodyFadeBegin(SceneBodyFade* self, s32 from, s32 to, s32 length) {
    if (length == 0) {
        length = 1;
    }
    self->mFrom = from;
    self->mTo = to;
    self->mLength = length;
    self->mTime = 0;
}

/* 2: value: 2, the new alpha (0 to 127), the time it takes */
static s32 SceneBodyFadeMessage(SceneBodyFade* self, s32 message, s32 value) {
    s32* words = (s32*)value;

    switch (message) {
    case 2: {
        f32 part = self->mTime / self->mLength;     /* the division of integers is the game's */
        s32 to = words[1];

        to *= 2;
        if (to > 255) {
            to = 255;
        }
        SceneBodyFadeBegin(self, self->mFrom + (s32)(part * (self->mTo - self->mFrom)), to, words[2]);
        break;
    }
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static s32 SceneBodyFadeInit(SceneBodyFade* self, Body* body) {
    self->mBody = body;
    self->mNow = 255;
    self->mFrom = 255;
    self->mTo = 255;
    self->mLength = 0;
    self->mTime = 0;
    self->mBefore = self->mBody->mObject->mColor.a;
    ObjectAddFlags(self->mBody->mObject, 0x10400000, 0);
    return 0;
}

void* NewSceneBodyFade(Body* body) {
    SceneBodyFade* self = ActorNew(6, 0x2000, sizeof(SceneBodyFade), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneBodyFadeUpdate, (ActorFunc)SceneBodyFadeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SceneBodyFadeInit(self, body) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneBodyFadeMessage);
    }
    return self;
}
