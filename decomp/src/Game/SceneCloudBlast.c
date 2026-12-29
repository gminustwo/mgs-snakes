#include "Engine/Actor.h"
#include "Game/CloudBlast.h"

/* A cutscene's effect: message 0 starts a NewCloudBlast, 1: which kind, 0 or 1, 2 to 4: its colors, r, g, b, a (up to 128). 0x8000: another
   matrix. */

typedef struct SceneCloudBlast {
    Actor mActor;                   /* 0x00 */
    Matrix mAt;                     /* 0x30 */
    s32 x70_;                       /* 0x70  only cleared */
    s32 mKind;                      /* 0x74 */
    u32 mColors[3];                 /* 0x78  r is the lowest byte */
} SceneCloudBlast;
CHECK_SIZEOF(SceneCloudBlast, 0x84);

#define SET_COLOR(color, r, g, b, a)    \
    color = 0;                          \
    color += (r) & 0xFF;                \
    color += (g) << 8 & 0xFF00;         \
    color += (b) << 16 & 0xFF0000;      \
    color += (a) << 24

#define CLAMP_BYTE(x)       \
    if (x > 255) {          \
        x = 255;            \
    } else if (x < 0) {     \
        x = 0;              \
    }

static void SceneCloudBlastUpdate(SceneCloudBlast* self) {
    self->x70_ = 0;
}

static void SceneCloudBlastEnd(SceneCloudBlast* self) {
    self->x70_ = 0;
}

static void SceneCloudBlastSet(SceneCloudBlast* self, Matrix* at) {
    self->mAt = *at;
    self->x70_ = 0;
    self->mKind = 0;
    SET_COLOR(self->mColors[0], 0x80, 0x80, 0x80, 0x40);
    SET_COLOR(self->mColors[1], 0xFF, 0xFF, 0xFF, 0x80);
    SET_COLOR(self->mColors[2], 0x20, 0x20, 0x20, 0x80);
}

static s32 SceneCloudBlastInit(SceneCloudBlast* self, Matrix* at) {
    SceneCloudBlastSet(self, at);
    return 0;
}

static s32 SceneCloudBlastMessage(SceneCloudBlast* self, s32 message, s32* words) {
    s32 r, g, b, a;

    switch (message) {
    case 0x8000:
        self->mAt = *(Matrix*)words;
        break;
    case 0: {
        void* blast = NewCloudBlast(&self->mAt, self->mColors[0], self->mColors[1], self->mColors[2], self->mKind);

        ActorLink(self, blast);
        break;
    }
    case 1:
        self->mKind = words[1];
        if (self->mKind < 0) {
            self->mKind = 0;
        } else if (self->mKind > 1) {
            self->mKind = 1;
        }
        break;
    case 2:
        r = words[1];
        g = words[2];
        b = words[3];
        a = words[4] * 2;
        CLAMP_BYTE(r)
        CLAMP_BYTE(g)
        CLAMP_BYTE(b)
        CLAMP_BYTE(a)
        SET_COLOR(self->mColors[0], r, g, b, a);
        break;
    case 3:
        r = words[1];
        g = words[2];
        b = words[3];
        a = words[4] * 2;
        CLAMP_BYTE(r)
        CLAMP_BYTE(g)
        CLAMP_BYTE(b)
        CLAMP_BYTE(a)
        SET_COLOR(self->mColors[1], r, g, b, a);
        break;
    case 4:
        r = words[1];
        g = words[2];
        b = words[3];
        a = words[4] * 2;
        CLAMP_BYTE(r)
        CLAMP_BYTE(g)
        CLAMP_BYTE(b)
        CLAMP_BYTE(a)
        SET_COLOR(self->mColors[2], r, g, b, a);
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewSceneCloudBlast(Matrix* at) {
    SceneCloudBlast* self;

    if (at == NULL) {
        return NULL;
    }
    self = ActorNew(8, kActorNoLowMemory, sizeof(SceneCloudBlast), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneCloudBlastUpdate, (ActorFunc)SceneCloudBlastEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SceneCloudBlastInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneCloudBlastMessage);
    }
    return self;
}
