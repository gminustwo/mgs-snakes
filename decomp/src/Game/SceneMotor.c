#include "Engine/ObjectDraw.h"
#include "Game/GameTask.h"
#include "Game/SceneTasks.h"

/* Lets a cutscene shake the pad: a matrix that the scene moves says how much. */

typedef struct SceneMotor {
    Actor mActor;                   /* 0x00 */
    Matrix mMatrix;                 /* 0x30  its place isn't one: x is 5 or more while the pad shakes, y how much (0 to 7) */
    s32 mIsOff;                     /* 0x70 */
} SceneMotor;
CHECK_SIZEOF(SceneMotor, 0x74);

static void SceneMotorUpdate(SceneMotor* self) {
    if (self->mIsOff == 0 && self->mMatrix.mRow[3].x >= 5.0f && self->mMatrix.mRow[3].y > 0.0f) {
        s32 strength = self->mMatrix.mRow[3].y;

        if (strength > 7) {
            strength = 7;
        }
        PadMotorAdd(0, strength);
    }
}

static void SceneMotorEnd(SceneMotor* self) {
}

static s32 SceneMotorMessage(SceneMotor* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        self->mIsOff = 0;
        break;
    case 1:
        self->mIsOff = 1;
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneMotor(s32 which) {
    SceneMotor* self = ActorNew(8, 0x2000, sizeof(SceneMotor), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneMotorUpdate, (ActorFunc)SceneMotorEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mIsOff = 0;
        self->mMatrix = kIdentity;
        ActorSetMessage(self, (ActorMessageFunc)SceneMotorMessage);
    }
    return self;
}
