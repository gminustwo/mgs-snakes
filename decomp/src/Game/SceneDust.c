#include "Engine/Transform.h"
#include "Game/DustCloud.h"
#include "Game/SceneThings.h"

/* For a cutscene: a place that a burst of dust comes out of each time a message says so. Other messages change how it looks. */

typedef struct SceneDust {
    Actor mActor;                   /* 0x00 */
    Matrix mMatrix;                 /* 0x30  turned, so that the dust flies along what was y (a guess) */
    s32 x70_;                       /* 0x70  0 */
    s32 mColor;                     /* 0x74  red is the lowest byte; the rest is what NewDustCloud takes */
    s32 mColor2;                    /* 0x78 */
    f32 mTime;                      /* 0x7C */
    s32 mKind;                      /* 0x80 */
    f32 mSize;                      /* 0x84 */
    f32 mSize2;                     /* 0x88 */
    f32 mSpeed;                     /* 0x8C */
    f32 mSpeed2;                    /* 0x90 */
    s32 mCount;                     /* 0x94 */
    s32 mCount2;                    /* 0x98 */
} SceneDust;
CHECK_SIZEOF(SceneDust, 0x9C);

enum { kMostPuffs = 128 };

#define SET_COLOR(to, r, g, b, a) \
    to = 0;                       \
    to += (r) & 0xFF;             \
    to += (g) << 8 & 0xFF00;      \
    to += (b) << 16 & 0xFF0000;   \
    to += (a) << 24

#define CLAMP_BYTE(x)             \
    if (x > 255) {                \
        x = 255;                  \
    } else if (x < 0) {           \
        x = 0;                    \
    }

static void SceneDustUpdate(SceneDust* self) {
    self->x70_ = 0;
}

static void SceneDustEnd(SceneDust* self) {
    self->x70_ = 0;
}

static void SceneDustSetUp(SceneDust* self, const Matrix* at) {
    Angles turn;

    self->mMatrix = *at;
    TransformSet(&self->mMatrix);
    turn.y = turn.z = turn.x = 0;
    turn.x += 4095.0f / 4.0f;
    TransformTurnYXZ(&turn);
    TransformGet2(&self->mMatrix);
    self->x70_ = 0;
    SET_COLOR(self->mColor, 200, 200, 200, 200);
    SET_COLOR(self->mColor2, 170, 170, 170, 32);
    self->mTime = 300.0f;
    self->mKind = 0;
    self->mSize = 0.5f;
    self->mSize2 = 0.5f;
    self->mSpeed = 1.0f;
    self->mSpeed2 = 1.0f;
    self->mCount = 12;
    self->mCount2 = 24;
}

static s32 SceneDustInit(SceneDust* self, const Matrix* at) {
    SceneDustSetUp(self, at);
    return 0;
}

/* value: a list of numbers whose first one isn't looked at, or a matrix (0x8000) */
static s32 SceneDustMessage(SceneDust* self, s32 message, s32 value) {
    s32* words = (s32*)value;
    s32 r, g, b, a;
    void* cloud;

    switch (message) {
    case 0x8000: {
        Angles turn;

        self->mMatrix = *(Matrix*)value;
        TransformSet(&self->mMatrix);
        turn.y = turn.z = turn.x = 0;
        turn.x += 4095.0f / 4.0f;
        TransformTurnYXZ(&turn);
        TransformGet2(&self->mMatrix);
        break;
    }
    case 0:
        cloud = NewDustCloud(&self->mMatrix, self->mColor, self->mColor2, self->mKind, self->mTime, self->mSize, self->mSize2,
                             self->mSpeed, self->mSpeed2, self->mCount, self->mCount2, 0.1f, 0.7f);
        ActorLink(self, cloud);
        break;
    case 1:
        r = words[1];
        g = words[2];
        b = words[3];
        a = words[4] * 2;
        CLAMP_BYTE(r);
        CLAMP_BYTE(g);
        CLAMP_BYTE(b);
        CLAMP_BYTE(a);
        SET_COLOR(self->mColor, r, g, b, a);
        break;
    case 2:
        r = words[1];
        g = words[2];
        b = words[3];
        a = words[4] * 2;
        CLAMP_BYTE(r);
        CLAMP_BYTE(g);
        CLAMP_BYTE(b);
        CLAMP_BYTE(a);
        SET_COLOR(self->mColor2, r, g, b, a);
        break;
    case 3:
        self->mSize = 0.5f * (words[1] / 100.0f);
        self->mSize2 = 0.5f * (words[2] / 100.0f);
        break;
    case 4:
        self->mSpeed = words[1] / 100.0f;
        self->mSpeed2 = words[2] / 100.0f;
        break;
    case 5:
        self->mCount = words[1];
        if (self->mCount < 0) {
            self->mCount = 0;
        } else if (self->mCount > kMostPuffs) {
            self->mCount = kMostPuffs;
        }
        break;
    case 6:
        self->mCount2 = words[1];
        if (self->mCount2 < 0) {
            self->mCount2 = 0;
        } else if (self->mCount2 > kMostPuffs) {
            self->mCount2 = kMostPuffs;
        }
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneDust(const Matrix* at) {
    SceneDust* self;

    if (at == NULL) {
        return NULL;
    }
    self = ActorNew(8, kActorNoLowMemory, sizeof(SceneDust), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneDustUpdate, (ActorFunc)SceneDustEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SceneDustInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneDustMessage);
    }
    return self;
}
