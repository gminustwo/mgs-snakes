#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Engine/Light.h"
#include "Engine/System.h"
#include "Game/BackLight.h"

/* Lets a light's color go from one to another when a cutscene says so. Colors: red in the lowest byte, alpha in the highest. */

typedef struct BackLight {
    Actor mActor;                   /* 0x00 */
    DrawCall* mDraw;                /* 0x30  draws nothing */
    u8 x34_[4];
    u32 mFrom;                      /* 0x38 */
    u32 mTo;                        /* 0x3C */
    s32 mTime;                      /* 0x40  1/300 s */
    s32 mLength;                    /* 0x44 */
    u8 mColor[4];                   /* 0x48  now */
} BackLight;
CHECK_SIZEOF(BackLight, 0x4C);

static BackLight* sBackLight;       /* 80575730  NULL: none */

static void ColorBetween(u8* to, u32 from, u32 goal, f32 time, f32 length);

static void BackLightUpdate(BackLight* self) {
    if (!(gPause & 4)) {
        self->mTime += (gFrameTicks + 1) * 5;
        if (self->mTime > self->mLength) {
            self->mTime = self->mLength;
        }
        ColorBetween(self->mColor, self->mFrom, self->mTo, self->mTime, self->mLength);
        LightSetBallBack(self->mColor[0], self->mColor[1], self->mColor[2]);
    }
}

#define BYTE(color, n) ((color) >> (n) * 8 & 0xFF)

static void ColorBetween(u8* to, u32 from, u32 goal, f32 time, f32 length) {
    f32 part = time / length;

    to[0] = BYTE(from, 0) + (s32)(part * (s32)(BYTE(goal, 0) - BYTE(from, 0)));
    to[1] = BYTE(from, 1) + (s32)(part * (s32)(BYTE(goal, 1) - BYTE(from, 1)));
    to[2] = BYTE(from, 2) + (s32)(part * (s32)(BYTE(goal, 2) - BYTE(from, 2)));
    to[3] = BYTE(from, 3) + (s32)(part * (s32)(BYTE(goal, 3) - BYTE(from, 3)));
}

static void BackLightEnd(BackLight* self) {
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
    sBackLight = NULL;
}

static void BackLightStart(BackLight* self, u32 from, u32 to, s32 length) {
    if (length == 0) {
        length = 1;
    }
    self->mFrom = from;
    self->mTo = to;
    self->mLength = length;
    self->mTime = 0;
}

/* The same as ColorBetween, in one word. */
static u32 ColorMix(u32 from, u32 goal, f32 time, f32 length) {
    f32 part = time / length;
    u8 r = BYTE(from, 0) + (s32)(part * (s32)(BYTE(goal, 0) - BYTE(from, 0)));
    u8 g = BYTE(from, 1) + (s32)(part * (s32)(BYTE(goal, 1) - BYTE(from, 1)));
    u8 b = BYTE(from, 2) + (s32)(part * (s32)(BYTE(goal, 2) - BYTE(from, 2)));
    u8 a = BYTE(from, 3) + (s32)(part * (s32)(BYTE(goal, 3) - BYTE(from, 3)));

    return a << 24 | b << 16 | g << 8 | r;
}

static s32 BackLightMessage(BackLight* self, s32 message, s32 value) {
    s32* values = (s32*)value;

    switch (message) {
    case 0:
        self->mDraw->mFlags &= ~0x10;
        break;
    case 1:
        self->mDraw->mFlags |= 0x10;
        break;
    case 2: {
        u32 color = (values[4] & 0xFF) << 24 | (values[3] & 0xFF) << 16 | (values[2] & 0xFF) << 8 | (values[1] & 0xFF);
        u32 now = ColorMix(self->mFrom, self->mTo, self->mTime, self->mLength);

        BackLightStart(self, now, color, values[5]);
        break;
    }
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static s32 BackLightInit(BackLight* self, const s32* kind) {
    self->mDraw = NULL;
    self->mDraw = DrawCallNew(kDrawCallWorld, 4, fn_7F234510((s32)kind));
    if (self->mDraw == NULL) {
        return -1;
    }
    BackLightStart(self, 0, 0, 1);
    DrawCallShow(self->mDraw);
    return 0;
}

void* NewBackLight(const s32* kind) {
    BackLight* self;

    if (sBackLight != NULL) {
        return NULL;
    }
    if ((self = sBackLight = ActorNew(10, 0x2000, sizeof(BackLight), 0)) != NULL) {
        ActorSetFuncs(self, (ActorFunc)BackLightUpdate, (ActorFunc)BackLightEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BackLightInit(self, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)BackLightMessage);
    }
    return self;
}

s32 BackLightSet(const s32* color) {
    LightSetBallBack(color[0], color[1], color[2]);
    return 0;
}
