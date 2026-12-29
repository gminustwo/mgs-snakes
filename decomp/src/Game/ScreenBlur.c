#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resident.h"
#include "Engine/System.h"
#include "Engine/ViewClear.h"
#include "Game/ScreenBlur.h"
#include "Sdk/GX.h"
#include "Sdk/OS.h"

/* The last picture is drawn over the new one, a bit bigger or smaller: moving things leave traces. Messages change how strong it is. */

enum { kWidth = 512, kHeight = 448, kPictureSize = kWidth * kHeight * 4 };

typedef struct ScreenBlur {
    Actor mActor;                   /* 0x00 */
    DrawCall* mDraw;                /* 0x30 */
    s32 mAlphaFrom, mAlphaTo;       /* 0x34 */
    s32 mBorderFrom, mBorderTo;     /* 0x3C */
    s32 mTime, mDuration;           /* 0x44  300 a second */
    s32 mBorder;                    /* 0x4C  the old picture is that many pixels wider on each side */
    GXColor mColor;                 /* 0x50 */
    s32 mHasPicture;                /* 0x54 */
    void* mPicture;                 /* 0x58 */
} ScreenBlur;
CHECK_SIZEOF(ScreenBlur, 0x5C);

/* what the message 2 brings */
typedef struct BlurChange {
    s32 x0_;
    s32 mAlpha;                     /* 0x4  0 to 127 */
    s32 mBorder;                    /* 0x8 */
    s32 mDuration;                  /* 0xC */
} BlurChange;

extern s32 lbl_805758F8;            /* 0 when this actor ends */


static void ScreenBlurDraw(void* data) {
    ScreenBlur* self = data;
    void* picture;
    GXTexObj texture;

    if (self != NULL) {
        picture = self->mPicture;
        if (self->mHasPicture && (f32)self->mColor.a > 0.0f) {
            GXInitTexObj(&texture, picture, kWidth, kHeight, kGXRgba8, 0, 0, 0);
            GXSetZMode(1, 3, 0);
            fn_7F2EAA28();
            fn_8004D870();
            fn_7F2EADBC(&texture, -self->mBorder * (kWidth * 16) / kWidth, -self->mBorder * (kHeight * 16) / kHeight,
                        (self->mBorder + kWidth) * (kWidth * 16) / kWidth, (self->mBorder + kHeight) * (kHeight * 16) / kHeight,
                        self->mColor);
            fn_8004D990();
            GXSetZMode(1, 3, 1);
        }
        if ((f32)self->mColor.a == 0.0f) {
            self->mHasPicture = 0;
        } else {
            GXSetTexCopySrc(0, 0, kWidth, kHeight);
            GXSetTexCopyDst(kWidth, kHeight, kGXRgba8, 0);
            GXCopyTex(picture, 0);
            GXPixModeSync();
            self->mHasPicture = 1;
        }
    }
}

static s32 Between(f32 from, f32 to, f32 at, f32 all);

static void ScreenBlurUpdate(ScreenBlur* self) {
    s32 alpha;

    if (!(gPause & 6)) {
        self->mTime += (gFrameTicks + 1) * 5;
        if (self->mTime > self->mDuration) {
            self->mTime = self->mDuration;
        }
    }
    alpha = Between(self->mAlphaFrom, self->mAlphaTo, self->mTime, self->mDuration);
    self->mBorder = Between(self->mBorderFrom, self->mBorderTo, self->mTime, self->mDuration);
    self->mColor.r = 255;
    self->mColor.g = 255;
    self->mColor.b = 255;
    self->mColor.a = alpha;
}

static s32 Between(f32 from, f32 to, f32 at, f32 all) {
    return from + (to - from) * (at / all);
}

static void ScreenBlurEnd(ScreenBlur* self) {
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
    lbl_805758F8 = 0;
}

static s32 ScreenBlurInit(ScreenBlur* self, s32 kind) {
    self->mDraw = NULL;
    self->mDraw = DrawCallNew(0x20 | kDrawCallWorld, 4, fn_7F234510(kind));
    self->mHasPicture = 0;
    if (self->mDraw == NULL) {
        return -1;
    }
    DrawCallShow(self->mDraw);
    DrawCallSet(self->mDraw, ScreenBlurDraw, self);
    self->mPicture = ResidentShare(1, kPictureSize, 8);
    DCFlushRange(self->mPicture, kPictureSize);
    return 0;
}

static void ScreenBlurChange(ScreenBlur* self, s32 alphaFrom, s32 alphaTo, s32 borderFrom, s32 borderTo, s32 duration) {
    if (duration == 0) {
        duration = 1;
    }
    self->mAlphaFrom = alphaFrom;
    self->mAlphaTo = alphaTo;
    self->mBorderFrom = borderFrom;
    self->mBorderTo = borderTo;
    self->mDuration = duration;
    self->mTime = 0;
}

/* 0: shown, 1: hidden, 2: a BlurChange */
static s32 ScreenBlurMessage(ScreenBlur* self, s32 message, BlurChange* change) {
    switch (message) {
    case 0:
        self->mDraw->mFlags &= ~kDrawCallNotIn;
        break;
    case 1:
        self->mDraw->mFlags |= kDrawCallNotIn;
        break;
    case 2: {
        s32 alpha = change->mAlpha * 2;
        s32 border = change->mBorder;
        s32 alphaNow = Between(self->mAlphaFrom, self->mAlphaTo, self->mTime, self->mDuration);
        s32 borderNow = Between(self->mBorderFrom, self->mBorderTo, self->mTime, self->mDuration);

        if (alpha > 255) {
            alpha = 255;
        }
        ScreenBlurChange(self, alphaNow, alpha, borderNow, border, change->mDuration);
        break;
    }
    default:
        return ActorDefaultMessage(self, message, (s32)change);
    }
    return 0;
}

void* NewScreenBlur(s32 kind) {
    ScreenBlur* self = ActorNew(10, 0x2000, sizeof(ScreenBlur), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScreenBlurUpdate, (ActorFunc)ScreenBlurEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mDraw = NULL;
        ScreenBlurChange(self, 0, 0, 0, 0, 1);
        if (ScreenBlurInit(self, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)ScreenBlurMessage);
    }
    return self;
}
