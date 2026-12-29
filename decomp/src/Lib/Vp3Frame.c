#include "Game/MovieDecoder.h"
#include "Lib/Vp3.h"

/* A picture's head, and how the bits are read. */


u8 gVp3Clamp[768];                  /* 805B0EB0  of -256 to 511 */

static s32 ReadPicture(Vp3* self);

s32 Vp3Decode(Vp3* self) {
    s32 isRead;

    self->x2ac_ = 0;
    self->x2ae_ = 0;
    isRead = ReadPicture(self);
    if (isRead) {
        if (self->mStep != self->mLastStep) {
            Vp3SetStep(self, self->mStep);
            self->mLastStep = self->mStep;
        }
        Vp3DecodeBlocks(self);
    }
    if (isRead) {
        return 0;
    }
    return -1;
}

void Vp3ClampInit(void) {
    s32 i;

    gVp3Clamp[0] = 0;
    for (i = 0; i < 768; i++) {
        gVp3Clamp[i] = i - 256 < 0 ? 0 : i - 256 <= 255 ? i - 256 : 255;
    }
}

void Vp3Nothing(void) {
}

static void DoNothing(void);

void Vp3SetFunctions(Vp3* self) {
    u32 i;

    self->x1eb4_ = 0;
    self->x1ed8_ = DoNothing;
    for (i = 0; i <= 64; i++) {
        if (i <= 1) {
            self->mTransform[i] = Vp3Transform1;
        } else if (i <= 3) {
            self->mTransform[i] = Vp3Transform4;
        } else if (i <= 6) {
            self->mTransform[i] = Vp3Transform7;
        } else if (i <= 10) {
            self->mTransform[i] = Vp3Transform10;
        } else {
            self->mTransform[i] = Vp3TransformAll;
        }
    }
    self->mPutWhole = Vp3PutWhole;
    self->mPutChange = Vp3PutChange;
    self->mPutBetween = Vp3PutBetween;
    self->mClearCoded = Vp3ClearCoded;
    self->x1ebc_ = Vp3FindToken;
    self->mReadTokens = Vp3ReadTokens;
    self->mCopyBlock = Vp3CopyBlock;
    self->mFilterAcross = Vp3FilterAcross;
    self->mFilterDown = Vp3FilterDown;
    self->mMakeLimits = Vp3MakeLimits;
    self->mMakeOrder = Vp3MakeOrder;
}

void Vp3Error(const char* text) {
}

void* Vp3Alloc(u32 size) {
    return MovieAlloc(size);
}

s32 Vp3FindSpeed(void) {
    return 0;
}

static void DoNothing(void) {
}

static s32 ReadHead(Vp3* self);

static s32 ReadPicture(Vp3* self) {
    s32 isRead = 1;

    if (ReadHead(self)) {
        Vp3ReadCoded(self);
    } else {
        isRead = 0;
    }
    return isRead;
}

static s32 ReadHead(Vp3* self) {
    u8 quality;

    self->mFrameType = Vp3ReadBit(&self->mBits);
    Vp3ReadBit(&self->mBits);
    quality = Vp3ReadBits(&self->mBits, 6);
    if (self->mFrameType == 0) {
        Vp3ReadBits(&self->mBits, 8);
        self->mVersion = Vp3ReadBits(&self->mBits, 5);
        if (self->mVersion > 1) {
            return 0;
        }
        Vp3SetSteps(self);
        self->mKeyKind = Vp3ReadBits(&self->mBits, 1);
        Vp3ReadBits(&self->mBits, 2);
        Vp3UseCodes(self);
    }
    self->mStep = self->mSteps[quality];
    return 1;
}

u8 Vp3FrameType(Vp3* self) {
    return self->mFrameType;
}

static const u32 kMasks[33] = {
    0, 1, 3, 7, 0xF, 0x1F, 0x3F, 0x7F, 0xFF, 0x1FF, 0x3FF, 0x7FF, 0xFFF, 0x1FFF, 0x3FFF, 0x7FFF, 0xFFFF, 0x1FFFF, 0x3FFFF, 0x7FFFF, 0xFFFFF,
    0x1FFFFF, 0x3FFFFF, 0x7FFFFF, 0xFFFFFF, 0x1FFFFFF, 0x3FFFFFF, 0x7FFFFFF, 0xFFFFFFF, 0x1FFFFFFF, 0x3FFFFFFF, 0x7FFFFFFF, 0xFFFFFFFF
};

#define WORD(at) (((at)[0] << 24) + ((at)[1] << 16) + ((at)[2] << 8) + (at)[3])

u32 Vp3ReadBits(Vp3Bits* bits, u32 count) {
    u32 value = 0;
    s32 missing;

    bits->mWord &= kMasks[bits->mLeft];
    missing = count - bits->mLeft;
    if (missing > 0) {
        value |= bits->mWord << missing;
        bits->mWord = WORD(bits->mAt);
        bits->mAt += 4;
        missing -= 32;
    }
    return value | bits->mWord >> (bits->mLeft = -missing);
}

u32 Vp3ReadBit(Vp3Bits* bits) {
    if (bits->mLeft != 0) {
        return bits->mWord >> --bits->mLeft & 1;
    }
    bits->mWord = WORD(bits->mAt);
    bits->mAt += 4;
    return bits->mWord >> (bits->mLeft = 31);
}

s32 Vp3HasSize(Vp3* self, u32 width, u32 height) {
    return Vp3SetSize(self) != 0;
}
