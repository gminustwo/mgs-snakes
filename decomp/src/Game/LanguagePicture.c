#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Game/Font.h"
#include "Game/MantisBoss.h"

/* A picture with words in it, one for each language. Messages show and hide it, and it isn't there while the game pauses. */

typedef struct LanguagePicture {
    ActorListEnd mActor;            /* 0x00 */
    s32 mName;                      /* 0x20 */
    s32 mSet;                       /* 0x24  of textures */
    MantisPicture* mPicture;        /* 0x28 */
    s32 mIsShown;                   /* 0x2C */
} LanguagePicture;
CHECK_SIZEOF(LanguagePicture, 0x30);

static s32 LanguagePictureInit(LanguagePicture* self) {
    s32 texture;

    self->mSet = fn_7F2E425C(0x9AE20E);
    self->mPicture = fn_7F2E17D4(5, 4, NULL);
    switch (GameLanguage) {
    case 0:
    case 1:
    case 6:
        texture = 0x49A2D6;
        break;
    case 2:
        texture = 0x8B656C;
        break;
    case 3:
        texture = 0x8B656D;
        break;
    case 4:
        texture = 0x8B656F;
        break;
    case 5:
        texture = 0x8B6579;
        break;
    case 7:
        texture = 0x8B6570;
        break;
    }
    fn_7F2E3F94(self->mPicture, texture, self->mSet);
    {
        Pair place = {0.0f, 0.0f};
        s32 width, height;

        place.x = 375.0f;
        place.y = 25.0f;
        fn_7F2E1CD4(self->mPicture, &place);
        TextureImageSize(&width, &height, NULL, NULL, &self->mPicture->mTexture);
        fn_7F2E1D00(self->mPicture, width, height);
        fn_7F2E1D24(self->mPicture, 255, 255, 255, 255);
        fn_7F2E1578(self->mPicture, 1);
    }
    self->mPicture->mFlags &= ~0x8000;
    self->mIsShown = 1;
    return 1;
}

static void LanguagePictureShow(LanguagePicture* self) {
    if (self->mPicture != NULL) {
        self->mPicture->mFlags &= ~0x8000;
    }
}

static void LanguagePictureHide(LanguagePicture* self) {
    if (self->mPicture != NULL) {
        self->mPicture->mFlags |= 0x8000;
    }
}

static void LanguagePictureUpdate(LanguagePicture* self) {
    Message* message;
    s32 i;
    s32 count = MessagesFor(self->mName, &message);

    for (i = count; i > 0; i--, message++) {
        switch (message->mWords[0]) {
        case 0:
            LanguagePictureShow(self);
            self->mIsShown = 1;
            break;
        case 1:
            LanguagePictureHide(self);
            self->mIsShown = 0;
            break;
        }
    }
    if (self->mIsShown) {
        if (gPause & 2) {
            LanguagePictureHide(self);
        } else {
            LanguagePictureShow(self);
        }
    }
}

static void LanguagePictureEnd(LanguagePicture* self) {
    fn_7F2E18D4(self->mPicture);
    self->mPicture = NULL;
}

void* NewLanguagePicture(s32 name) {
    LanguagePicture* self = ActorNew(3, 0x2000, sizeof(LanguagePicture), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LanguagePictureUpdate, (ActorFunc)LanguagePictureEnd);
        self->mName = name;
        if (LanguagePictureInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
