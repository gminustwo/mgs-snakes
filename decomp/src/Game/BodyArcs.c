#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Game/BodyArcs.h"
#include "Game/Effects.h"
#include "Sdk/MTX.h"

/* Small electric arcs from one part of a body to another, around somebody who got a shock. */

typedef enum ArcState { kArcsRun = 0, kArcsRest = 1, kArcsEnd = 2 } ArcState;

typedef struct BodyArcs {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30  0: it gets no messages */
    u8 x34_[8];
    s32 mFrames;                    /* 0x3C  that are left, -1: forever */
    Body* mBody;                    /* 0x40 */
    s32 mState;                     /* 0x44 */
    Vec4 mColor;                    /* 0x48  0 to 255 */
    s32 mTime;                      /* 0x58 */
    u8 x5c_[8];
} BodyArcs;
CHECK_SIZEOF(BodyArcs, 0x64);

static void BodyArcsReadMessages(BodyArcs* self) {
    Message* message;
    s32 i;

    if (self->mName == 0) {
        return;
    }
    for (i = MessagesFor(self->mName, &message); i > 0; i--) {
        switch (message->mWords[0]) {
        case 0:
            self->mState = kArcsRun;
            break;
        case 1:
            self->mState = kArcsRest;
            break;
        case 2:
            self->mState = kArcsEnd;
            break;
        }
        message++;
    }
}

/* From one part to another, bent towards the second axis of a part between them. */
static void BodyArcsAdd(BodyArcs* self, s32 from, s32 by, s32 to, f32 away) {
    Vec4 at;
    f32 size = 2.5f * RandomBothWays() + 10.0f;

    PSVEC4Scale(&self->mBody->mObject->mParts[by].mMatrix.mRow[2], &at, away);
    PSVEC4Add(&at, &self->mBody->mObject->mParts[by].mMatrix.mRow[3], &at);
    fn_7F1899C8(&self->mBody->mObject->mParts[from].mMatrix.mRow[3], &at, &self->mBody->mObject->mParts[to].mMatrix.mRow[3], size,
                &self->mColor, 4);
}

static void BodyArcsUpdate(BodyArcs* self) {
    s32 from, by, to;
    f32 away;

    BodyArcsReadMessages(self);
    if (self->mFrames != -1 && --self->mFrames == 0) {
        self->mState = kArcsEnd;
    }
    switch (self->mState) {
    case kArcsRun:
        if (self->mTime % 3 == 0) {
            switch ((u32)Random() % 6) {
            case 0:
                from = 0;
                by = 14;
                to = 15;
                away = 10.0f;
                break;
            case 1:
                from = 0;
                by = 18;
                to = 19;
                away = 10.0f;
                break;
            case 2:
                from = 11;
                by = 4;
                to = 6;
                away = 10.0f;
                break;
            case 3:
                from = 11;
                by = 8;
                to = 10;
                away = 80.0f;
                break;
            case 4:
                from = 0;
                by = 2;
                to = 3;
                away = 80.0f;
                break;
            default:
                from = 2;
                by = 0;
                to = 7;
                away = -10.0f;
                break;
            }
            if (self->mFrames != -1 && self->mFrames < 60) {
                break;
            }
            BodyArcsAdd(self, from, by, to, away);
            switch ((u32)Random() % 6) {
            case 0:
                from = 0;
                by = 14;
                to = 15;
                away = -10.0f;
                break;
            case 1:
                from = 18;
                by = 0;
                to = 19;
                away = 10.0f;
                break;
            case 2:
                from = 12;
                by = 4;
                to = 6;
                away = 10.0f;
                break;
            case 3:
                from = 12;
                by = 8;
                to = 10;
                away = -10.0f;
                break;
            case 4:
                from = 12;
                by = 2;
                to = 13;
                away = -50.0f;
                break;
            default:
                from = 12;
                by = 2;
                to = 17;
                away = -50.0f;
                break;
            }
            BodyArcsAdd(self, from, by, to, away);
        }
        self->mTime++;
        break;
    case kArcsRest:
        self->mTime = 0;
        break;
    case kArcsEnd:
        ActorEnd(self);
        break;
    }
}

static void BodyArcsStop(BodyArcs* self) {
}

static void BodyArcsInit(BodyArcs* self, Body* body, u32 color) {
    self->mBody = body;
    self->mTime = 30;
    self->mState = kArcsRest;
    self->mColor.x = (s32)(color >> 24);
    self->mColor.y = (s32)((color >> 16) & 0xFF);
    self->mColor.z = (s32)((color >> 8) & 0xFF);
    self->mColor.w = (s32)(color & 0xFF);
}

void* NewBodyArcs(s32 name, Body* body, u32 color, s32 frames) {
    BodyArcs* self = ActorNew(9, kActorNoLowMemory, sizeof(BodyArcs), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BodyArcsUpdate, (ActorFunc)BodyArcsStop);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        BodyArcsInit(self, body, color);
        self->mFrames = frames;
    }
    return self;
}
