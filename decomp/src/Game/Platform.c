#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Game/Body.h"
#include "Game/BoxWatch.h"
#include "Game/Control.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/ObjectWalls.h"
#include "Game/Walls.h"

/* A model that is a part of the map: walls around it and a floor on top of it. A message puts it to a second place; the walls and the
   floor stay where they were made. (What it stands for isn't known.) */

typedef struct Platform {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    Control mControl;               /* 0x020 */
    BoxWatch mWatch;                /* 0x100 */
    u8 x1a8_[8];
    Body mBody;                     /* 0x1B0 */
    Lighting mLighting;             /* 0x1DC */
    Angles mRotation;               /* 0x25C */
    Vec4 mPosition;                 /* 0x264 */
    Vec4 mGoal;                     /* 0x274  where the message 0 puts it */
    s32 mName;                      /* 0x284 */
    void* mFloor;                   /* 0x288 */
    u8 x28c_[0x44];
    s32 mCorners[4][4];             /* 0x2D0  of the floor */
    u8 x310_[0xE0];
    s32 mIsBuilt;                   /* 0x3F0  it has its walls and its floor */
    u8 x3f4_[0xC];
} Platform;
CHECK_SIZEOF(Platform, 0x400);
CHECK_OFFSETOF(Platform, mIsBuilt, 0x3F0);

static s32 PlatformReadMessages(Platform* self) {
    Message* message;
    s32 i, count;

    count = MessagesFor(self->mName, &message);
    for (i = 0; i < count; i++) {
        switch (message->mWords[0]) {
        case 0:
            self->mControl.mPosition = self->mGoal;
            return message->mWords[0];
        }
        message++;
    }
    return -1;
}

static void WholeCorner(Vec4* from, s32* to) {
    to[0] = from->x;
    to[1] = from->y;
    to[2] = from->z;
    to[3] = from->w;
}

static s32 PlatformBuild(Platform* self, s32 map) {
    MovingFloor* floor;
    u32 grounds = MapsGrounds(map);

    fn_7F27F838(grounds, self->mBody.mObject, 0xF3FD30, 0x3FD30, 1);
    self->mCorners[0][0] = self->mControl.mPosition.x + self->mBody.mObject->mMin.x;
    self->mCorners[0][1] = self->mControl.mPosition.y + self->mBody.mObject->mMax.y;
    self->mCorners[0][2] = self->mControl.mPosition.z + self->mBody.mObject->mMin.z;
    self->mCorners[1][0] = self->mControl.mPosition.x + self->mBody.mObject->mMax.x;
    self->mCorners[1][1] = self->mCorners[0][1];
    self->mCorners[1][2] = self->mControl.mPosition.z + self->mBody.mObject->mMin.z;
    self->mCorners[2][0] = self->mControl.mPosition.x + self->mBody.mObject->mMax.x;
    self->mCorners[2][1] = self->mCorners[0][1];
    self->mCorners[2][2] = self->mControl.mPosition.z + self->mBody.mObject->mMax.z;
    self->mCorners[3][0] = self->mControl.mPosition.x + self->mBody.mObject->mMin.x;
    self->mCorners[3][1] = self->mCorners[0][1];
    self->mCorners[3][2] = self->mControl.mPosition.z + self->mBody.mObject->mMax.z;
    self->mCorners[0][3] = self->mCorners[1][3] = self->mCorners[2][3];     /* the last one is set nowhere */
    self->mCorners[3][3] = 1;
    if (self->mRotation.x != 0 || self->mRotation.y != 0 || self->mRotation.z != 0) {
        Vec4 to, at;

        at.x = self->mBody.mObject->mMin.x;
        at.y = 10.0f + self->mBody.mObject->mMax.y;
        at.z = self->mBody.mObject->mMin.z;
        at.w = 1.0f;
        MatrixApply(&self->mBody.mObject->mMatrix, &at, &to);
        WholeCorner(&to, self->mCorners[0]);
        at.x = self->mBody.mObject->mMax.x;
        at.z = self->mBody.mObject->mMin.z;
        MatrixApply(&self->mBody.mObject->mMatrix, &at, &to);
        WholeCorner(&to, self->mCorners[1]);
        at.x = self->mBody.mObject->mMax.x;
        at.z = self->mBody.mObject->mMax.z;
        MatrixApply(&self->mBody.mObject->mMatrix, &at, &to);
        WholeCorner(&to, self->mCorners[2]);
        at.x = self->mBody.mObject->mMin.x;
        at.z = self->mBody.mObject->mMax.z;
        MatrixApply(&self->mBody.mObject->mMatrix, &at, &to);
        WholeCorner(&to, self->mCorners[3]);
    }
    floor = fn_7F10D22C(grounds, self->mCorners[0], self->mCorners[1], self->mCorners[2], self->mCorners[3], 4, 0x10);
    floor->mRiders = NULL;
    self->mFloor = floor;
    self->mIsBuilt = 1;
    return 0;
}

static void PlatformUpdate(Platform* self) {
    LightsAt(&self->mControl.mPosition, &self->mLighting, &self->mBody.mObject->mLights);
    PlatformReadMessages(self);
    fn_7F023170(&self->mControl);
    fn_7F0427FC(&self->mBody);
    if (self->mIsBuilt == 0) {
        PlatformBuild(self, gCurrentMap);
    }
}

static void PlatformEnd(Platform* self) {
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    fn_7F10D51C(self->mFloor);
}

static s32 PlatformInit(Platform* self, s32 name, s32 map) {
    Control* control = &self->mControl;
    Body* body;
    s32 at[3];

    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    fn_7F023F7C(control, -1, 0, -1);
    fn_7F0688B0(control, 0);
    control->mTurn = gNoAngles;
    control->mStep = lbl_7F493220;
    body = &self->mBody;
    if (ScriptFind('m') != NULL) {
        fn_7F04272C(body, ScriptNextNumber(), 2);
    } else {
        return -1;
    }
    fn_7F042B20(body, &self->mLighting);
    if (ScriptFind('p') != NULL) {
        ScriptInts(ScriptMore(), at);
        self->mPosition.x = at[0];
        self->mPosition.y = at[1];
        self->mPosition.z = at[2];
        self->mPosition.w = 1.0f;
        control->mPosition = self->mPosition;
    } else {
        return -1;
    }
    if (ScriptFind('l') != NULL) {
        ScriptInts(ScriptMore(), at);
        self->mGoal.x = at[0];
        self->mGoal.y = at[1];
        self->mGoal.z = at[2];
        self->mGoal.w = 1.0f;
    } else {
        return -1;
    }
    if (ScriptFind('r') != NULL) {
        ScriptInts(ScriptMore(), at);
        self->mRotation.x = at[0];
        self->mRotation.y = at[1];
        self->mRotation.z = at[2];
        self->mRotation.w = 1;
        control->mRotation = self->mRotation;
        control->mTurn = self->mRotation;
    } else {
        return -1;
    }
    self->mIsBuilt = 0;
    return 0;
}

/* Made by the scripts (the table at 7F46E8E4). */
void* NewPlatform(s32 name, s32 map) {
    Platform* self = ActorNew(6, 0x2000, sizeof(Platform), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)PlatformUpdate, (ActorFunc)PlatformEnd);
        self->mName = name;
        if (PlatformInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
