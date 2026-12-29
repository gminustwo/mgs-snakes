#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Game/Control.h"
#include "Sdk/MTX.h"

/* A window in the air: runs a script when Snake goes through it. Once; messages switch it off and on. */

enum {
    kDone = 1,
    kFlag_2 = 2,
    kOff = 4
};

typedef struct Crossing {
    Actor mActor;                   /* 0x00 */
    Vec mLast;                      /* 0x30  where he was in the frame before */
    s32 mName;                      /* 0x3C */
    s32 mMap;                       /* 0x40 */
    Vec mCorners[4];                /* 0x44 */
    Vec mNormal;                    /* 0x74 */
    f32 mDistance;                  /* 0x80  of its plane */
    s8 mAxis;                       /* 0x84  the normal's longest direction: the corners are looked at from there */
    s32 mScript;                    /* 0x88 */
    s32 mFlags;                     /* 0x8C */
    s32 mArguments[4];              /* 0x90 */
    s32 mArgumentCount;             /* 0xA0 */
} Crossing;
CHECK_SIZEOF(Crossing, 0xA4);

static u8 CrossingIsCrossed(Crossing* self, const Vec* now) {
    u8 is = 0;
    Vec way;
    Vec at;
    f32 distance, length, before, after, toward, along;

    PSVECSubtract(now, &self->mLast, &way);
    length = PSVECMag(&way);
    if (length != 0.0f) {
        const Vec* normal = &self->mNormal;

        distance = self->mDistance;
        before = -PSVECDotProduct(&self->mLast, normal);
        after = -PSVECDotProduct(now, normal);
        if ((u32)(before > distance) != (u32)(after > distance)) {
            PSVECScale(&way, &way, 1.0f / length);
            toward = PSVECDotProduct(&way, normal);
            if (toward != 0.0f) {
                along = (distance - before) / -toward;
                if (along <= length && along >= 0.0f) {
                    at.x = along * way.x + self->mLast.x;
                    at.y = along * way.y + self->mLast.y;
                    at.z = along * way.z + self->mLast.z;
                    is = fn_7F115568(&at, 4, self->mCorners, (s8)self->mAxis);
                }
            }
        }
    } else {
        before = -PSVECDotProduct(&self->mLast, &self->mNormal);
        if (self->mDistance - before == 0.0f) {
            is = fn_7F115568(now, 4, self->mCorners, (s8)self->mAxis);
        }
    }
    return is;
}

/* Every turn looks at the last message only. */
static void CrossingMessages(Crossing* self) {
    Message* message;
    s32 count;

    count = MessagesFor(self->mName, &message);
    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 0:
            self->mFlags |= kOff;
            break;
        case 1:
            self->mFlags &= ~kOff;
            break;
        case 2:
            self->mFlags |= kFlag_2;
            break;
        case 3:
            self->mFlags &= ~kFlag_2;
            break;
        }
    }
}

static void CrossingUpdate(Crossing* self) {
    Vec now;
    ScriptArgs arguments;

    now.x = gSnakePosition.x;
    now.y = gSnakePosition.y;
    now.z = gSnakePosition.z;
    CrossingMessages(self);
    if (!(self->mFlags & kOff) && CrossingIsCrossed(self, &now) && !(self->mFlags & kDone) && self->mScript != 0 && !PlayHasStopped()) {
        arguments.mValues = self->mArguments;
        arguments.mCount = self->mArgumentCount;
        ScriptCall(self->mScript, &arguments);
        self->mFlags |= kDone;
    }
    self->mLast = now;
}

static void CrossingEnd(Crossing* self) {
}

static u8 CrossingMakePlane(Crossing* self) {
    Vec a, b;
    f32 lengthA, lengthB;
    u8 ok = 0;

    PSVECSubtract(&self->mCorners[3], &self->mCorners[0], &a);
    PSVECSubtract(&self->mCorners[1], &self->mCorners[0], &b);
    lengthA = PSVECMag(&a);
    lengthB = PSVECMag(&b);
    if (lengthA != 0.0f && lengthB != 0.0f) {
        PSVECScale(&a, &a, 1.0f / lengthA);
        PSVECScale(&b, &b, 1.0f / lengthB);
        PSVECCrossProduct(&a, &b, &self->mNormal);
        self->mDistance = -PSVECDotProduct(&self->mNormal, &self->mCorners[0]);
        self->mAxis = fn_7F115490(&self->mNormal);
        ok = 1;
    }
    return ok;
}

static u8 CrossingInit(Crossing* self, s32 name, s32 map) {
    s32 i;

    self->mName = name;
    self->mMap = map;
    self->mFlags = 0;
    self->mLast.x = gSnakePosition.x;
    self->mLast.y = gSnakePosition.y;
    self->mLast.z = gSnakePosition.z;
    ScriptFind('p');
    for (i = 0; i < 4; i++) {
        self->mCorners[i].x = ScriptNextNumber();
        self->mCorners[i].y = ScriptNextNumber();
        self->mCorners[i].z = ScriptNextNumber();
    }
    self->mScript = ScriptNumber('e', 0);
    self->mArgumentCount = 0;
    if (ScriptFind('a') != NULL) {
        while (ScriptMore() != NULL && self->mArgumentCount < 4) {
            self->mArguments[self->mArgumentCount] = ScriptNextNumber();
            self->mArgumentCount++;
        }
    }
    return CrossingMakePlane(self);
}

void* NewCrossing(s32 name, s32 map) {
    Crossing* self = ActorNew(6, 0x2000, sizeof(Crossing), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CrossingUpdate, (ActorFunc)CrossingEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (!CrossingInit(self, name, map)) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
