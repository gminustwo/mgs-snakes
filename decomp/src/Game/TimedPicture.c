#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Game/Picture.h"
#include "Game/TimedPicture.h"

/* A picture on the screen that comes, stays a while and goes. */

enum { kPhaseComes = 0, kPhaseStays = 1, kPhaseGoes = 2 };

enum {                              /* the option f */
    kRightOfPlace = 1,              /* the place is its right edge, */
    kBottomAtPlace = 2,             /* its lower one, */
    kMiddleAtPlace = 0x10,          /* or its middle */
    kBlend = 0xF000
};

typedef struct TimedPicture {
    Actor mActor;                   /* 0x00 */
    MantisPicture* mPicture;        /* 0x30 */
    s32 mIsMain;                    /* 0x34  the option l */
    s16 mSolid;                     /* 0x38  0 to 0x80 */
    s16 mPhase;                     /* 0x3A */
    s16 mFrames;                    /* 0x3C  of the phase */
    s16 mTimes[3];                  /* 0x3E  what is left of each */
} TimedPicture;
CHECK_SIZEOF(TimedPicture, 0x44);

extern s32 lbl_8057F6E0;            /* 1: one with the option l is there */

static void TimedPictureUpdate(TimedPicture* self) {
    s32 solid = self->mSolid;

    if (PlayHasStopped()) {
        ActorEnd(self);
    }
    if (gPause & 0x1F) {
        return;
    }
    self->mTimes[self->mPhase] -= gFrameTicks + 1;
    switch (self->mPhase) {
    case kPhaseComes:
        solid = (f32)solid * (f32)(self->mFrames - self->mTimes[0]) / (f32)self->mFrames;
        if (solid > 0x80) {
            solid = 0x80;
        }
        if (self->mTimes[0] < 0) {
            self->mFrames = self->mTimes[2];
            self->mPhase = kPhaseStays;
        }
        break;
    case kPhaseStays:
        if (self->mTimes[1] < 0) {
            self->mPhase = kPhaseGoes;
        }
        break;
    case kPhaseGoes:
        solid = (f32)solid * (f32)self->mTimes[2] / (f32)self->mFrames;
        if (solid < 0) {
            solid = 0;
        }
        if (self->mTimes[2] < 0) {
            ActorEnd(self);
        }
        break;
    }
    *(u32*)&self->mPicture->r = solid | 0xC0C0C000;
}

static void TimedPictureEnd(TimedPicture* self) {
    if (self->mPicture != NULL) {
        fn_7F2E18D4(self->mPicture);
    }
    if (self->mIsMain != 0) {
        lbl_8057F6E0 = 0;
    }
}

static s32 TimedPictureInit(TimedPicture* self) {
    Pair place;
    s32 width, height;
    f32 scaleX, scaleY;
    s32 texture, set, flags;

    self->mPhase = kPhaseComes;
    texture = ScriptNumber('t', 0);
    set = ScriptNumber('x', 0);
    self->mPicture = fn_7F2E17D4(kPictureTexture, 4, NULL);
    if (self->mPicture == NULL) {
        return -1;
    }
    fn_7F2E3F94(self->mPicture, set, fn_7F2E425C(texture));
    if (ScriptFind('p') != NULL) {
        place.x = ScriptNextNumber();
        place.y = ScriptNextNumber();
    } else {
        place.y = place.x = 0.0f;
    }
    if (ScriptFind('s') != NULL) {
        width = ScriptNextNumber();
        height = ScriptNextNumber();
    } else {
        TextureImageSize(&width, &height, NULL, NULL, &self->mPicture->mTexture);
    }
    if (ScriptFind('b') != NULL) {
        scaleX = 0.0001f * ScriptNextNumber();
        scaleY = 0.0001f * ScriptNextNumber();
    } else {
        scaleY = scaleX = 1.0f;
    }
    if (ScriptFind('c') != NULL) {
        self->mTimes[0] = ScriptNextNumber();
        self->mTimes[1] = ScriptNextNumber();
        self->mTimes[2] = ScriptNextNumber();
    } else {
        self->mTimes[0] = 64;
        self->mTimes[1] = 128;
        self->mTimes[2] = 64;
    }
    self->mSolid = ScriptNumber('a', 0x80);
    flags = ScriptNumber('f', 0);
    if (flags & kMiddleAtPlace) {
        place.x -= 0.5f * width * scaleX;
        place.y -= 0.5f * height * scaleY;
    } else {
        if (flags & kRightOfPlace) {
            place.x -= width;
        }
        if (flags & kBottomAtPlace) {
            place.y -= height;
        }
    }
    self->mIsMain = 0;
    if (ScriptFind('l') != NULL) {
        self->mIsMain = 1;
        lbl_8057F6E0 = 1;
    }
    fn_7F2E1CD4(self->mPicture, &place);
    fn_7F2E1D00(self->mPicture, width * scaleX, height * scaleY);
    self->mPicture->mFlags |= 1;
    switch (flags & kBlend) {
    case 0:
        self->mPicture->mAlpha = 0x44;
        break;
    case 0x1000:
        self->mPicture->mAlpha = 0x48;
        break;
    case 0x2000:
        self->mPicture->mAlpha = 0x42;
        break;
    default:
        self->mPicture->mAlpha = 0x44;
        break;
    }
    *(u32*)&self->mPicture->r = 0x80808000;
    self->mFrames = self->mTimes[0];
    self->mPicture->mFlags &= ~kPictureUnseen;
    return 0;
}

void* fn_7F21BBD8(s32 name) {
    TimedPicture* self;

    self = ActorNew(9, 0x2000, sizeof(TimedPicture), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)TimedPictureUpdate, (ActorFunc)TimedPictureEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (TimedPictureInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorEndOn(self, name);
    }
    return self;
}
