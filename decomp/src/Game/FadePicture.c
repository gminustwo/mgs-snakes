#include "Engine/Actor.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Game/FadePicture.h"
#include "Game/Particles.h"
#include "Game/Picture.h"

/* A picture on the screen that fades in and out when its owner, a scene, says so. */

enum { kPhaseComes = 1, kPhaseStays = 2, kPhaseGoes = 3 };

typedef struct FadePicture {
    Actor mActor;                   /* 0x00 */
    s32 mX, mY;                     /* 0x30 */
    f32 mScaleX, mScaleY;           /* 0x38 */
    s32 mTextureName;               /* 0x40 */
    s32 mAlpha;                     /* 0x44  0 to 255 */
    s32 mWidth, mHeight;            /* 0x48  the texture's */
    s32 mFrames;                    /* 0x50  how long it takes to come or go */
    s32 mAge;                       /* 0x54  of that phase */
    Texture* mTexture;              /* 0x58 */
    MantisPicture* mPicture;        /* 0x5C */
    Phases mPhases;                 /* 0x60 */
} FadePicture;
CHECK_SIZEOF(FadePicture, 0x74);

static u8 FadePictureRun(FadePicture* self);

static void FadePictureUpdate(FadePicture* self) {
    if (!FadePictureRun(self)) {
        ActorEnd(self);
    }
}

static void FadePictureEnd(FadePicture* self) {
    fn_7F2E18D4(self->mPicture);
}

static u8 FadePictureRun(FadePicture* self) {
    PhasesRun(&self->mPhases);
    return 1;
}

static void FadePictureComes(FadePicture* self, s32 frames) {
    self->mFrames = frames;
    PhasesBegin(&self->mPhases, kPhaseComes);
}

static void FadePictureGoes(FadePicture* self, s32 frames) {
    self->mFrames = frames;
    PhasesBegin(&self->mPhases, kPhaseGoes);
}

static void FadePictureSet(FadePicture* self) {
    Pair place;

    place.x = self->mX;
    place.y = self->mY;
    fn_7F2E1CD4(self->mPicture, &place);
    *(u32*)&self->mPicture->r = (u32)(self->mAlpha / 2) | ~0xFFLL;
}

static void FadePictureShow(FadePicture* self, u8 isShown) {
    if (isShown) {
        self->mPicture->mFlags &= ~kPictureUnseen;
    } else {
        self->mPicture->mFlags |= kPictureUnseen;
    }
}

static void ComesBegin(void* data) {
    FadePicture* self = data;

    self->mAlpha = 0;
    self->mAge = 0;
    FadePictureShow(self, 1);
}

static u8 ComesFrame(void* data) {
    FadePicture* self = data;

    self->mAlpha = self->mAge * 255 / (self->mFrames - 1);
    if (self->mAlpha < 0) {
        self->mAlpha = 0;
    } else if (self->mAlpha > 255) {
        self->mAlpha = 255;
    }
    FadePictureSet(self);
    if (self->mAge >= self->mFrames - 1) {
        PhasesBegin(&self->mPhases, kPhaseStays);
        return 1;
    }
    self->mAge += gFrameTicks + 1;
    return 1;
}

static void StaysBegin(void* data) {
    FadePictureShow(data, 1);
}

static u8 StaysFrame(void* data) {
    FadePicture* self = data;

    self->mAlpha = 255;
    FadePictureSet(self);
    return 1;
}

static void GoesBegin(void* data) {
    FadePicture* self = data;

    self->mAlpha = 255;
    self->mAge = 0;
    FadePictureShow(self, 1);
}

static u8 GoesFrame(void* data) {
    FadePicture* self = data;

    self->mAlpha = 255 - self->mAge * 255 / (self->mFrames - 1);
    if (self->mAlpha < 0) {
        self->mAlpha = 0;
    } else if (self->mAlpha > 255) {
        self->mAlpha = 255;
    }
    FadePictureSet(self);
    if (self->mAge >= self->mFrames - 1) {
        FadePictureShow(self, 0);
        PhasesBegin(&self->mPhases, 0);
        return 1;
    }
    self->mAge += gFrameTicks + 1;
    return 1;
}

static PhaseFuncs sPhases[4] = {{NULL, NULL}, {ComesBegin, ComesFrame}, {StaysBegin, StaysFrame}, {GoesBegin, GoesFrame}};

static s32 FadePictureInit(FadePicture* self, s32 x, s32 y, f32 scaleX, f32 scaleY, s32 texture) {
    Pair place;

    self->mX = x;
    self->mY = y;
    self->mScaleX = scaleX;
    self->mScaleY = scaleY;
    self->mTextureName = texture;
    self->mWidth = 100;
    self->mHeight = 100;
    self->mFrames = 0;
    self->mAge = 0;
    self->mTexture = NULL;
    self->mPicture = NULL;
    PhasesInit(&self->mPhases, self, sPhases, 4);
    self->mPicture = fn_7F2E17D4(kPictureTexture, 4, NULL);
    self->mTexture = TextureFind(self->mTextureName);
    fn_7F2E3F94(self->mPicture, self->mTexture->mName, fn_7F2E425C(self->mTexture->mArchive));
    TextureImageSize(&self->mWidth, &self->mHeight, NULL, NULL, &self->mPicture->mTexture);
    place.x = self->mX;
    place.y = self->mY;
    fn_7F2E1CD4(self->mPicture, &place);
    fn_7F2E1D00(self->mPicture, self->mWidth * self->mScaleX, self->mHeight * self->mScaleY);
    self->mPicture->mAlpha = 0x44;
    self->mPicture->mFlags |= kPictureBlends;
    *(u32*)&self->mPicture->r = (u32)self->mAlpha | ~0xFFLL;
    self->mPicture->mFlags |= kPictureUnseen;
    return 0;
}

static s32 FadePictureMessage(FadePicture* self, s32 message, s32 value) {
    switch (message) {
    case kPictureComes:
        FadePictureComes(self, ((s32*)value)[1] * 60 / 300);
        break;
    case kPictureGoes:
        FadePictureGoes(self, ((s32*)value)[1] * 60 / 300);
        break;
    case 0x8000:
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewFadePicture(s32 x, s32 y, f32 scaleX, f32 scaleY, s32 texture) {
    FadePicture* self = ActorNew(6, kActorNoLowMemory, sizeof(FadePicture), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FadePictureUpdate, (ActorFunc)FadePictureEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (FadePictureInit(self, x, y, scaleX, scaleY, texture) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)FadePictureMessage);
    }
    return self;
}
