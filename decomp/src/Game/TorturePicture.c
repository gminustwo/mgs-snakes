#include "Game/Font.h"
#include "Game/MantisBoss.h"
#include "Game/Torture.h"

/* The picture over the torture's screen that tells which button to press (a guess), one for each language. */

enum { kPictureHidden = 0x8000 };

void fn_7F0A82EC(Torture* self) {
    MantisPicture* picture;
    s32 texture;

    self->mPictureTextures = fn_7F2E425C(0xDC0537);
    self->mPicture = fn_7F2E17D4(5, 4, NULL);
    switch (GameLanguage) {
    case 0:
        texture = 0xC28DA0;
        break;
    case 1:
        texture = 0xC28DA0;
        break;
    case 2:
        texture = 0x368F50;
        break;
    case 3:
        texture = 0x368F51;
        break;
    case 4:
        texture = 0x368F53;
        break;
    case 5:
        texture = 0x368F5D;
        break;
    case 6:
        texture = 0xC28DA0;
        break;
    case 7:
        texture = 0x368F54;
        break;
    default:
        texture = -1;
        break;
    }
    if (texture != -1) {
        fn_7F2E3F94(self->mPicture, texture, self->mPictureTextures);
    }
    fn_7F2E1CD4(self->mPicture, &(Pair){352.0f, 10.0f});
    fn_7F2E1D00(self->mPicture, 150.0f, 45.0f);
    fn_7F2E1D24(self->mPicture, 255, 255, 255, 255);
    fn_7F2E1578(self->mPicture, 1);
    picture = self->mPicture;
    picture->mFlags &= ~kPictureHidden;
}

void fn_7F0A844C(Torture* self) {
    MantisPicture* picture = self->mPicture;

    if (picture != NULL) {
        picture->mFlags |= kPictureHidden;
    }
}
