#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Engine/System.h"
#include "Engine/ViewClear.h"
#include "Engine/gcn_dgd.h"

/* The whole picture under one color, which a cutscene lets go over into another. Colors: red in the lowest byte, alpha in the highest. */

typedef struct ScreenColor {
    Actor mActor;                   /* 0x00 */
    DrawCall* mDraw;                /* 0x30 */
    u8 x34_[4];
    u32 mFrom;                      /* 0x38 */
    u32 mTo;                        /* 0x3C */
    s32 mTime;                      /* 0x40  1/300 s */
    s32 mLength;                    /* 0x44 */
    s32 mFlags;                     /* 0x48  kDrawCallNotIn while it is hidden */
    GXColor mColor;                 /* 0x4C  now */
} ScreenColor;
CHECK_SIZEOF(ScreenColor, 0x50);

static void ScreenColorDraw(void* data) {
    ScreenColor* self = data;

    if (self != NULL) {
        GXSetZMode(1, 3, 0);
        fn_7F2EA944();
        fn_7F2EAEA0(0, 0, 512 * 16, 448 * 16, self->mColor);
        GXSetZMode(1, 3, 1);
    }
}

static void ColorBetween(GXColor* to, u32 from, u32 goal, f32 time, f32 length);

static void ScreenColorUpdate(ScreenColor* self) {
    if (self->mFlags != kDrawCallNotIn) {
        self->mTime += (gFrameTicks + 1) * 5;
        if (self->mTime >= self->mLength) {
            self->mTime = self->mLength;
        }
        ColorBetween(&self->mColor, self->mFrom, self->mTo, self->mTime, self->mLength);
    }
}

#define BYTE(color, n) ((color) >> (n) * 8 & 0xFF)

static void ColorBetween(GXColor* to, u32 from, u32 goal, f32 time, f32 length) {
    f32 part = time / length;

    to->r = BYTE(from, 0) + (s32)(part * (s32)(BYTE(goal, 0) - BYTE(from, 0)));
    to->g = BYTE(from, 1) + (s32)(part * (s32)(BYTE(goal, 1) - BYTE(from, 1)));
    to->b = BYTE(from, 2) + (s32)(part * (s32)(BYTE(goal, 2) - BYTE(from, 2)));
    to->a = BYTE(from, 3) + (s32)(part * (s32)(BYTE(goal, 3) - BYTE(from, 3)));
}

static void ScreenColorEnd(ScreenColor* self) {
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
}

static void ScreenColorStart(ScreenColor* self, u32 from, u32 to, s32 length) {
    if (length == 0) {
        length = 1;
    }
    self->mFrom = from;
    self->mTo = to;
    self->mLength = length;
    self->mTime = 0;
}

static u32 ColorMix(u32 from, u32 goal, f32 time, f32 length);

static s32 ScreenColorMessage(ScreenColor* self, s32 message, s32 value) {
    s32* values = (s32*)value;

    switch (message) {
    case 0:
        self->mDraw->mFlags &= ~kDrawCallNotIn;
        self->mFlags &= ~kDrawCallNotIn;
        break;
    case 1:
        self->mDraw->mFlags |= kDrawCallNotIn;
        self->mFlags |= kDrawCallNotIn;
        break;
    case 2: {                       /* red, green, blue, alpha up to 0x80, how long */
        s32 alpha = values[4] * 2;
        u32 color, now;

        if (alpha > 255) {
            alpha = 255;
        }
        color = (alpha & 0xFF) << 24 | (values[3] & 0xFF) << 16 | (values[2] & 0xFF) << 8 | (values[1] & 0xFF);
        now = ColorMix(self->mFrom, self->mTo, self->mTime, self->mLength);
        ScreenColorStart(self, now, color, values[5]);
        break;
    }
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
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

static s32 ScreenColorInit(ScreenColor* self, s32 stage) {
    self->mDraw = NULL;
    self->mDraw = DrawCallNew(kDrawCallWorld, 8, fn_7F234510(stage));
    if (self->mDraw == NULL) {
        return -1;
    }
    ScreenColorStart(self, 0, 0, 1);
    DrawCallShow(self->mDraw);
    DrawCallSet(self->mDraw, ScreenColorDraw, self);
    return 0;
}

void* fn_7F2303AC(s32 stage) {
    ScreenColor* self = ActorNew(10, 0x2000, sizeof(ScreenColor), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScreenColorUpdate, (ActorFunc)ScreenColorEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ScreenColorInit(self, stage) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)ScreenColorMessage);
    }
    return self;
}
