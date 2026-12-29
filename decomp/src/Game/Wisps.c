#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/Wisp.h"
#include "Game/Wisps.h"

/* Game/Wisps.h */

typedef struct Wisps {
    Actor mActor;                   /* 0x00 */
    s32 mCount;                     /* 0x30 */
    void* mWisps[1];                /* 0x34  as many as mCount */
} Wisps;

#define WISPS_SIZE(count) (sizeof(Wisps) - sizeof(void*) + (count) * sizeof(void*))

static void WispsUpdate(Wisps* self) {
}

static void WispsEnd(Wisps* self) {
    s32 i;
    void** wisp = self->mWisps;

    for (i = 0; i < self->mCount; i++) {
        if (*wisp != NULL) {
            ActorEnd(*wisp);
        }
        wisp++;
    }
}

static s32 WispsMessage(Wisps* self, s32 message, s32 value) {
    s32 i;
    void** wisp = self->mWisps;

    for (i = 0; i < self->mCount; i++) {
        ActorSend(*wisp, message, value);
        wisp++;
    }
    return ActorDefaultMessage(self, message, value);
}

static s32 WispsInit(Wisps* self, const Matrix* at, f32 radius, f32 size, s32 count) {
    void** wisp;
    s32 i;

    self->mCount = count;
    wisp = self->mWisps;
    for (i = 0; i < count; i++) {
        *wisp = NULL;
        wisp++;
    }
    wisp = self->mWisps;
    for (i = 0; i < count; i++) {
        *wisp = NewWisp(at, radius, size);
        if (*wisp == NULL) {
            return -1;
        }
        wisp++;
    }
    return 0;
}

void* NewWisps(const Matrix* at, f32 radius, f32 size, s32 count) {
    Wisps* self = ActorNew(6, kActorNoLowMemory, WISPS_SIZE(count), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WispsUpdate, (ActorFunc)WispsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (WispsInit(self, at, radius, size, count) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)WispsMessage);
    }
    return self;
}

/* n: how many, 5 without it; p, r: the disc's place and angles; d: its radius; s: their size */
void* NewWispsCommand(s32 name, s32 script) {
    Wisps* self;
    char* at;
    s32 count = 5;
    f32 radius, size;

    at = ScriptFind('n');
    if (at != NULL) {
        count = ScriptValue(at);
    }
    self = ActorNew(6, kActorNoLowMemory, WISPS_SIZE(count), 0);
    if (self != NULL) {
        Matrix matrix;
        s32 values[3];
        Vec4 place;
        Angles angles;

        ActorSetFuncs(self, (ActorFunc)WispsUpdate, (ActorFunc)WispsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        place = lbl_7F493220;
        if (ScriptFind('p') != NULL) {
            ScriptInts(ScriptMore(), values);
            IntsToVec4(values, &place);         /* the game's mistake: it reads four, but nobody looks at place.w */
        } else {
            return NULL;            /* the game's mistake: the actor stays */
        }
        angles = gNoAngles;
        at = ScriptFind('r');
        if (at != NULL) {
            ScriptShorts(at, (s16*)&angles);
        }
        radius = 60.0f;
        at = ScriptFind('d');
        if (at != NULL) {
            radius = ScriptValue(at);
        }
        size = 25.0f;
        at = ScriptFind('s');
        if (at != NULL) {
            size = ScriptValue(at);
        }
        PSMTX44Identity(&matrix);
        TransformMake(&place, &angles);
        TransformGet2(&matrix);
        if (WispsInit(self, &matrix, radius, size, count) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)WispsMessage);
    }
    return self;
}
