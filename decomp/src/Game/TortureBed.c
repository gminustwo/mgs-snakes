#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Control.h"

/* What Snake is tied to in the torture room (a guess): it turns when his actor (Game/Torture.c) says so. */

typedef struct TortureBed {
    ActorListEnd mActor;            /* 0x000 */
    Control mControl;               /* 0x020 */
    u8 x100_[0xB0];
    Body mBody;                     /* 0x1B0 */
    Lighting mLighting;             /* 0x1DC */
    Vec4 mSnakeAt;                  /* 0x25C  where he hangs, seen from it (a guess) */
    u8 x26c_[4];
} TortureBed;
CHECK_OFFSETOF(TortureBed, mSnakeAt, 0x25C);
CHECK_SIZEOF(TortureBed, 0x270);

enum { kBedName = 0x5B95F3 };

static void BedTakeSnake(TortureBed* self);
static s32 BedMessages(TortureBed* self);

static void BedUpdate(TortureBed* self) {
    s32 hasTurned = BedMessages(self);

    fn_7F023170(&self->mControl);
    fn_7F0427FC(&self->mBody);
    LightsAt(&self->mControl.mPosition, &self->mLighting, NULL);
    if (hasTurned) {
        BedTakeSnake(self);
    }
}

static void BedTakeSnake(TortureBed* self) {
    TransformMove(&self->mSnakeAt);
    if (SnakeActorPtr != NULL) {
        fn_7F0429C4(SnakeActorPtr);
    }
}

/* 1: it was told an angle. */
static s32 BedMessages(TortureBed* self) {
    s32 hasTurned = 0;
    Message* message;
    s32 count = MessagesFor(kBedName, &message);

    if (count == 0) {
        return 0;
    }
    for (; count > 0; count--) {
        if (message->mWords == NULL) {
            break;
        }
        if (message->mWords[0] == 0x3BE2AE) {
            hasTurned = 1;
            self->mControl.mTurn.x = message->mWords[1];
        } else if (message->mWords[0] == 0xF4132B) {
            self->mControl.mPosition.y = 500.0f;
        }
        message--;
    }
    return hasTurned;
}

static void BedEnd(TortureBed* self) {
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
}

static s32 BedInit(TortureBed* self, s32 name, s32 map) {
    Control* control = &self->mControl;
    Body* body;

    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    fn_7F0242F4(control, ScriptFind('p'), ScriptFind('d'));
    fn_7F023F7C(control, 0, -2, -2);
    control->mFlags |= 3;
    body = &self->mBody;
    name = ScriptNumber('m', 0x1BBCA3);
    fn_7F04272C(body, name, 0x12);
    fn_7F042B20(body, &self->mLighting);
    if (ScriptFind('v') == NULL) {
        return -1;
    }
    ScriptFloats3(ScriptMore(), &self->mSnakeAt.x);
    return 0;
}

void* NewTortureBed(s32 name, s32 map) {
    TortureBed* self = ActorNew(6, 0x2000, sizeof(TortureBed), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BedUpdate, (ActorFunc)BedEnd);
        if (BedInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
