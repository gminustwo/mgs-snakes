#ifndef LIB_VP3_H
#define LIB_VP3_H

#include "types.h"

/* The decoder for VP3.1 that shows the movies. The names are guesses from what the code does and from the known layout of the format:
   a picture consists of 8 x 8 blocks, 2 x 2 of them (with one of each color) are a macro block, 4 x 4 a super block. */

struct Vp3;

/* A code tree. A leaf has a token, any other entry -1. */
typedef struct Vp3Node {
    struct Vp3Node* mZero;          /* 0x00 */
    struct Vp3Node* mOne;           /* 0x04 */
    struct Vp3Node* mPrev;          /* 0x08  while the tree is made: a list, the rarest first */
    struct Vp3Node* mNext;          /* 0x0C */
    s32 mToken;                     /* 0x10 */
    u32 mCount;                     /* 0x14 */
} Vp3Node;
CHECK_SIZEOF(Vp3Node, 0x18);

typedef struct Vp3Vector {
    s32 x, y;
} Vp3Vector;

/* A list of the blocks that still want tokens. */
typedef struct Vp3Link {
    s32 mBlock;                     /* 0x0 */
    struct Vp3Link* mNext;          /* 0x4 */
} Vp3Link;

enum { kVp3Tables = 80 };           /* code trees: 5 groups of 16 */

/* Bits, read from the top of big endian words. */
typedef struct Vp3Bits {
    s32 mLeft;                      /* 0x00  in mWord */
    u32 mWord;                      /* 0x04 */
    u8* mAt;                        /* 0x08 */
    u32 x0c_;                       /* 0x0C */
} Vp3Bits;

typedef struct Vp3 {
    Vp3Bits mBits;                  /* 0x000 */
    u8 mVersion;                    /* 0x010  above 1: not for this decoder */
    u8 x11_[0xF];
    s32 mSkip;                      /* 0x020  not 0: nothing is decoded */
    s32 x24_, x28_, x2c_;           /* 0x024 */
    s32 mFilter;                    /* 0x030  how much the finished picture is smoothed */
    s32 mSpeed;                     /* 0x034  a guess: what the processor can do, always 0 */
    u32 mBetter;                    /* 0x038  0: as mFilter says */
    s32 mMode;                      /* 0x03C  of the block that is put */
    u8 mFrameType;                  /* 0x040  0: a whole picture, 1: changes */
    u8 mKeyKind;                    /* 0x041 */
    u8 x42_[6];
    s32 mQuality;                   /* 0x048  index into mSteps */
    u32 mStep;                      /* 0x04C */
    u32 mLastStep;                  /* 0x050  the tables are made for it */
    s32 mCodedCount;                /* 0x054  in mCoded */
    s32 x58_;                       /* 0x058 */
    u8 x5c_[4];
    u32 mWidth, mHeight;            /* 0x060 */
    u32 mPitch;                     /* 0x068  with a border of 16 */
    u32 mColorPitch;                /* 0x06C */
    u32 mBlockWidth, mBlockHeight;  /* 0x070  8 */
    u32 mSize;                      /* 0x078  pixels */
    u32 mColorSize;                 /* 0x07C */
    u32 mRows, mColumns;            /* 0x080  of blocks */
    u32 mBlocks;                    /* 0x088  all three planes */
    u32 mGrayBlocks;                /* 0x08C */
    u32 mColorBlocks;               /* 0x090  of each color */
    u32 mFullSize;                  /* 0x094  with the border */
    u32 mFullColorSize;             /* 0x098 */
    u32 mPlanes[3];                 /* 0x09C  where they begin, without borders */
    u32 mFullPlanes[3];             /* 0x0A8  where the first pixel is, with borders */
    u32 mGraySupers;                /* 0x0B4 */
    u32 mColorSupers;               /* 0x0B8 */
    u32 mSupers;                    /* 0x0BC */
    u32 mSuperRows, mSuperColumns;  /* 0x0C0 */
    u32 mColorSuperRows, mColorSuperColumns;        /* 0x0C8 */
    u32 mGrayMacros;                /* 0x0D0 */
    u32 mColorMacros;               /* 0x0D4 */
    u32 mMacros;                    /* 0x0D8 */
    u8* mThis;                      /* 0x0DC  the picture that is made */
    u8* mGolden;                    /* 0x0E0  the last whole one */
    u8* mLast;                      /* 0x0E4 */
    u8* xe8_;                       /* 0x0E8 */
    void* xec_;                     /* 0x0EC */
    u8 xf0_[4];
    s32* mLimits;                   /* 0x0F4  into the middle of mFilterLimits; nothing reads it */
    u32* mPixels;                   /* 0x0F8  where each block is, without borders; at xfc_ with them */
    u32* mFullPixels;               /* 0x0FC */
    u8* mIsCoded;                   /* 0x100  of each block */
    u8* mWasCoded;                  /* 0x104 */
    s32* mCoded;                    /* 0x108  the numbers of those that are */
    Vp3Vector* mVectors;            /* 0x10C */
    void* x110_;                    /* 0x110 */
    void* x114_;                    /* 0x114 */
    u8* x118_;                      /* 0x118 */
    u8* mFilled;                    /* 0x11C  the next coefficient of each block */
    s16 (*mValues)[64];             /* 0x120 */
    u32* mModes;                    /* 0x124 */
    void* mThisMemory;              /* 0x128 */
    void* mGoldenMemory;            /* 0x12C */
    void* mLastMemory;              /* 0x130 */
    void* x134_;                    /* 0x134 */
    u8 x138_[4];
    void* mPixelsMemory;            /* 0x13C */
    void* mFullPixelsMemory;        /* 0x140 */
    void* mIsCodedMemory;           /* 0x144 */
    void* mWasCodedMemory;          /* 0x148 */
    void* mCodedMemory;             /* 0x14C */
    void* mVectorsMemory;           /* 0x150 */
    void* x154_;                    /* 0x154 */
    void* x158_;                    /* 0x158 */
    void* x15c_;                    /* 0x15C  of x118_ */
    Vp3Link* mLinks;                /* 0x160 */
    s32* mZigzag;                   /* 0x164 */
    void* mFilledMemory;            /* 0x168 */
    void* mValuesMemory;            /* 0x16C */
    void* mModesMemory;             /* 0x170 */
    s32 mStays;                     /* 0x174  the block stays in the list */
    s32 (*mMap)[4][4];              /* 0x178  of each super block: its blocks, -1: outside */
    u8* mSuperIsWhole;              /* 0x17C  all its blocks are coded */
    u8* mSuperIsPart;               /* 0x180  some are */
    u8* mMacroIsCoded;              /* 0x184 */
    u8* x188_;                      /* 0x188 */
    u32 mEmptyRun;                  /* 0x18C  that many blocks end here */
    Vp3Vector* mPlaces;             /* 0x190  of the blocks, in pixels of their plane */
    Vp3Vector mVector;              /* 0x194 */
    u8 x19c_[4];
    s16* mBlockValues;              /* 0x1A0  of the block that is put */
    s16* mBlockPixels;              /* 0x1A4  what the transform makes of them */
    void* x1a8_;                    /* 0x1A8  its memory */
    u8 x1ac_[0x100];
    s16 x2ac_, x2ae_;               /* 0x2AC  0 before each picture */
    u8 x2b0_[4];
    u32 mUnfinished;                /* 0x2B4  blocks that want tokens */
    u8 x2b8_[0x10];
    u32 mRunBits;                   /* 0x2C8 */
    u8 mRunLength;                  /* 0x2CC */
    u8 mRunValue;                   /* 0x2CD */
    s32 mRunLeft;                   /* 0x2D0 */
    s16* x2d4_;                     /* 0x2D4 */
    void* x2d8_;                    /* 0x2D8 */
    u8 x2dc_[0x300];
    s16* x5dc_;                     /* 0x5DC */
    void* x5e0_;                    /* 0x5E0 */
    s16* x5e4_;                     /* 0x5E4 */
    void* x5e8_;                    /* 0x5E8 */
    s32 mFilterLimits[512];         /* 0x5EC  how much the filter changes for a difference of -256 to 255 */
    u32 mSteps[64];                 /* 0xDEC  of the coefficients, by quality */
    s16* mGoldenColorTable;         /* 0xEEC  guess: for the colors of changes */
    void* xef0_;                    /* 0xEF0 */
    s32 mOrder[64];                 /* 0xEF4  a coefficient's place in the stream */
    u8 xff4_[0x300];
    Vp3Node** mTrees;               /* 0x12F4 */
    u32* mCodes[kVp3Tables];        /* 0x12F8 */
    u8* mLengths[kVp3Tables];       /* 0x1438 */
    u8 x1578_[0x80C];
    s16* mGrayTable;                /* 0x1D84  the steps of a whole picture's brightness */
    void* x1d88_;                   /* 0x1D88 */
    s16* mColorTable;               /* 0x1D8C  of its colors */
    void* x1d90_;                   /* 0x1D90 */
    s16* mChangeTable;              /* 0x1D94  of changes */
    void* x1d98_;                   /* 0x1D98 */
    s16* mTable;                    /* 0x1D9C  the one in use */
    s32 x1da0_;                     /* 0x1DA0 */
    void (*mPutWhole)(struct Vp3* self, u8* to, s16* from, u32 pitch);      /* 0x1DA4 */
    void (*mPutChange)(struct Vp3* self, u8* to, u8* old, s16* change, u32 pitch);  /* 0x1DA8 */
    void (*mPutBetween)(struct Vp3* self, u8* to, u8* old, u8* old2, s16* change, u32 pitch);       /* 0x1DAC */
    void (*mTransform[65])(s16* values, s16* table, s16* to);       /* 0x1DB0  by the count of coefficients */
    s32 x1eb4_;                     /* 0x1EB4 */
    void (*mClearCoded)(struct Vp3* self);  /* 0x1EB8 */
    void* x1ebc_;                   /* 0x1EBC */
    void (*mReadTokens)(struct Vp3* self);  /* 0x1EC0 */
    void (*mCopyBlock)(u8* from, u8* to, u32 pitch);        /* 0x1EC4 */
    void (*mFilterAcross)(struct Vp3* self, u8* at, u32 pitch, s32* limits);        /* 0x1EC8 */
    void (*mFilterDown)(struct Vp3* self, u8* at, u32 pitch, s32* limits);          /* 0x1ECC */
    s32* (*mMakeLimits)(struct Vp3* self, s32 limit);       /* 0x1ED0 */
    void (*mMakeOrder)(struct Vp3* self);   /* 0x1ED4 */
    void (*x1ed8_)(void);           /* 0x1ED8 */
    u8 x1edc_[4];
} Vp3;
CHECK_SIZEOF(Vp3, 0x1EE0);

/* What a caller gets of a finished picture. */
typedef struct Vp3Picture {
    s32 mWidth, mHeight, mPitch;    /* 0x00 */
    s32 mColorWidth, mColorHeight, mColorPitch;     /* 0x0C */
    u8* mPlanes[3];                 /* 0x18 */
} Vp3Picture;

extern s32 gVp3Speed;                                       /* 805B11B0 */

/* Lib/Vp3Frame.c */
void Vp3ClampInit(void);                                    /* 7F41C500 */
void Vp3Nothing(void);                                      /* 7F41C5E8 */
void Vp3Error(const char* text);                            /* 7F41C710  does nothing */
void* Vp3Alloc(u32 size);                                   /* 7F41C714 */
s32 Vp3FindSpeed(void);                                     /* 7F41C734  0 */
s32 Vp3Decode(Vp3* self);                                   /* 7F41C478 */
void Vp3SetFunctions(Vp3* self);                            /* 7F41C5EC */
u8 Vp3FrameType(Vp3* self);                                 /* 7F41C86C */
u32 Vp3ReadBits(Vp3Bits* bits, u32 count);                  /* 7F41C874 */
u32 Vp3ReadBit(Vp3Bits* bits);                              /* 7F41C90C */
s32 Vp3HasSize(Vp3* self, u32 width, u32 height);           /* 7F41C980  sets it up */

/* Lib/Vp3Map.c */
s32 Vp3MapBlock(s32 (*map)[4][4], u32 super, u32 quarter, u32 block);   /* 7F41C9AC  -1: outside */
s32 Vp3MapMacro(s32 (*map)[4][4], u32 super, u32 quarter);  /* 7F41C9F0  its first block */
void Vp3MakeMap(s32 (*map)[4][4], u32 graySupers, u32 colorSupers, u32 columns, u32 rows);      /* 7F41CA14 */

u32 Vp3PixelOf(u32* pixels, u32 block);                     /* 7F41CCB0 */

/* Lib/Vp3New.c */
void Vp3End(Vp3** at);                                      /* 7F41CFB8 */
Vp3* Vp3New(void);                                          /* 7F41D000  NULL: no memory */
void Vp3Start(void);                                        /* 7F41D0E0  what all decoders share */
void Vp3Stop(void);                                         /* 7F41D118 */

/* Lib/Vp3Put.c: a block of the picture from what the transform gives, with nothing, one block or the middle of two blocks added */
void Vp3PutWhole(Vp3* self, u8* to, s16* from, u32 pitch);  /* 7F41D138 */
void Vp3PutChange(Vp3* self, u8* to, u8* old, s16* change, u32 pitch);      /* 7F41D290 */
void Vp3PutBetween(Vp3* self, u8* to, u8* old, u8* old2, s16* change, u32 pitch);   /* 7F41D41C */

/* Lib/Vp3Codes.c */
void Vp3UseCodes(Vp3* self);                                /* 7F41D614 */
void Vp3MakeCodes(void);                                    /* 7F41D750 */
void Vp3FreeCodes(void);                                    /* 7F41D87C */

/* Lib/Vp3Modes.c */
void Vp3DecodeBlocks(Vp3* self);                            /* 7F41DE38 */

/* Lib/Vp3.c */
void Vp3SetFilter(Vp3* self, s32 kind, u32 value);          /* 7F41E854 */

/* Lib/Vp3Coded.c */
void Vp3ReadCoded(Vp3* self);                               /* 7F41EF10  which blocks change */
s32 Vp3ReadMode(Vp3* self);                                 /* 7F41F430  0 to 7 */

/* Lib/Vp3Quant.c */
void Vp3SetSteps(Vp3* self);                                /* 7F41F754 */
void Vp3SetStep(Vp3* self, u32 step);                       /* 7F41F784 */
void Vp3UseGrayTable(Vp3* self);                            /* 7F41FE30 */
void Vp3UseChangeTable(Vp3* self);                          /* 7F41FE3C */
void Vp3UseColorTable(Vp3* self);                           /* 7F41FE48 */
void Vp3MakeOrder(Vp3* self);                               /* 7F41FE54 */

/* Lib/Vp3Tokens.c */
s32 Vp3FindToken(Vp3Bits* bits, Vp3Node* node);             /* 7F41FF44 */
void Vp3ReadTokens(Vp3* self);                              /* 7F420C24 */

/* Lib/Vp3Size.c */
void Vp3FreeBlocks(Vp3* self);                              /* 7F42123C */
void Vp3FreePictures(Vp3* self);                            /* 7F4217C8 */
s32 Vp3SetSize(Vp3* self);                                  /* 7F421924  0: no memory */

extern s32 kVp3Zigzag[64];                                  /* 7F496D58  the place of each coefficient in its block */
extern u8 gVp3Clamp[];                                      /* 805B0EB0  -256 and up, brought to 0 to 255 */
extern s32 kVp3HasVector[8];                                /* 7F4950E8  by mode */

#define VP3_ALIGNED(at) (((u32)(at) + 0x1F) & ~0x1F)        /* the memory comes with 0x20 bytes more */

/* the second half of the decoder, 7F421C20 and up */
/* Lib/Vp3Places.c */
void Vp3SetBlockSize(Vp3* self);                            /* 7F421C20 */
void Vp3MakePlaces(Vp3* self);                              /* 7F421C58 */

/* Lib/Vp3Transform.c: 8 x 8 coefficients to pixels, when only so many can be other than 0 */
void Vp3Transform1(s16* values, s16* table, s16* to);       /* 7F42211C */
void Vp3TransformAll(s16* values, s16* table, s16* to);     /* 7F4227D4 */
void Vp3Transform10(s16* values, s16* table, s16* to);      /* 7F422D14 */
void Vp3Transform7(s16* values, s16* table, s16* to);       /* 7F42310C */
void Vp3Transform4(s16* values, s16* table, s16* to);       /* 7F423454 */

/* Lib/Vp3Rebuild.c */
void Vp3CopyBlock(u8* from, u8* to, u32 pitch);             /* 7F4236D4 */
void Vp3Rebuild(Vp3* self);                                 /* 7F423790  the picture from the coefficients and the last ones */
void Vp3ClearCoded(Vp3* self);                              /* 7F4247D4 */
void Vp3FilterAcross(Vp3* self, u8* at, u32 pitch, s32* limits);    /* 7F424910 */
void Vp3FilterDown(Vp3* self, u8* at, u32 pitch, s32* limits);      /* 7F424BBC */
s32* Vp3MakeLimits(Vp3* self, s32 limit);                   /* 7F424EC0  the middle of the table */

#endif
