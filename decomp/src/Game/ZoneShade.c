#include "Engine/Actor.h"
#include "Engine/Math.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Game/Control.h"
#include "Game/ZoneShade.h"
#include "Runtime/String.h"

/* A plain rectangle that the script places, drawn only while Snake is in one of three zones of the map. Messages turn it on and off. */

typedef struct ZoneShade {
    ActorListEnd mActor;            /* 0x00  shorter than an Actor: it has no children, owner or messages of its own */
    s32 mName;                      /* 0x20 */
    Prim* mPrim;                    /* 0x24 */
    s32 mIsOff;                     /* 0x28 */
} ZoneShade;
CHECK_SIZEOF(ZoneShade, 0x2C);

static void ZoneShadeReadMessages(ZoneShade* self);

static void ZoneShadeUpdate(ZoneShade* self) {
    Prim* prim = self->mPrim;

    prim->mBuffer ^= 1;
    ZoneShadeReadMessages(self);
    if (self->mIsOff == 0 && (fn_7F03C214(gSnakeControl, 0xFC45BD) || fn_7F03C214(gSnakeControl, 0x1BD9F1) ||
                              fn_7F03C214(gSnakeControl, 0x14A3BC))) {
        prim->mFlags &= ~0x3000;
    } else {
        prim->mFlags |= 0x3000;
    }
}

static void ZoneShadeEnd(ZoneShade* self) {
    Prim* prim = self->mPrim;

    if (prim != NULL) {
        PrimDelete(prim);
    }
}

static void ZoneShadeReadMessages(ZoneShade* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    message += count - 1;
    for (; --count >= 0; message--) {
        switch (message->mWords[0]) {
        case 0:
            self->mIsOff = 0;
            break;
        case 1:
            self->mIsOff = 1;
            break;
        }
    }
}

static s32 ZoneShadePlace(Prim* prim) {
    s32 i;
    Vec4* points2;
    Vec4* points;
    PrimVertex* vertex;
    PrimVertex* vertices2;
    u8 b, g, r, a;

    points = prim->mPoints[0];
    points2 = prim->mPoints[1];
    vertex = prim->mVertices[0];
    vertices2 = prim->mVertices[1];
    if (ScriptFind('p') != NULL) {
        for (i = 0; i < 4; i++) {
            s32 at[4];

            ScriptNextVector(at);
            IntsToVec4(at, points);
            points++;
        }
    }
    memcpy(points2, prim->mPoints[0], 4 * sizeof(Vec4));
    r = ScriptNumber('r', 0);
    g = ScriptNumber('g', 0);
    b = ScriptNumber('b', 0);
    a = ScriptNumber('a', 0);
    for (i = 0; i < 2; i++) {
        vertex->r = r;
        vertex->g = g;
        vertex->b = b;
        vertex->a = a;
        vertex->mFlags = 0x8FFF;
        vertex++;
    }
    for (i = 0; i < 2; i++) {
        vertex->r = r;
        vertex->g = g;
        vertex->b = b;
        vertex->a = a;
        vertex->mFlags = 0xFFF;
        vertex++;
    }
    memcpy(vertices2, prim->mVertices[0], 4 * sizeof(PrimVertex));
    return 0;
}

static s32 ZoneShadeInit(ZoneShade* self, s32 name, s32 where) {
    Prim* prim;

    self->mName = name;
    self->mIsOff = 0;
    if ((prim = self->mPrim = PrimNew(0x90002, 1, 4, 0)) == NULL) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    prim->mAlpha = 0x48;
    ZoneShadePlace(prim);
    return 0;
}

void* NewZoneShade(s32 name, s32 where) {
    ZoneShade* self = ActorNew(6, kActorNoLowMemory, sizeof(ZoneShade), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ZoneShadeUpdate, (ActorFunc)ZoneShadeEnd);
        if (ZoneShadeInit(self, name, where) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
