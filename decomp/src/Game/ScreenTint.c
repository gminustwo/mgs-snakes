#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/ViewClear.h"
#include "Engine/gcn_dgd.h"

/* A script's command: a color over the whole picture that changes to another one. The same from C is Game/ScreenFlash.c. */

enum { kChannel = 4 };              /* the last one, where it is drawn */
enum { kOver = -4 };                /* mTime */

/* one of the color's four values */
typedef struct FadePart {
    s32 mTo, mFrom;
} FadePart;

typedef struct ScreenTint {
    Actor mActor;                   /* 0x00 */
    FadePart mRed, mGreen, mBlue, mAlpha;                   /* 0x30 */
    s32 mTime;                      /* 0x50  counts down to 0, where it is at mTo, and on to kOver */
    s32 mFrames;                    /* 0x54 */
    DrawCall* mDraw;                /* 0x58 */
    s32 x5c_;
    s32 mNowRed, mNowGreen, mNowBlue, mNowAlpha;            /* 0x60 */
    s32 mScript;                    /* 0x70  a function of the script, called at the end; -1: none */
    s32 mIsLater;                   /* 0x74  option s: another place among what is drawn */
    s32 mWasLater;                  /* 0x78  what mDraw was made for */
} ScreenTint;
CHECK_SIZEOF(ScreenTint, 0x7C);

static ScreenTint* sTint;           /* the one there is, or NULL */

static void ScreenTintDraw(void* data) {
    ScreenTint* self = data;

    if (self != NULL) {
        fn_7F2EA944();
        fn_7F2EAEA0(0, 0, 512 * 16, 448 * 16, (GXColor){self->mNowRed, self->mNowGreen, self->mNowBlue, self->mNowAlpha});
    }
}

static void ScreenTintUpdate(ScreenTint* self) {
    s32 time;

    if (self->mTime > kOver) {
        self->mTime -= gFrameTicks;
        self->mTime--;
        if (self->mTime <= kOver) {
            self->mTime = kOver;
        }
    } else {
        self->mTime = kOver;
    }
    time = self->mTime;
    if (time < 0) {
        time = 0;
    }
    self->mNowRed = self->mRed.mTo + time * (self->mRed.mFrom - self->mRed.mTo) / self->mFrames;
    self->mNowGreen = self->mGreen.mTo + time * (self->mGreen.mFrom - self->mGreen.mTo) / self->mFrames;
    self->mNowBlue = self->mBlue.mTo + time * (self->mBlue.mFrom - self->mBlue.mTo) / self->mFrames;
    self->mNowAlpha = self->mAlpha.mTo + time * (self->mAlpha.mFrom - self->mAlpha.mTo) / self->mFrames;
    if (self->mNowAlpha == 0) {
        self->mDraw->mFlags |= kDrawCallNotIn << kChannel;
    } else {
        self->mDraw->mFlags &= ~(kDrawCallNotIn << kChannel);
    }
    if (self->mTime == kOver) {
        s32 script = self->mScript;

        if (script != -1) {
            self->mScript = -1;
            ScriptCall(script, NULL);
        }
    }
}

static void ScreenTintEnd(ScreenTint* self) {
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
    sTint = NULL;
}

static s32 ScreenTintInit(ScreenTint* self) {
    DrawCall* draw;

    if (!self->mIsLater) {
        draw = DrawCallNew(kDrawCallLast, 8, 250);
        self->mDraw = draw;
    } else {
        draw = DrawCallNew(kDrawCallLast, 2, 96);
        self->mDraw = draw;
    }
    if (draw == NULL) {
        return -1;
    }
    self->mDraw->mFlags |= kDrawCallNotIn << kChannel;
    DrawCallShow(draw);
    DrawCallSet(draw, ScreenTintDraw, self);
    self->mRed.mTo = 0;
    self->mGreen.mTo = 0;
    self->mBlue.mTo = 0;
    self->mAlpha.mTo = 0;
    self->mTime = kOver;
    self->mFrames = 1;
    return 0;
}

/* From the color it has now to this one. */
static void ScreenTintSet(ScreenTint* self, s32 red, s32 green, s32 blue, s32 alpha, s32 frames) {
    if (frames <= 0) {
        frames = 1;
    }
    self->mRed.mFrom = self->mNowRed;
    self->mGreen.mFrom = self->mNowGreen;
    self->mBlue.mFrom = self->mNowBlue;
    self->mAlpha.mFrom = self->mNowAlpha;
    self->mRed.mTo = red;
    if (self->mRed.mTo > 255) {
        self->mRed.mTo = 255;
    }
    self->mGreen.mTo = green;
    if (self->mGreen.mTo > 255) {
        self->mGreen.mTo = 255;
    }
    self->mBlue.mTo = blue;
    if (self->mBlue.mTo > 255) {
        self->mBlue.mTo = 255;
    }
    self->mAlpha.mTo = alpha;
    if (self->mAlpha.mTo > 255) {
        self->mAlpha.mTo = 255;
    }
    self->mTime = frames;
    if (self->mTime < 0) {
        self->mTime = 0;
    }
    self->mFrames = frames;
    if (self->mFrames <= 0) {
        self->mFrames = 1;
    }
}

static s32 ScreenTintBegin(ScreenTint* self, s32 red, s32 green, s32 blue, s32 alpha, s32 frames) {
    ScreenTintSet(self, red, green, blue, alpha, frames);
    return 0;
}

/* Options: c the color it goes to with an alpha up to 127, i the one it begins with, t the frames, p a function of the script for the end,
   s: see mIsLater. */
void* NewScreenTint(void) {
    ScreenTint* self;
    s32 red = 0, green = 0, blue = 0, alpha = 0;
    s32 frames;

    if (ScriptFind('c')) {
        red = ScriptNextNumber();
        green = ScriptNextNumber();
        blue = ScriptNextNumber();
        alpha = ScriptNextNumber();
        if (alpha != 0) {
            alpha = alpha * 2 + 1;
        }
    }
    frames = 1;
    if (ScriptFind('t')) {
        frames = ScriptNextNumber();
    }
    if (sTint == NULL) {
        self = sTint = ActorNew(10, 0x2000, sizeof(ScreenTint), 0);

        if (self != NULL) {
            ActorSetFuncs(self, (ActorFunc)ScreenTintUpdate, (ActorFunc)ScreenTintEnd);
            self->mActor.mFlags |= 0x80;
            self->mActor.mSibling = NULL;
            self->mActor.mOwner = NULL;
            self->mActor.mChild = NULL;
            self->mActor.mMessage = ActorDefaultMessage;
            self->mIsLater = 0;
            if (ScriptFind('s')) {
                self->mIsLater = 1;
            }
            self->mWasLater = self->mIsLater;
            if (ScreenTintInit(self) < 0) {
                ActorEnd(self);
                return NULL;
            }
            if (ScriptFind('i')) {
                self->mNowRed = ScriptNextNumber();
                self->mNowGreen = ScriptNextNumber();
                self->mNowBlue = ScriptNextNumber();
                self->mNowAlpha = ScriptNextNumber();
                if (self->mNowAlpha != 0) {
                    self->mNowAlpha = self->mNowAlpha * 2 + 1;
                }
            }
            self->mScript = -1;
            if (ScriptFind('p')) {
                self->mScript = ScriptNextNumber();
            }
            if (ScreenTintBegin(self, red, green, blue, alpha, frames) < 0) {
                ActorEnd(self);
                return NULL;
            }
        }
        return self;
    }
    self = sTint;
    self->mIsLater = 0;
    if (ScriptFind('s')) {
        self->mIsLater = 1;
    }
    if (self->mWasLater != self->mIsLater) {
        self->mWasLater = self->mIsLater;
        if (self->mDraw != NULL) {
            DrawCallHide(self->mDraw);
            DrawCallFree(self->mDraw);
            self->mDraw = NULL;
        }
        if (ScreenTintInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    self->mScript = -1;
    if (ScriptFind('p')) {
        self->mScript = ScriptNextNumber();
    }
    if (ScriptFind('i')) {
        self->mNowRed = ScriptNextNumber();
        self->mNowGreen = ScriptNextNumber();
        self->mNowBlue = ScriptNextNumber();
        self->mNowAlpha = ScriptNextNumber();       /* not doubled here: a mistake, it seems */
    }
    ScreenTintSet(self, red, green, blue, alpha, frames);
    return self;
}
