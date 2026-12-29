#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Game/Control.h"
#include "Game/PoisonGas.h"
#include "Game/Status.h"
#include "Runtime/String.h"

/* A plain rectangle that takes on a color during an alarm and loses it afterwards, each in five seconds. It is only drawn while Snake is
 * in one zone. */

typedef struct AlertLight {
    struct Actor* mNext;            /* 0x00  an Actor's first fields */
    u8 mActor[0x1C];
    Prim* mPrim;                    /* 0x20  its four corners */
    s32 mWasChanged;                /* 0x24  the other buffer has the color of the frame before */
    s32 mTime;                      /* 0x28  frames since it began; never set back */
    u8 mOff[4];                     /* 0x2C  red, green, blue, alpha: without an alarm, */
    u8 mNow[4];                     /* 0x30 */
    u8 mOn[4];                      /* 0x34  and with one */
} AlertLight;
CHECK_SIZEOF(AlertLight, 0x38);

enum { kFrames = 300 };

static void LightUpdate(AlertLight* self) {
    Prim* prim;
    PrimVertex* vertex;
    s32 changes, i;

    if (gPause == 0 && (gGameStatus & 0x08000000) == 0) {
        changes = 0;
        self->mTime++;
        prim = self->mPrim;
        prim->mBuffer ^= 1;
        if (fn_7F03C214(gSnakeControl, 0x959186)) {
            prim->mFlags &= ~0x3000;
        } else {
            prim->mFlags |= 0x3000;
        }
        if (gState->x13e_ == 1 || gState->x13e_ == 2) {
            if (memcmp(self->mNow, self->mOn, 4) != 0) {
                FadeByte(self->mTime, &self->mNow[0], &self->mOn[0], &self->mOff[0], kFrames);
                FadeByte(self->mTime, &self->mNow[1], &self->mOn[1], &self->mOff[1], kFrames);
                FadeByte(self->mTime, &self->mNow[2], &self->mOn[2], &self->mOff[2], kFrames);
                FadeByte(self->mTime, &self->mNow[3], &self->mOn[3], &self->mOff[3], kFrames);
                changes = 1;
            }
        } else {
            if (memcmp(self->mNow, self->mOff, 4) != 0) {
                FadeByte(self->mTime, &self->mNow[0], &self->mOff[0], &self->mOn[0], kFrames);
                FadeByte(self->mTime, &self->mNow[1], &self->mOff[1], &self->mOn[1], kFrames);
                FadeByte(self->mTime, &self->mNow[2], &self->mOff[2], &self->mOn[2], kFrames);
                FadeByte(self->mTime, &self->mNow[3], &self->mOff[3], &self->mOn[3], kFrames);
                changes = 1;
            }
        }
        if (changes) {
            vertex = prim->mVertices[prim->mBuffer];
            for (i = 0; i < 4; i++) {
                vertex->r = self->mNow[0];
                vertex->g = self->mNow[1];
                vertex->b = self->mNow[2];
                vertex->a = self->mNow[3];
                vertex++;
            }
            self->mWasChanged = 1;
        } else if (self->mWasChanged) {
            memcpy(prim->mVertices[prim->mBuffer], prim->mVertices[1 - prim->mBuffer], 4 * sizeof(PrimVertex));
            self->mWasChanged = 0;
        }
    }
}

static void LightEnd(AlertLight* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static s32 LightMakeCorners(Prim* prim) {
    s32 values[4];
    Vec4* point = prim->mPoints[0];
    Vec4* points2 = prim->mPoints[1];
    PrimVertex* vertex = prim->mVertices[0];
    PrimVertex* vertices2 = prim->mVertices[1];
    s32 i;

    if (ScriptFind('p') != NULL) {
        for (i = 0; i < 4; i++) {
            ScriptNextVector(values);
            IntsToVec4(values, point);
            point++;
        }
    }
    memcpy(points2, prim->mPoints[0], 4 * sizeof(Vec4));
    for (i = 0; i < 2; i++) {
        vertex->r = 0;
        vertex->g = 0;
        vertex->b = 0;
        vertex->a = 0;
        vertex->mFlags = 0x8FFF;
        vertex++;
    }
    for (i = 0; i < 2; i++) {
        vertex->r = 0;
        vertex->g = 0;
        vertex->b = 0;
        vertex->a = 0;
        vertex->mFlags = 0xFFF;
        vertex++;
    }
    memcpy(vertices2, prim->mVertices[0], 4 * sizeof(PrimVertex));
    return 0;
}

static s32 LightInit(AlertLight* self, s32 name, s32 map) {
    Prim* prim = self->mPrim = PrimNew(0x90002, 1, 4, 0);

    if (prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    prim->mAlpha = 0x48;
    self->mWasChanged = 0;
    self->mTime = 0;
    self->mOff[0] = 0;
    self->mOff[1] = 0;
    self->mOff[2] = 0;
    self->mOff[3] = 0;
    self->mNow[0] = 0;
    self->mNow[1] = 0;
    self->mNow[2] = 0;
    self->mNow[3] = 0;
    self->mOn[0] = ScriptNumber('r', 0);
    self->mOn[1] = ScriptNumber('g', 0);
    self->mOn[2] = ScriptNumber('b', 0);
    self->mOn[3] = ScriptNumber('a', 0);
    LightMakeCorners(prim);
    return 0;
}

void* NewAlertLight(s32 name, s32 map) {
    AlertLight* self = ActorNew(6, kActorNoLowMemory, sizeof(AlertLight), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LightUpdate, (ActorFunc)LightEnd);
        if (LightInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
