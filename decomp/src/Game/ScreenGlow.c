#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Engine/ObjectDraw.h"
#include "Engine/System.h"
#include "Engine/ViewClear.h"
#include "Sdk/GX.h"

/* The picture is drawn over itself once more, brighter and in a color, which goes over into another one. There is only one such actor. Colors:
   red in the lowest byte. */

enum { kWidth = 512, kHeight = 448 };

typedef struct ScreenGlow {
    Actor mActor;                   /* 0x00 */
    DrawCall* mDraw;                /* 0x30 */
    u8 x34_[0xC];
    u32 mFrom;                      /* 0x40 */
    u32 mTo;                        /* 0x44 */
    f32 mPowerFrom;                 /* 0x48  1: as it is, up to 2 */
    f32 mPowerTo;                   /* 0x4C */
    f32 mPower;                     /* 0x50  now */
    s32 mTime;                      /* 0x54  1/300 s */
    s32 mLength;                    /* 0x58 */
    GXColor mColor;                 /* 0x5C  now */
} ScreenGlow;
CHECK_SIZEOF(ScreenGlow, 0x60);

static ScreenGlow* sGlow;           /* 8057F868  NULL: none */

static void ScreenGlowDraw(void* data) {
    ScreenGlow* self = data;
    GXTexObj texture;
    u8* picture;

    if (self != NULL && self->mColor.a != 0) {
        GXSetTexCopySrc(0, 0, kWidth, kHeight);
        picture = fn_8004C3D0();
        if (picture != NULL) {
            fn_8004B588(4, 1);
            GXSetTexCopyDst(kWidth, kHeight, kGXRgba8, 0);
            GXInitTexObj(&texture, picture, kWidth, kHeight, kGXRgba8, 0, 0, 0);
        } else {
            picture = fn_8004C6F0();
            fn_8004B784(4, 0);
            GXSetTexCopyDst(kWidth, kHeight, 4, 0);
            GXInitTexObj(&texture, picture, kWidth, kHeight, 4, 0, 0, 0);
        }
        GXCopyTex(picture, 0);
        GXPixModeSync();
        GXSetNumTexGens(1);
        GXSetNumTevStages(2);
        GXSetNumChans(1);
        GXSetTevDirect(0);
        GXSetTevDirect(1);
        GXSetTevOrder(0, 0, 0, 4);
        GXSetTexCoordGen(0, 1, 4, kGXIdentity);
        GXSetTevOrder(1, 0xFF, 0xFF, 4);
        GXSetZMode(0, 3, 0);
        GXSetBlendMode(1, 4, 5, 0);
        {
            u8 more = (s32)(255.0f * (self->mPower - 1.0f));

            GXSetTevColor(2, (GXColor){more, more, more, more});
        }
        /* picture * color, then as much more as mPower says */
        GXSetTevColorIn(0, 15, 4, 8, 8);
        GXSetTevAlphaIn(0, 7, 7, 7, 6);
        GXSetTevColorOp(0, 0, 0, 0, 0, 0);
        GXSetTevAlphaOp(0, 0, 0, 0, 1, 0);
        GXSetTevColorIn(1, 2, 15, 15, 0);
        GXSetTevAlphaIn(1, 7, 7, 7, 6);
        GXSetTevColorOp(1, 1, 0, 0, 1, 0);
        GXSetTevAlphaOp(1, 0, 0, 0, 1, 0);
        fn_8004D870();
        fn_7F2EADBC(&texture, 0, 0, kWidth * 16, kHeight * 16, self->mColor);
        fn_8004D990();
        GXSetZMode(1, 3, 1);
    }
}

static f32 PowerMix(f32 from, f32 goal, f32 time, f32 length);
static u32 ColorMix(u32 from, u32 goal, f32 time, f32 length);

static void ScreenGlowUpdate(ScreenGlow* self) {
    u32 color;
    s32 alpha;

    if (!(gPause & 6)) {
        self->mTime += (gFrameTicks + 1) * 5;
        if (self->mTime > self->mLength) {
            self->mTime = self->mLength;
        }
    }
    color = ColorMix(self->mFrom, self->mTo, self->mTime, self->mLength);
    alpha = 128.0f * PowerMix(self->mPowerFrom, self->mPowerTo, self->mTime, self->mLength);
    self->mPower = PowerMix(self->mPowerFrom, self->mPowerTo, self->mTime, self->mLength);
    if (self->mPower > 200.0f) {
        self->mPower = 200.0f;
    }
    if (alpha > 255) {
        alpha = 255;
    }
    self->mColor.r = color;
    self->mColor.g = color >> 8;
    self->mColor.b = color >> 16;
    self->mColor.a = alpha;
}

static f32 PowerMix(f32 from, f32 goal, f32 time, f32 length) {
    return from + (goal - from) * (time / length);
}

#define BYTE(color, n) ((color) >> (n) * 8 & 0xFF)

static u32 ColorMix(u32 from, u32 goal, f32 time, f32 length) {
    u8 r = BYTE(from, 0) + (s32)((s32)(BYTE(goal, 0) - BYTE(from, 0)) * (time / length));
    u8 g = BYTE(from, 1) + (s32)((s32)(BYTE(goal, 1) - BYTE(from, 1)) * (time / length));
    u8 b = BYTE(from, 2) + (s32)((s32)(BYTE(goal, 2) - BYTE(from, 2)) * (time / length));

    return b << 16 | g << 8 | r;
}

static void ScreenGlowEnd(ScreenGlow* self) {
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
    sGlow = NULL;
}

#define MOST_POWER (255.0f / 128.0f)

static void ScreenGlowStart(ScreenGlow* self, u32 from, u32 to, f32 powerFrom, f32 powerTo, s32 length) {
    if (length == 0) {
        length = 1;
    }
    self->mFrom = from;
    self->mTo = to;
    self->mLength = length;
    self->mTime = 0;
    self->mPowerFrom = powerFrom;
    if (MOST_POWER < powerTo) {
        powerTo = MOST_POWER;
    }
    self->mPowerTo = powerTo;
}

static s32 ScreenGlowMessage(ScreenGlow* self, s32 message, s32 value) {
    s32* values = (s32*)value;

    switch (message) {
    case 1:
        self->mDraw->mFlags &= ~kDrawCallNotIn;
        break;
    case 2:
        self->mDraw->mFlags |= kDrawCallNotIn;
        break;
    case 0: {                       /* red, green, blue, how bright in percent, how long */
        u32 color = (values[3] & 0xFF) << 16 | (values[2] & 0xFF) << 8 | (values[1] & 0xFF);
        u32 now = ColorMix(self->mFrom, self->mTo, self->mTime, self->mLength);
        f32 power = PowerMix(self->mPowerFrom, self->mPowerTo, self->mTime, self->mLength);

        ScreenGlowStart(self, now, color, power, values[4] / 100.0f, values[5]);
        break;
    }
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static s32 ScreenGlowInit(ScreenGlow* self, s32 stage) {
    self->mDraw = NULL;
    self->mDraw = DrawCallNew(kDrawCallWorld, 4, fn_7F234510(stage));
    if (self->mDraw == NULL) {
        return -1;
    }
    DrawCallShow(self->mDraw);
    DrawCallSet(self->mDraw, ScreenGlowDraw, self);
    return 0;
}

/* If there is one already it goes on from what it shows now, and nothing is returned. */
void* fn_7F230C88(u32 color, f32 power, s32 length, s32 stage) {
    ScreenGlow* self;

    if (sGlow != NULL) {
        u32 now = ColorMix(sGlow->mFrom, sGlow->mTo, sGlow->mTime, sGlow->mLength);
        f32 powerNow = PowerMix(sGlow->mPowerFrom, sGlow->mPowerTo, sGlow->mTime, sGlow->mLength);

        ScreenGlowStart(sGlow, now, color, powerNow, power, length);
        return NULL;
    }
    self = ActorNew(10, 0x2000, sizeof(ScreenGlow), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScreenGlowUpdate, (ActorFunc)ScreenGlowEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mDraw = NULL;
        ScreenGlowStart(self, 0, color, 1.0f, power, length);
        if (ScreenGlowInit(self, stage) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)ScreenGlowMessage);
        sGlow = self;
    }
    return self;
}
