#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Light.h"
#include "Engine/Object.h"
#include "Engine/Pad.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/SnakeReset.h"
#include "Game/SoundPlace.h"
#include "Game/StatusSet.h"
#include "Game/TankCamera.h"
#include "Game/WeaponUse.h"

/* Gives Snake other models, the one that is seen and the one of the first person, while his pads are off and the script's functions show
   something else (a guess: they darken the picture first). */

enum { kChangeScripts = 4 };

typedef struct SnakeModelChange {
    Actor mActor;                   /* 0x00 */
    s32 mState;                     /* 0x30 */
    s32 mTime;                      /* 0x34  frames in it */
    s32 mDuring;                    /* 0x38  "p": a function of the script that is called when the models are changed, -1: none */
    s32 mScripts[kChangeScripts];   /* 0x3C  "e": one at the start, 96 frames later, after the change, at the end */
} SnakeModelChange;
CHECK_SIZEOF(SnakeModelChange, 0x4C);

static s32 ChangeModels(s32 script) {
    Object* now;
    Object* newOwn;
    Object* own;
    Lighting* light;
    Model* model;
    Model* ownModel;
    Object* object;
    object = SnakeActorPtr->mObject;
    own = lbl_80580B5C->mObject;
    light = object->mLight;
    ObjectHide(object);
    ObjectHide(own);
    ObjectFree(object);
    ObjectFree(own);
    model = ResourceGet(ResourceId(0xF7A622, 'k'));
    ownModel = ResourceGet(ResourceId(0x543505, 'k'));
    now = ObjectNew(model, 0x1000122, 0);
    newOwn = ObjectNew(ownModel, 0x1000122, 0);
    lbl_805809B8 = now;
    lbl_805809B0 = 1;
    ObjectSetLighting(now, light);
    ObjectShow(now);
    ObjectShow(newOwn);
    SnakeActorPtr->mObject = now;
    lbl_80580B5C->mObject = newOwn;
    if (script != -1) {
        ScriptCall(script, NULL);
    }
    return 0;
}

static void SnakeModelChangeUpdate(SnakeModelChange* self) {
    s32 time = self->mTime++;
    s32 i;

    switch (self->mState) {
    case 0:
        if (time == 0) {
            fn_7F02D178(0);
            for (i = 0; i < kPads; i++) {
                gPads[i].mFlags |= kPadOffInPause | kPadOffByScript | kPadOff;
            }
            GameStatusSet(0x20000000);
            ScriptCall(self->mScripts[0], NULL);
        }
        if (time == 96) {
            ScriptCall(self->mScripts[1], NULL);
            self->mState++;
            self->mTime = 0;
        }
        break;
    case 1:
        if (time == 64) {
            SoundPlay(0xF0, 0x3F, 0x71F);
            ChangeModels(self->mDuring);
            self->mState++;
            self->mTime = 0;
        }
        break;
    case 2:
        if (time == 64) {
            ScriptCall(self->mScripts[2], NULL);
            self->mState++;
            self->mTime = 0;
        }
        break;
    case 3:
        if (time == 64) {
            for (i = 0; i < kPads; i++) {
                gPads[i].mFlags &= ~(kPadOffInPause | kPadOffByScript | kPadOff);
            }
            GameStatusClear(0x20000000);
            gSnakeControl->mTurn.y = 0x400;
            fn_7F02D178(1);
            ScriptCall(self->mScripts[3], NULL);
            ActorEnd(self);
        }
        break;
    }
}

static void SnakeModelChangeEnd(SnakeModelChange* self) {
}

static void SnakeModelChangeRead(SnakeModelChange* self) {
    s32 i;
    s32* script;
    char* at;

    if (ScriptFind('e') != NULL) {
        i = 0;
        script = self->mScripts;
        for (;;) {
            at = ScriptMore();
            if (at == NULL) {
                break;
            }
            if (i == kChangeScripts) {
                break;
            }
            *script = ScriptValue(at);
            script++;
            i++;
        }
    }
    if (ScriptFind('p') != NULL) {
        self->mDuring = ScriptNextNumber();
    } else {
        self->mDuring = -1;
    }
}

static s32 SnakeModelChangeInit(SnakeModelChange* self) {
    SnakeModelChangeRead(self);
    return 0;
}

void* NewSnakeModelChange(s32 name, s32 where) {
    SnakeModelChange* self = ActorNew(6, 0x2000, sizeof(SnakeModelChange), 0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)SnakeModelChangeUpdate, (ActorFunc)SnakeModelChangeEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (SnakeModelChangeInit(self) < 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}
