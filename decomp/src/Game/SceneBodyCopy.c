#include "Engine/GameState.h"
#include "Engine/Light.h"
#include "Engine/ObjectDraw.h"
#include "Engine/System.h"
#include "Game/Control.h"
#include "Game/SceneFx.h"
#include "Game/SceneThings.h"

/* A second model in a cutscene that takes the pose of somebody's body every frame. */
typedef struct SceneBodyCopy {
    Actor mActor;                   /* 0x000 */
    Lighting mLighting;             /* 0x030 */
    Control mControl;               /* 0x0B0 */
    u8 x190_[0xB0];                 /* 0x190  a control's zones and more (a guess) */
    Body mBody;                     /* 0x240 */
    Body* mFrom;                    /* 0x26C */
    s32 mName;                      /* 0x270 */
    s32 mModel;                     /* 0x274 */
    s32 mFadeFrom, mFadeTo;         /* 0x278  its alpha, 0 to 255 */
    s32 mFadeNow;                   /* 0x280 */
    s32 mFadeTime;                  /* 0x284  300 a second */
    s32 mFadeLength;                /* 0x288 */
    u8 x28c_[4];
} SceneBodyCopy;
CHECK_SIZEOF(SceneBodyCopy, 0x290);

static u8 IsLeftOut(s32 model);

static void SceneBodyCopyUpdate(SceneBodyCopy* self) {
    s32 i;
    s32 count;

    PSMTX44Copy(&self->mFrom->mObject->mMatrix, &self->mBody.mObject->mMatrix);
    count = self->mBody.mObject->mPartCount;
    if (count > self->mFrom->mObject->mPartCount) {
        count = self->mFrom->mObject->mPartCount;
    }
    for (i = 0; i < count; i++) {
        PSMTX44Copy(&self->mFrom->mObject->mParts[i].mMatrix, &self->mBody.mObject->mParts[i].mMatrix);
    }
    if (self->mFadeTime != self->mFadeLength) {
        self->mFadeTime++;
        self->mFadeTime += (gFrameTicks + 1) * 5;
        if (self->mFadeTime > self->mFadeLength) {
            self->mFadeTime = self->mFadeLength;
        }
        FadeValue(&self->mFadeNow, self->mFadeFrom, self->mFadeTo, self->mFadeTime, self->mFadeLength);
        self->mBody.mObject->mColor.a = self->mFadeNow;
    }
    LightsAt(&self->mBody.mObject->mMatrix.mRow[3], &self->mLighting, &self->mBody.mObject->mLights);
}

static void SceneBodyCopyEnd(SceneBodyCopy* self) {
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    self->mBody.mObject = NULL;
}

static s32 SceneBodyCopyInit(SceneBodyCopy* self, s32 name, Body* from, s32 model) {
    Control* control = &self->mControl;
    Body* body = &self->mBody;

    self->mModel = model;
    self->mName = name;
    self->mFrom = from;
    self->mFadeNow = 255;
    self->mFadeFrom = 255;
    self->mFadeTo = 255;
    self->mFadeLength = 0;
    self->mFadeTime = 0;
    fn_7F04272C(body, model & 0xFFFFFF, 0x22);
    body->mObject->x62_ = 1;
    body->mObject->mFlags |= 0x3000;
    ObjectSetLighting(body->mObject, &self->mLighting);
    fn_7F022FB4(control, name, gCurrentMap, 0);
    fn_7F023F7C(control, 1, 1, 1);
    fn_7F023E5C(control, body);
    if (body->mObject->mModel->x48_ != 0) {
        fn_7F023FEC(control);
        body->mObject->mFlags |= 0x1000000;
    }
    control->xb4_ = 0;
    SceneBodyCopyUpdate(self);
    self->mBody.mObject->mFlags &= ~0x3000;
    return 0;
}

static void SceneBodyCopyFade(SceneBodyCopy* self, s32 from, s32 to, s32 length) {
    if (length == 0) {
        length = 1;
    }
    self->mFadeFrom = from;
    self->mFadeTo = to;
    self->mFadeLength = length;
    self->mFadeTime = 0;
}

/* 0: shows it, 1: hides it, 2: value: 2, the new alpha (0 to 127), the time it takes */
static s32 SceneBodyCopyMessage(SceneBodyCopy* self, s32 message, s32 value) {
    s32* words = (s32*)value;

    switch (message) {
    case 0:
        if (self->mBody.mObject != NULL) {
            self->mBody.mObject->mFlags &= ~0x3000;
        }
        break;
    case 1:
        if (self->mBody.mObject != NULL) {
            self->mBody.mObject->mFlags |= 0x3000;
            ObjectDropLists(self->mBody.mObject, 1);
        }
        break;
    case 2: {
        f32 part = self->mFadeTime / self->mFadeLength;     /* the division of integers is the game's */
        s32 to = words[1];

        to *= 2;
        if (to > 255) {
            to = 255;
        }
        SceneBodyCopyFade(self, self->mFadeFrom + (s32)(part * (self->mFadeTo - self->mFadeFrom)), to, words[2]);
        break;
    }
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneBodyCopy(s32 name, Body* from, s32 model) {
    SceneBodyCopy* self;

    if ((gState->mFlags & 8) && IsLeftOut(model)) {
        return NULL;
    }
    self = ActorNew(8, 0x2000, sizeof(SceneBodyCopy), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneBodyCopyUpdate, (ActorFunc)SceneBodyCopyEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SceneBodyCopyInit(self, name, from, model) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneBodyCopyMessage);
    }
    return self;
}

/* The models that aren't shown while GameState.mFlags has the bit 8 (a guess: Snake's, when he wears something else). */
static u8 IsLeftOut(s32 model) {
    switch (model) {
    case 0x0526C8:
    case 0x0A3136:
    case 0x0A313A:
    case 0x14EE91:
    case 0x2320D2:
    case 0x5292DF:
    case 0x5293E8:
    case 0x9204A6:
    case 0x9F25E0:
    case 0xA05185:
    case 0xA05187:
    case 0xA05188:
    case 0xA55854:
    case 0xA59A94:
    case 0xA62318:
    case 0xB41A0D:
    case 0xB44467:
    case 0xB74467:
    case 0xC87608:
        return 1;
    }
    return 0;
}

void* SceneBodyCopyStart(s32 r3, const SceneValue* values) {
    s32 name = values[0].i[0];

    return NewSceneBodyCopy(name, fn_7F199494(fn_7F19943C(values[1].i[0])), values[2].i[0]);
}
