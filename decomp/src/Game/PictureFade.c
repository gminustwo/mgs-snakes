#include "Engine/Actor.h"
#include "Engine/Display.h"
#include "Engine/DrawCall.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resident.h"
#include "Engine/System.h"
#include "Engine/ViewClear.h"
#include "Engine/gcn_dgd.h"
#include "Game/DemoEffects.h"
#include "Game/Effects.h"
#include "Game/SceneActors.h"
#include "Sdk/GX.h"

/* The last picture stays on the screen and fades away over the new ones: once, for a soft cut, or again and again, so that everything
   leaves a trail. Times are 300 a second. */

enum { kWidth = 512, kHeight = 448, kTicksPerFrame = 5 };

enum { kFadeOnce = 0, kFadeAgain = 1 };

typedef struct PictureFade {
    Actor mActor;                   /* 0x00 */
    DrawCall* mDraw;                /* 0x30 */
    s32 mTime;                      /* 0x34 */
    s32 mLeft;                      /* 0x38  of it */
    s32 mTakes;                     /* 0x3C  1: the next picture is kept */
    u8* mPicture;                   /* 0x40 */
    s32 mKind;                      /* 0x44 */
    s32 mPeriod;                    /* 0x48  the rest only for kFadeAgain: how often a new picture is taken */
    s32 mAlphaTime;                 /* 0x4C  0: it doesn't get darker */
    s32 mColorTime;                 /* 0x50 */
    s32 mSince;                     /* 0x54 */
    s32 mAlphaLeft;                 /* 0x58 */
    s32 mColorLeft;                 /* 0x5C */
    s32 mAlpha;                     /* 0x60  up to 128; not used */
    s32 mGray;                      /* 0x64  up to 128: all four parts of the color */
    s32 x68_;                       /* 0x68 */
    u8 x6c_[0x10];
    GXColor mColor;                 /* 0x7C */
    GXTexObj mTexture;              /* 0x80 */
} PictureFade;
CHECK_SIZEOF(PictureFade, 0xA0);

static s8 sIsOn;                    /* 805757F0 */


/* A DrawCallFunc. */
static void PictureFadeDraw(PictureFade* self) {
    if (self == NULL) {
        return;
    }
    if ((f64)self->mColor.a > 0.0) {
        if (self->mTakes != 0) {
            if (lbl_805732DC) {
                GXSetTexCopySrc(0, 0, kWidth, kHeight);
                GXSetTexCopyDst(kWidth, kHeight, kGXRgba8, 0);
                GXInitTexObj(&self->mTexture, self->mPicture, kWidth, kHeight, kGXRgba8, 0, 0, 0);
                GXInitTexObjLOD(&self->mTexture, 1, 1, 0.0f, 0.0f, 0.0f, 0, 0, 0);
                GXCopyTex(self->mPicture, 0);
                GXPixModeSync();
            } else {
                self->mPicture = fn_8004C490(0, 1, 0);
                GXInitTexObj(&self->mTexture, self->mPicture, kWidth / 2, kHeight / 2, 4, 0, 0, 0);
            }
            self->mTakes = 0;
        }
        GXSetZMode(1, 3, 0);
        fn_7F2EAA28();
        fn_8004D870();
        fn_7F2EAB18(&self->mTexture, 0, 0, kWidth * 16, kHeight * 16, self->mColor);
        fn_8004D990();
        GXSetZMode(1, 3, 1);
    }
}

static void ColorFromNumber(GXColor* to, u32 color);

static void PictureFadeUpdate(PictureFade* self) {
    u32 color;

    if (self->mTakes != 0) {
        self->mDraw->mFlags &= ~0x100;
    }
    if (gPause == 0) {
        self->mLeft -= gFrameTicks * kTicksPerFrame + kTicksPerFrame;
        if (self->mLeft < 0) {
            self->mLeft = 0;
        }
    }
    switch (self->mKind) {
    case kFadeOnce:
        color = self->mLeft * 255 / self->mTime << 24 | 0x808080;
        break;
    case kFadeAgain:
    default:
        if (gPause == 0) {
            self->mSince += gFrameTicks * kTicksPerFrame + kTicksPerFrame;
            self->mAlphaLeft -= gFrameTicks * kTicksPerFrame + kTicksPerFrame;
            self->mColorLeft -= gFrameTicks * kTicksPerFrame + kTicksPerFrame;
            if (self->mSince > self->mPeriod) {
                self->mSince -= self->mPeriod;
                self->mAlphaLeft = self->mAlphaTime;
                self->mColorLeft = self->mColorTime;
                self->mDraw->mFlags |= 0x100;
                self->mTakes = 1;
            }
            if (self->mAlphaLeft < 0) {
                self->mAlphaLeft = 0;
            }
            if (self->mAlphaTime != 0) {
                self->mAlpha = self->mAlphaLeft * 128 / self->mAlphaTime;
            } else {
                self->mAlpha = 128;
            }
            if (self->mColorLeft < 0) {
                self->mColorLeft = 0;
            }
            if (self->mColorTime != 0) {
                self->mGray = self->mColorLeft * 128 / self->mColorTime;
            } else {
                self->mGray = 128;
            }
        }
        color = self->mGray << 24 | (self->mGray << 16 | (self->mGray | self->mGray << 8));
        break;
    }
    ColorFromNumber(&self->mColor, color);
    if (self->mLeft == 0) {
        ActorEnd(self);
    }
}

/* red is the lowest byte */
static void ColorFromNumber(GXColor* to, u32 color) {
    to->r = color;
    to->g = color >> 8;
    to->b = color >> 16;
    to->a = color >> 24;
}

static void PictureFadeEnd(PictureFade* self) {
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
    if (!lbl_805732DC) {
        fn_8004B850(0, 0);
        sIsOn = 0;
    }
}

static s32 PictureFadeInit(PictureFade* self, s32 time, s32 r5) {
    self->mTime = time;
    self->mLeft = time;
    self->mTakes = 1;
    self->mDraw = NULL;
    self->mDraw = DrawCallNew(kDrawCallLast, 4, 127);
    if (self->mDraw == NULL) {
        return -1;
    }
    DrawCallShow(self->mDraw);
    DrawCallSet(self->mDraw, (DrawCallFunc)PictureFadeDraw, self);
    if (lbl_805732DC) {
        self->mPicture = ResidentShare(0, kWidth * kHeight * 4, 4);
    } else {
        fn_8004B7D8(0, 9);
        fn_8004B850(0, 1);
        sIsOn = 1;
    }
    return 0;
}

/* NewPictureFade. Others call it, too. */
void* fn_7F1A74DC(s32 time) {
    PictureFade* self = ActorNew(10, 0x2000, sizeof(PictureFade), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)PictureFadeUpdate, (ActorFunc)PictureFadeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (PictureFadeInit(self, time, 0) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* NewPictureTrail(s32 time, s32 period, s32 fadeColor, s32 fadeAlpha, s32 r7) {
    PictureFade* self;

    if (fadeColor == 0 && fadeAlpha == 0 && r7 == 0) {
        return NewStutter(time, period / 10);
    }
    self = ActorNew(10, 0x2000, sizeof(PictureFade), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)PictureFadeUpdate, (ActorFunc)PictureFadeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (PictureFadeInit(self, time, r7) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mAlpha = 128;
        self->mGray = 128;
        self->mKind = kFadeAgain;
        self->mAlphaTime = fadeAlpha;
        self->mColorTime = fadeColor;
        self->mPeriod = period;
        self->mSince = 0;
        self->mAlphaLeft = fadeAlpha;
        self->mColorLeft = fadeColor;
        self->x68_ = r7;
    }
    return self;
}

s32 PictureFadeIsOn(void) {
    return sIsOn;
}
