#include "Engine/Actor.h"
#include "Game/FlatSquare.h"

/* A cutscene's effect: message 0 puts up a NewFlatSquare, a dark one, 1: its size in percent, 2: its color, r, g, b, a (up to 128). 0x8000: another
   matrix. */

typedef struct SceneFlatSquare {
    Actor mActor;                   /* 0x00 */
    Matrix mAt;                     /* 0x30 */
    s32 x70_;                       /* 0x70  only cleared */
    u32 mColor;                     /* 0x74  r is the lowest byte */
    f32 mSize;                      /* 0x78 */
} SceneFlatSquare;
CHECK_SIZEOF(SceneFlatSquare, 0x7C);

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

static void SceneFlatSquareUpdate(SceneFlatSquare* self) {
    self->x70_ = 0;
}

static void SceneFlatSquareEnd(SceneFlatSquare* self) {
    self->x70_ = 0;
}

static void SceneFlatSquareSet(SceneFlatSquare* self, Matrix* at) {
    self->mAt = *at;
    self->x70_ = 0;
    SET_COLOR(self->mColor, 0x80, 0x80, 0x80, 0xFF);
    self->mSize = 1.0f;
}

static s32 SceneFlatSquareInit(SceneFlatSquare* self, Matrix* at) {
    SceneFlatSquareSet(self, at);
    return 0;
}

static s32 SceneFlatSquareMessage(SceneFlatSquare* self, s32 message, s32* words) {
    s32 r, g, b, a;

    switch (message) {
    case 0x8000:
        self->mAt = *(Matrix*)words;
        break;
    case 0: {
        void* square = NewFlatSquare(&self->mAt, 0x42, 0xCE5AA1, self->mSize, self->mColor);

        ActorLink(self, square);
        break;
    }
    case 1:
        self->mSize = (f32)words[1] / 100.0f;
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
        SET_COLOR(self->mColor, r, g, b, a);
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewSceneFlatSquare(Matrix* at) {
    SceneFlatSquare* self;

    if (at == NULL) {
        return NULL;
    }
    self = ActorNew(8, kActorNoLowMemory, sizeof(SceneFlatSquare), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneFlatSquareUpdate, (ActorFunc)SceneFlatSquareEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SceneFlatSquareInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneFlatSquareMessage);
    }
    return self;
}
