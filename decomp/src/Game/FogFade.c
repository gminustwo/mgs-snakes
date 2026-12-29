#include "Game/FogFade.h"
#include "Game/StageReset.h"
#include "Engine/Actor.h"
#include "Engine/System.h"
#include "Engine/View.h"
#include "Sdk/GX.h"

/* The fog goes from what it is to something else, and the graphics chip's fog is turned on and off. */

typedef struct FogPart {
    s32 mTo, mFrom;
} FogPart;

typedef struct FogFade {
    Actor mActor;                   /* 0x00 */
    FogPart mRed, mGreen, mBlue;    /* 0x30 */
    FogPart mAlpha;                 /* 0x48  not used (a guess) */
    f32 mStartFrom, mStartTo;       /* 0x50 */
    f32 mEndFrom, mEndTo;           /* 0x58 */
    s32 mTime;                      /* 0x60  frames left */
    s32 mFrames;                    /* 0x64 */
    s32 x68_;
} FogFade;
CHECK_SIZEOF(FogFade, 0x6C);

static FogFade* sFade;              /* the one there is, or NULL */

s32 gFogIsOn;
s32 gFogIsOff;


static void FogFadeUpdate(FogFade* self) {
    s32 red, green, blue;
    f32 start, end;

    if (lbl_80575D64 == 0) {
        self->mTime -= gFrameTicks;
        self->mTime--;
        if (self->mTime < 0) {
            self->mTime = 0;
        }
        red = self->mRed.mTo + self->mTime * (self->mRed.mFrom - self->mRed.mTo) / self->mFrames;
        green = self->mGreen.mTo + self->mTime * (self->mGreen.mFrom - self->mGreen.mTo) / self->mFrames;
        blue = self->mBlue.mTo + self->mTime * (self->mBlue.mFrom - self->mBlue.mTo) / self->mFrames;
        start = self->mStartTo + (f32)self->mTime * (self->mStartFrom - self->mStartTo) / (f32)self->mFrames;
        end = self->mEndTo + (f32)self->mTime * (self->mEndFrom - self->mEndTo) / (f32)self->mFrames;
        if (start == end && 0.0f != start && 0.0f != end) {
            end = 1.0f + start;
        }
        FogSetColor(red, green, blue);
        FogSetRange(start, end);
        if (self->mTime <= 0) {
            FogSetColor(self->mRed.mTo, self->mGreen.mTo, self->mBlue.mTo);
            start = self->mStartTo;
            end = self->mEndTo;
            if (start == end && 0.0f != start && 0.0f != end) {
                end = 1.0f + start;
            }
            FogSetRange(start, end);
            ActorEnd(self);
        }
    }
}

static void FogFadeEnd(FogFade* self) {
    sFade = NULL;
}

static void FogFadeInit(FogFade* self) {
    self->mRed.mTo = gFogColor.r;
    self->mGreen.mTo = gFogColor.g;
    self->mBlue.mTo = gFogColor.b;
    self->mRed.mFrom = gFogColor.r;
    self->mGreen.mFrom = gFogColor.g;
    self->mBlue.mFrom = gFogColor.b;
    self->mTime = 0;
    self->mFrames = 1;
}

static void FogFadeSet(FogFade* self, s32 red, s32 green, s32 blue, s32 time, f32 start, f32 end) {
    self->mRed.mFrom = gFogColor.r;
    self->mGreen.mFrom = gFogColor.g;
    self->mBlue.mFrom = gFogColor.b;
    self->mStartFrom = gFogStart;
    self->mEndFrom = gFogEnd;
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
    self->mStartTo = start;
    self->mEndTo = end;
    if (time <= 0) {
        FogSetColor(self->mRed.mTo, self->mGreen.mTo, self->mBlue.mTo);
        FogSetRange(self->mStartTo, self->mEndTo);
        ActorEnd(self);
    } else {
        self->mTime = time;
        self->mFrames = time;
        if (self->mFrames <= 0) {
            self->mFrames = 1;
        }
    }
}

static s32 FogFadeBegin(FogFade* self, s32 red, s32 green, s32 blue, s32 time, f32 start, f32 end) {
    FogFadeInit(self);
    FogFadeSet(self, red, green, blue, time, start, end);
    return 0;
}

void* NewFogFade(s32 red, s32 green, s32 blue, s32 time, f32 start, f32 end) {
    if (sFade == NULL) {
        FogFade* self = sFade = ActorNew(9, 0x2000, sizeof(FogFade), 0);

        if (self != NULL) {
            ActorSetFuncs(self, (ActorFunc)FogFadeUpdate, (ActorFunc)FogFadeEnd);
            self->mActor.mFlags |= 0x80;
            self->mActor.mSibling = NULL;
            self->mActor.mOwner = NULL;
            self->mActor.mChild = NULL;
            self->mActor.mMessage = ActorDefaultMessage;
            if (FogFadeBegin(self, red, green, blue, time, start, end) < 0) {
                ActorEnd(self);
                return NULL;
            }
        }
        return self;
    }
    FogFadeSet(sFade, red, green, blue, time, start, end);
    return sFade;
}

/* For what is drawn from now on. */
void fn_7F1DED48(s32 on) {
    if (gFogEnd >= 0.0) {
        if (on) {
            if (gFogIsOn == 0) {
                GXColor color;

                color.r = gFogColor.r;
                color.g = gFogColor.g;
                color.b = gFogColor.b;
                GXSetFog(kGXFogExp, gFogStart, gFogEnd, gViewNear, gViewFar, color);
                gFogIsOn = 1;
            }
            gFogIsOff = 0;
        } else {
            if (gFogIsOff == 0) {
                GXSetFog(kGXFogNone, gFogStart, gFogEnd, gViewNear, gViewFar, (GXColor){0, 0, 0, 0});
                gFogIsOff = 1;
            }
            gFogIsOn = 0;
        }
    }
}
