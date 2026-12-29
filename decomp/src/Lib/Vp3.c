#include "Game/MovieDecoder.h"
#include "Lib/Vp3.h"
#include "Runtime/String.h"
#include "Sdk/OS.h"

/* The way from a movie to its VP3.1 decoder. */

static u8 sClamp[512];              /* 805B1448  of -128 to 383; nobody reads it */

/* 0: no memory */
static s32 Begin(Vp3** at, u32 width, u32 height) {
    *at = Vp3New();
    (*at)->mWidth = width;
    (*at)->mHeight = height;
    (*at)->mSpeed = gVp3Speed;
    if (!Vp3HasSize(*at, (*at)->mWidth, (*at)->mHeight)) {
        Vp3End(at);
        return 0;
    }
    (*at)->mLastStep = 0;
    (*at)->mSkip = 0;
    Vp3SetBlockSize(*at);
    memset((*at)->mWasCoded, 0, (*at)->mBlocks);
    return 1;
}

/* What it is given makes no difference. */
void Vp3SetFilter(Vp3* self, s32 kind, u32 value) {
    self->mFilter = 8;
}

static void GetPicture(Vp3* self, Vp3Picture* picture) {
    picture->mWidth = self->mWidth;
    picture->mHeight = self->mHeight;
    picture->mPitch = self->mPitch;
    picture->mColorWidth = (s32)self->mWidth / 2;
    picture->mColorHeight = (s32)self->mHeight / 2;
    picture->mColorPitch = self->mColorPitch;
    picture->mPlanes[0] = self->mLast + self->mFullPlanes[0];
    picture->mPlanes[1] = self->mLast + self->mFullPlanes[1];
    picture->mPlanes[2] = self->mLast + self->mFullPlanes[2];
}

static s32 DecodeFrom(Vp3* self, u8* from, s32 size, s32 width, s32 height) {
    self->mSkip = 0;
    self->x2c_ = 0;
    self->mBits.mLeft = 0;
    self->mBits.mAt = from;
    if (Vp3Decode(self) == -1) {
        return -1;
    }
    return 0;
}

static s32 End(Vp3** at) {
    if (*at != NULL) {
        Vp3FreeBlocks(*at);
        Vp3FreePictures(*at);
        Vp3End(at);
        return 1;
    }
    return 1;
}

static void ClampInit(void);

static s32 Open(MovieDecoder* self) {
    Vp3Start();
    ClampInit();
    Begin((Vp3**)&self->mWork, self->mWidth, self->mHeight);
    return 0;
}

static s32 Close(MovieDecoder* self) {
    End((Vp3**)&self->mWork);
    Vp3Stop();
    return 0;
}

/* One plane as the graphics chip wants it: in tiles of 8 x 4 pixels. */
static void CopyPlane(u8* to, u8* from, s32 width, s32 height, s32 pitch) {
    u32* row3;
    u32* row2;
    u32* row0;
    s32 words;
    u32* row1;
    s32 y, x;
    u32* tile;

    tile = (u32*)to;
    y = 0;
    words = pitch >> 2;
    for (; y < height; y += 4) {
        row0 = (u32*)from + y * words;
        row1 = (u32*)from + (y + 1) * words;
        row2 = (u32*)from + (y + 2) * words;
        row3 = (u32*)from + (y + 3) * words;
        for (x = 0; x < width >> 3; x++) {
            *tile++ = *row0++;
            *tile++ = *row0++;
            *tile++ = *row1++;
            *tile++ = *row1++;
            *tile++ = *row2++;
            *tile++ = *row2++;
            *tile++ = *row3++;
            *tile++ = *row3++;
        }
    }
    DCStoreRange(to, width * height);
}

static s32 Decode(MovieDecoder* self, u8* to, s32 isPlain, u8* from, s32 size) {
    Vp3Picture picture;
    u8* color;
    Vp3* decoder = self->mWork;

    if (isPlain) {
        decoder->mFilter = 0;
    } else {
        decoder->mFilter = 1;
    }
    DecodeFrom(decoder, from, size, self->mWidth, self->mHeight);
    GetPicture(decoder, &picture);
    CopyPlane(to, picture.mPlanes[0], picture.mWidth, picture.mHeight, picture.mPitch);
    color = to + picture.mWidth * picture.mHeight;
    CopyPlane(color, picture.mPlanes[1], picture.mColorWidth, picture.mColorHeight, picture.mColorPitch);
    color += picture.mColorWidth * picture.mColorHeight;
    CopyPlane(color, picture.mPlanes[2], picture.mColorWidth, picture.mColorHeight, picture.mColorPitch);
    return size;
}

static void ClampInit(void) {
    s32 i, value;

    for (i = 0, value = -128; i < 512; i++, value++) {
        sClamp[i] = value < 0 ? 0 : value > 255 ? 255 : value;
    }
}

MovieCodec gVp3Codec = {"VP31 Decoder", 0, 0x12, sizeof(Vp3*), Open, NULL, Close, Decode};       /* 7F4968E8 */
