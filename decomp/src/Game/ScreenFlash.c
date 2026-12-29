#include "Game/ScreenFlash.h"
#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Engine/System.h"
#include "Engine/ViewClear.h"
#include "Engine/gcn_dgd.h"

/* The same as Game/ScreenTint.c, which is a script's command. */

enum { kChannel = 4 };              /* the last one, where it is drawn */
enum { kOver = -4 };                /* mTime */

/* one of the color's four values */
typedef struct FadePart {
    s32 mTo, mFrom;
} FadePart;

typedef struct ScreenFlash {
    Actor mActor;                   /* 0x00 */
    FadePart mRed, mGreen, mBlue, mAlpha;                   /* 0x30 */
    s32 mTime;                      /* 0x50  counts down to 0, where it is at mTo, and on to kOver */
    s32 mFrames;                    /* 0x54 */
    DrawCall* mDraw;                /* 0x58 */
    s32 mNowRed, mNowGreen, mNowBlue, mNowAlpha;            /* 0x5C */
} ScreenFlash;
CHECK_SIZEOF(ScreenFlash, 0x6C);

static ScreenFlash* sFlash;         /* the one there is, or NULL. It stays, unseen */

static void ScreenFlashUpdate(ScreenFlash* self) {
    s32 time;

    if (self->mTime < kOver) {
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
    if (self->mTime > kOver) {
        self->mTime -= gFrameTicks;
        self->mTime--;
        if (self->mTime < kOver) {
            self->mTime = kOver;
        }
    } else {
        self->mTime = kOver;
    }
}

static void ScreenFlashEnd(ScreenFlash* self) {
    DrawCallHide(self->mDraw);
    DrawCallFree(self->mDraw);
    sFlash = NULL;
}

static void ScreenFlashDraw(void* data) {
    ScreenFlash* self = data;

    if (self != NULL) {
        u8 alpha = self->mNowAlpha;

        if (alpha != 0) {
            alpha = alpha * 2 - 1;
        }
        fn_7F2EA944();
        fn_7F2EAEA0(0, 0, 512 * 16, 448 * 16, (GXColor){self->mNowRed, self->mNowGreen, self->mNowBlue, alpha});
    }
}

static s32 ScreenFlashInit(ScreenFlash* self) {
    DrawCall* draw;

    self->mDraw = draw = DrawCallNew(kDrawCallLast, 2, 96);
    if (draw == NULL) {
        return -1;
    }
    self->mDraw->mFlags |= kDrawCallNotIn << kChannel;
    DrawCallShow(draw);
    DrawCallSet(draw, ScreenFlashDraw, self);
    self->mRed.mTo = 0;
    self->mGreen.mTo = 0;
    self->mBlue.mTo = 0;
    self->mAlpha.mTo = 0;
    self->mTime = kOver;
    self->mFrames = 1;
    return 0;
}

/* From the color it has now to this one. */
static void ScreenFlashSet(ScreenFlash* self, s32 red, s32 green, s32 blue, s32 alpha, s32 frames) {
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
    self->mFrames = frames;
    if (self->mFrames < 1) {
        self->mFrames = 1;
    }
}

static s32 ScreenFlashBegin(ScreenFlash* self, s32 red, s32 green, s32 blue, s32 alpha, s32 frames) {
    ScreenFlashSet(self, red, green, blue, alpha, frames);
    return 0;
}

void* NewScreenFlash(s32 red, s32 green, s32 blue, s32 alpha, s32 toRed, s32 toGreen, s32 toBlue, s32 toAlpha, s32 frames) {
    if (frames > 3) {
        frames -= 3;
    }
    if (sFlash == NULL) {
        ScreenFlash* self = sFlash = ActorNew(9, 0x2000, sizeof(ScreenFlash), 0);

        if (self != NULL) {
            ActorSetFuncs(self, (ActorFunc)ScreenFlashUpdate, (ActorFunc)ScreenFlashEnd);
            self->mActor.mFlags |= 0x80;
            self->mActor.mSibling = NULL;
            self->mActor.mOwner = NULL;
            self->mActor.mChild = NULL;
            self->mActor.mMessage = ActorDefaultMessage;
            if (ScreenFlashInit(self) < 0) {
                ActorEnd(self);
                return NULL;
            }
            self->mNowRed = red;
            self->mNowGreen = green;
            self->mNowBlue = blue;
            self->mNowAlpha = alpha;
            if (ScreenFlashBegin(self, toRed, toGreen, toBlue, toAlpha, frames) < 0) {
                ActorEnd(self);
                return NULL;
            }
        }
        return self;
    }
    sFlash->mNowRed = red;
    sFlash->mNowGreen = green;
    sFlash->mNowBlue = blue;
    sFlash->mNowAlpha = alpha;
    ScreenFlashSet(sFlash, toRed, toGreen, toBlue, toAlpha, frames);
    return sFlash;
}
