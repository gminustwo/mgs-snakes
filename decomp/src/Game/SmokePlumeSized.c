#include "Game/SmokePlume.h"

SmokePlume* NewSmokePlumeSized(const Matrix* at, s32 life, u32 color, s32 width, s32 height, s32 inWind, s32 maps) {
    SmokePlume* self = NewSmokePlume(at, life, color);

    if (self != NULL) {
        self->mEndsItself = 1;
        if (life == -1) {
            self->mForever = 1;
        }
        self->mInWind = inWind;
        self->mHasSize = 1;
        self->mWidth = width;
        self->mHeight = height;
        PrimUseTexture(self->mPrim, maps);
    }
    return self;
}
