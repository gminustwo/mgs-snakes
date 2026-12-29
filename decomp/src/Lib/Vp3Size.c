#include "Game/MovieDecoder.h"
#include "Lib/Vp3.h"

/* The memory that depends on the size of the pictures. */

/* Where each block's first pixel is, without and with the border. */
static void FindPixels(Vp3* self) {
    {
        u32* at;
        u32 i;

        for (i = 0, at = self->mPixels; i < self->mGrayBlocks; i++) {
            *at = i / self->mColumns * self->mBlockHeight * self->mWidth;
            *at += i % self->mColumns * self->mBlockWidth;
            at++;
        }
    }
    {
        u32* at;
        u32 i;

        for (i = 0, at = self->mPixels + self->mGrayBlocks; i < (self->mColumns >> 1) * self->mRows; i++) {        /* both colors, one below the other */
            *at = i / (self->mColumns / 2) * (self->mBlockHeight * (self->mWidth / 2));
            *at += i % (self->mColumns / 2) * self->mBlockWidth + self->mSize;
            at++;
        }
    }
    {
        u32* at;
        u32 i;

        for (i = 0, at = self->mFullPixels; i < self->mGrayBlocks; i++) {
            *at = i / self->mColumns * self->mBlockHeight * self->mPitch;
            *at += i % self->mColumns * self->mBlockWidth + self->mFullPlanes[0];
            at++;
        }
    }
    {
        u32* at;
        u32 i;

        for (i = 0, at = self->mFullPixels + self->mGrayBlocks; i < self->mColorBlocks; i++) {
            *at = i / (self->mColumns / 2) * (self->mBlockHeight * self->mColorPitch);
            *at += i % (self->mColumns / 2) * self->mBlockWidth + self->mFullPlanes[1];
            at++;
        }
    }
    {
        u32* at;
        u32 i;

        for (i = 0, at = self->mFullPixels + (self->mGrayBlocks + self->mColorBlocks); i < self->mColorBlocks; i++) {
            *at = i / (self->mColumns / 2) * (self->mBlockHeight * self->mColorPitch);
            *at += i % (self->mColumns / 2) * self->mBlockWidth + self->mFullPlanes[2];
            at++;
        }
    }
}

#define FREE(field)                  \
    if (self->field) {               \
        MovieFree(self->field);      \
    }

void Vp3FreeBlocks(Vp3* self) {
    FREE(mIsCodedMemory);
    FREE(mPixelsMemory);
    FREE(mFullPixelsMemory);
    FREE(mCodedMemory);
    FREE(mVectorsMemory);
    FREE(x15c_);
    FREE(mFilledMemory);
    FREE(mWasCodedMemory);
    FREE(mValuesMemory);
    FREE(mModesMemory);
    FREE(mPlaces);
    FREE(mLinks);
    FREE(mMap);
    FREE(mSuperIsWhole);
    FREE(mSuperIsPart);
    FREE(mMacroIsCoded);
    FREE(x188_);
    self->mLinks = NULL;
    self->mValuesMemory = NULL;
    self->x158_ = NULL;
    self->mWasCodedMemory = NULL;
    self->x15c_ = NULL;
    self->mFilledMemory = NULL;
    self->mIsCodedMemory = NULL;
    self->mPixelsMemory = NULL;
    self->mFullPixelsMemory = NULL;
    self->x154_ = NULL;
    self->mCodedMemory = NULL;
    self->mModesMemory = NULL;
    self->mVectorsMemory = NULL;
    self->mMacroIsCoded = NULL;
    self->x188_ = NULL;
    self->mMap = NULL;
    self->mSuperIsWhole = NULL;
    self->mSuperIsPart = NULL;
    self->mValues = NULL;
    self->x114_ = NULL;
    self->mWasCoded = NULL;
    self->x118_ = NULL;
    self->mFilled = NULL;
    self->mIsCoded = NULL;
    self->mPixels = NULL;
    self->mFullPixels = NULL;
    self->x110_ = NULL;
    self->mCoded = NULL;
    self->mModes = NULL;
    self->mPlaces = NULL;
    self->mVectors = NULL;
}

#define ALLOC(field, size, giveUp)   \
    self->field = MovieAlloc(size);  \
    if (self->field == NULL) {       \
        giveUp(self);                \
        return 0;                    \
    }

static s32 AllocBlocks(Vp3* self) {
    Vp3FreeBlocks(self);
    ALLOC(mIsCodedMemory, self->mBlocks + 0x20, Vp3FreeBlocks);
    ALLOC(mPixelsMemory, self->mBlocks * sizeof(u32) + 0x20, Vp3FreeBlocks);
    ALLOC(mFullPixelsMemory, self->mBlocks * sizeof(u32) + 0x20, Vp3FreeBlocks);
    ALLOC(mCodedMemory, self->mBlocks * sizeof(s32) + 0x20, Vp3FreeBlocks);
    ALLOC(mVectorsMemory, self->mBlocks * sizeof(Vp3Vector) + 0x20, Vp3FreeBlocks);
    ALLOC(x15c_, self->mBlocks + 0x20, Vp3FreeBlocks);
    ALLOC(mFilledMemory, self->mBlocks + 0x20, Vp3FreeBlocks);
    ALLOC(mWasCodedMemory, self->mBlocks + 0x20, Vp3FreeBlocks);
    ALLOC(mValuesMemory, self->mBlocks * sizeof(self->mValues[0]) + 0x20, Vp3FreeBlocks);
    ALLOC(mModesMemory, self->mBlocks * sizeof(u32) + 0x20, Vp3FreeBlocks);
    ALLOC(mPlaces, self->mBlocks * sizeof(Vp3Vector), Vp3FreeBlocks);
    self->mLinks = MovieAlloc(self->mBlocks * sizeof(Vp3Link) + 0x20);      /* the one nobody checks */
    ALLOC(mSuperIsWhole, self->mSupers + 0x20, Vp3FreeBlocks);
    ALLOC(mSuperIsPart, self->mSupers + 0x20, Vp3FreeBlocks);
    ALLOC(mMacroIsCoded, self->mMacros + 0x20, Vp3FreeBlocks);
    ALLOC(x188_, self->mMacros + 0x20, Vp3FreeBlocks);
    ALLOC(mMap, self->mSupers * sizeof(self->mMap[0]) + 0x20, Vp3FreeBlocks);
    self->mValues = (s16(*)[64])VP3_ALIGNED(self->mValuesMemory);
    self->x158_ = NULL;
    self->x114_ = NULL;
    self->mWasCoded = (u8*)VP3_ALIGNED(self->mWasCodedMemory);
    self->x118_ = (u8*)VP3_ALIGNED(self->x15c_);
    self->mFilled = (u8*)VP3_ALIGNED(self->mFilledMemory);
    self->mIsCoded = (u8*)VP3_ALIGNED(self->mIsCodedMemory);
    self->mPixels = (u32*)VP3_ALIGNED(self->mPixelsMemory);
    self->mFullPixels = (u32*)VP3_ALIGNED(self->mFullPixelsMemory);
    self->x110_ = NULL;
    self->x154_ = NULL;
    self->mCoded = (s32*)VP3_ALIGNED(self->mCodedMemory);
    self->mModes = (u32*)VP3_ALIGNED(self->mModesMemory);
    self->mVectors = (Vp3Vector*)VP3_ALIGNED(self->mVectorsMemory);
    return 1;
}

void Vp3FreePictures(Vp3* self) {
    FREE(mThisMemory);
    FREE(mGoldenMemory);
    FREE(mLastMemory);
    self->mThisMemory = NULL;
    self->mGoldenMemory = NULL;
    self->mLastMemory = NULL;
    self->mThis = NULL;
    self->mGolden = NULL;
    self->mLast = NULL;
}

static s32 AllocPictures(Vp3* self, s32 size) {
    Vp3FreePictures(self);
    ALLOC(mThisMemory, size + 0x20, Vp3FreePictures);
    ALLOC(mGoldenMemory, size + 0x20, Vp3FreePictures);
    ALLOC(mLastMemory, size + 0x20, Vp3FreePictures);
    self->mThis = (u8*)VP3_ALIGNED(self->mThisMemory);
    self->mGolden = (u8*)VP3_ALIGNED(self->mGoldenMemory);
    self->mLast = (u8*)VP3_ALIGNED(self->mLastMemory);
    return 1;
}

s32 Vp3SetSize(Vp3* self) {
    u32 size;

    if (self->mBetter) {
        Vp3SetFilter(self, 1, self->mBetter);
    }
    self->mSize = self->mWidth * self->mHeight;
    self->mColorSize = self->mSize / 4;
    self->mColumns = self->mWidth / self->mBlockWidth;
    self->mRows = self->mHeight / self->mBlockHeight;
    self->mBlocks = self->mRows * self->mColumns * 3 / 2;
    self->mGrayBlocks = self->mColumns * self->mRows;
    self->mColorBlocks = self->mGrayBlocks / 4;
    self->mPitch = self->mWidth + 32;
    self->mColorPitch = self->mPitch / 2;
    self->mFullSize = self->mPitch * (self->mHeight + 32);
    self->mFullColorSize = self->mFullSize / 4;
    size = self->mFullSize + self->mFullColorSize * 2;
    self->mPlanes[0] = 0;
    self->mPlanes[1] = self->mSize;
    self->mPlanes[2] = self->mSize + self->mColorSize;
    self->mFullPlanes[0] = self->mPitch * 16 + 16;
    self->mFullPlanes[1] = self->mFullSize + self->mColorPitch * 8 + 8;
    self->mFullPlanes[2] = self->mFullSize + self->mFullColorSize + self->mColorPitch * 8 + 8;
    self->mSuperRows = self->mHeight / 32 + (self->mHeight % 32 ? 1 : 0);
    self->mSuperColumns = self->mWidth / 32 + (self->mWidth % 32 ? 1 : 0);
    self->mColorSuperRows = self->mHeight / 2 / 32 + (self->mHeight / 2 % 32 ? 1 : 0);
    self->mColorSuperColumns = self->mWidth / 2 / 32 + (self->mWidth / 2 % 32 ? 1 : 0);
    self->mGraySupers = self->mSuperRows * self->mSuperColumns;
    self->mColorSupers = self->mColorSuperRows * self->mColorSuperColumns;
    self->mSupers = self->mGraySupers + self->mColorSupers * 2;
    self->mGrayMacros = (self->mRows + 1) / 2 * ((self->mColumns + 1) / 2);
    self->mColorMacros = (self->mRows / 2 + 1) / 2 * ((self->mColumns / 2 + 1) / 2);
    self->mMacros = self->mGrayMacros + self->mColorMacros * 2;
    if (!AllocBlocks(self)) {
        return 0;
    }
    if (!AllocPictures(self, size)) {
        Vp3FreeBlocks(self);
        return 0;
    }
    Vp3MakePlaces(self);
    Vp3MakeMap(self->mMap, self->mGraySupers, self->mColorSupers, self->mColumns, self->mRows);
    FindPixels(self);
    return 1;
}
