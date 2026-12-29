#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/NameHash.h"
#include "Engine/Script.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Ground.h"
#include "Game/ScriptPlace.h"

/* Somebody who only stands where Snake would be, for what asks for Snake's place and body: scenes and stages that he isn't played in
 * (a guess). */

typedef struct SnakeDummy {
    ActorListEnd mActor;            /* 0x00  as much as an actor that has no owner needs */
    Body mBody;                     /* 0x20 */
    u8 x4c_[4];
    Control mControl;               /* 0x50 */
} SnakeDummy;
CHECK_SIZEOF(SnakeDummy, 0x130);
CHECK_OFFSETOF(SnakeDummy, mControl, 0x50);

static void SnakeDummyUpdate(SnakeDummy* self) {
}

static void SnakeDummyEnd(SnakeDummy* self) {
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    gSnakeControl = NULL;
    SnakeActorPtr = NULL;
}

/* Options: "p": his place, "m": his model */
static s32 SnakeDummySetUp(SnakeDummy* self, s32 name) {
    Control* control = &self->mControl;
    Body* body;

    fn_7F022FB4(control, 0x9B1527, 0, 2);
    control->mName = name;
    ScriptOptionPlace('p', &control->mPosition);
    fn_7F023EA8(control);
    body = &self->mBody;
    fn_7F04272C(body, ScriptNumber('m', NameHash("snake_def")), 2);
    body->mObject->mFlags |= 0x3000;
    gSnakeControl = control;
    SnakeActorPtr = body;
    lbl_80580B20 = control->mPlace;
    lbl_80580AA8 = control->mMapBit;
    gSnakePosition = control->mPosition;
    gState->mPlace[0] = control->mPosition.x;
    gState->mPlace[1] = control->mPosition.y;
    gState->mPlace[2] = control->mPosition.z;
    gState->mFacing = 0;
    gState->x11a_ = 0;
    gState->x126_ = 0;
    lbl_80580A90 = control->mPosition;
    ActorAddFlags(self, 0xF0000);
    return 0;
}

/* The script's command 0x6EAA10. */
void* NewSnakeDummy(s32 name) {
    SnakeDummy* self = ActorNew(5, 0x2000, sizeof(SnakeDummy), 8);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SnakeDummyUpdate, (ActorFunc)SnakeDummyEnd);
        if (SnakeDummySetUp(self, name) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
