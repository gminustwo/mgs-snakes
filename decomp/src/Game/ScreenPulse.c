#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Engine/ObjectDraw.h"
#include "Engine/ViewClear.h"
#include "Game/Effects.h"
#include "Sdk/GX.h"

/* While Snake hangs on the torture machine: the last picture is drawn over the new one, half transparent and up to 20 pixels larger on each
 * side; larger and smaller in turn. */

enum {
    kWidth = 512, kHeight = 448,
    kLargest = 20                   /* pixels */
};

typedef struct ScreenPulse {
    Actor mActor;                   /* 0x00 */
    DrawCall* mDrawCall;            /* 0x30 */
    u8 x34_[0x10];
    s32 mGrows;                     /* 0x44  0: it gets smaller */
    u8 x48_[4];
    s32 mBorder;                    /* 0x4C  how much larger the picture is, on each side */
    GXColor mColor;                 /* 0x50 */
    s32 mHasPicture;                /* 0x54 */
    s32 mFrames;                    /* 0x58 */
} ScreenPulse;
CHECK_SIZEOF(ScreenPulse, 0x5C);

/* A DrawCallFunc. Draws the last picture, then takes the next one, at half the size. */
static void ScreenPulseDraw(ScreenPulse* self) {
    u8* picture;

    if (self == NULL) {
        return;
    }
    picture = fn_8004C45C(1);
    if (self->mHasPicture != 0 && (f32)self->mColor.a > 0.0f) {
        GXTexObj texture;

        GXInitTexObj(&texture, picture, kWidth / 2, kHeight / 2, kGXRgba8, 0, 0, 0);
        GXSetZMode(1, 3, 0);
        fn_7F2EAA28();
        fn_8004D870();
        fn_7F2EADBC(&texture, -self->mBorder * (kWidth * 16) / kWidth, -self->mBorder * (kHeight * 16) / kHeight,
            (self->mBorder + kWidth) * (kWidth * 16) / kWidth, (self->mBorder + kHeight) * (kHeight * 16) / kHeight, self->mColor);
        fn_8004D990();
        GXSetZMode(1, 3, 1);
    }
    if ((f32)self->mColor.a == 0.0f) {
        self->mHasPicture = 0;
        return;
    }
    GXSetTexCopySrc(0, 0, kWidth, kHeight);
    GXSetTexCopyDst(kWidth / 2, kHeight / 2, kGXRgba8, 1);
    GXCopyTex(picture, 0);
    GXPixModeSync();
    self->mHasPicture = 1;
}

static void ColorSet(GXColor* color, u8 r, u8 g, u8 b, u8 a);

static void ScreenPulseUpdate(ScreenPulse* self) {
    self->mFrames++;
    if (self->mFrames % 2 == 1) {
        return;
    }
    if (self->mGrows != 0) {
        self->mBorder++;
        if (self->mBorder > kLargest) {
            self->mGrows = 1 - self->mGrows;
        }
    } else {
        self->mBorder--;
        if (self->mBorder <= 0) {
            self->mBorder = 0;
            self->mGrows = 1 - self->mGrows;
        }
    }
    ColorSet(&self->mColor, 255, 255, 255, 128);
}

static void ColorSet(GXColor* color, u8 r, u8 g, u8 b, u8 a) {
    color->r = r;
    color->g = g;
    color->b = b;
    color->a = a;
}

static void ScreenPulseEnd(ScreenPulse* self) {
    fn_8004B850(1, 0);
    if (self->mDrawCall != NULL) {
        DrawCallHide(self->mDrawCall);
        DrawCallFree(self->mDrawCall);
    }
}

static s32 ScreenPulseInit(ScreenPulse* self) {
    self->mDrawCall = NULL;
    self->mDrawCall = DrawCallNew(0x21, 4, 245);
    fn_8004B7D8(1, 3);
    fn_8004B850(1, 1);
    self->mHasPicture = 0;
    self->mBorder = 0;
    self->mGrows = 0;
    self->mFrames = 0;
    if (self->mDrawCall == NULL) {
        return -1;
    }
    DrawCallShow(self->mDrawCall);
    DrawCallSet(self->mDrawCall, (DrawCallFunc)ScreenPulseDraw, self);
    return 0;
}

void* fn_7F0DC5AC(void) {
    ScreenPulse* self = ActorNew(10, 0x2000, sizeof(ScreenPulse), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScreenPulseUpdate, (ActorFunc)ScreenPulseEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ScreenPulseInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
