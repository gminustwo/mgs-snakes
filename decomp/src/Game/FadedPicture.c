#include "Engine/Actor.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Game/Layout.h"
#include "Game/Picture.h"
#include "Game/StatusSet.h"
#include "Game/TitleScreen.h"

/* A picture over the whole screen that a script shows: it comes up, stays, goes, and then a function of the script is called. A button
   may cut it short. */

typedef struct FadedPicture {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    s32 mTime;                      /* 0x34  frames */
    u8 x38_[4];
    s32 mUp;                        /* 0x3C  when it is all there, */
    s32 mStays;                     /* 0x40  begins to go, */
    s32 mEnd;                       /* 0x44  is gone */
    s32 mCall;                      /* 0x48  the function; 0, 1: none */
    s32 mWasCut;                    /* 0x4C  its first argument */
    Picture* mPicture;              /* 0x50 */
    s32 mSet;                       /* 0x54 */
    s32 mSetName;                   /* 0x58 */
    s32 mTexture;                   /* 0x5C */
    u8 mIsLeft;                     /* 0x60  buttons are not looked at */
} FadedPicture;
CHECK_SIZEOF(FadedPicture, 0x64);

#define SET_ALPHA(picture, alpha) *(s32*)&(picture)->r = (s32)((u32)(alpha) | ~0xFFLL)

static void FadedPictureCall(FadedPicture* self) {
    s32 values[8];
    ScriptArgs args;

    if (self->mCall != 0 && self->mCall != 1) {
        args.mCount = 6;            /* only the first one is set: the game's mistake */
        args.mValues = values;
        values[0] = self->mWasCut;
        ScriptCall(self->mCall, &args);
    }
}

/* 1: it is over */
static s32 FadedPictureStep(FadedPicture* self) {
    if (!self->mIsLeft && lbl_80581388 && GvPads[0].mPressed & 0x100000) {
        self->mWasCut = 1;
    }
    if (self->mTime == 0) {
        self->mPicture->mFlags &= ~kPictureUnseen;
    } else if (self->mTime > self->mEnd) {
        self->mPicture->mFlags |= kPictureUnseen;
        return 1;
    }
    if (self->mTime < self->mUp) {
        SET_ALPHA(self->mPicture, self->mTime * 128 / self->mUp);
    } else if (self->mTime < self->mStays) {
        SET_ALPHA(self->mPicture, 0x80);
        if (self->mWasCut) {
            self->mTime = self->mStays;
        }
    } else if (self->mTime < self->mEnd) {
        SET_ALPHA(self->mPicture, (self->mEnd - self->mTime) * 128 / (self->mEnd - self->mStays));
    } else {
        SET_ALPHA(self->mPicture, 0);
    }
    return 0;
}

static void FadedPictureUpdate(FadedPicture* self) {
    if (FadedPictureStep(self)) {
        if (self->mPicture != NULL) {
            fn_7F2E18D4(self->mPicture);
        }
        fn_7F2E4330(self->mSet);
        FadedPictureCall(self);
        ActorEnd(self);
    }
    self->mTime++;
}

static void FadedPictureEnd(FadedPicture* self) {
}

static void FadedPictureRead(FadedPicture* self) {
    if (ScriptFind('p') != NULL) {
        self->mCall = ScriptNextNumber();
    }
    if (ScriptFind('t') != NULL) {
        self->mUp = ScriptNextNumber();
        self->mStays = self->mUp + ScriptNextNumber();
        self->mEnd = self->mStays + ScriptNextNumber();
    }
    if (ScriptFind('b') != NULL) {
        self->mSetName = ScriptNextNumber();
        self->mTexture = ScriptNextNumber();
    }
    if (ScriptFind('d') != NULL) {
        self->mIsLeft = 1;
    } else {
        self->mIsLeft = 0;
    }
}

static void FadedPictureInit(FadedPicture* self) {
    FadedPictureRead(self);
    self->mSet = fn_7F2E425C(self->mSetName);
    self->mPicture = fn_7F2E17D4(kPictureTexture, 4, NULL);
    fn_7F2E3F94(self->mPicture, self->mTexture, self->mSet);
    {
        Pair corner = {0.0f, 0.0f};

        fn_7F2E1CD4(self->mPicture, &corner);
    }
    fn_7F2E1D00(self->mPicture, 512.0f, 384.0f);
    self->mPicture->mAlpha = 0x44;
    self->mPicture->mFlags |= 1;
    if (self->mUp != 0) {
        SET_ALPHA(self->mPicture, 0);
    } else {
        SET_ALPHA(self->mPicture, 0x80);
    }
}

void* FadedPictureScript(s32 name) {
    FadedPicture* self = ActorNew(6, 0x2000, sizeof(FadedPicture), 0);

    if (self != NULL) {
        self->mName = name;
        self->mUp = 0x40;
        self->mStays = 0xB8;
        self->mEnd = 0xF8;
        ActorSetFuncs(self, (ActorFunc)FadedPictureUpdate, (ActorFunc)FadedPictureEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        FadedPictureInit(self);
        GameStatusSet(0x200);
    }
    return self;
}
