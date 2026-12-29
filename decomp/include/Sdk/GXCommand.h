#ifndef SDK_GXCOMMAND_H
#define SDK_GXCOMMAND_H

#include "Sdk/GX.h"

/* What the graphics library's own files share: how they write to the chip, and the copy of what it was told. The game includes
   Sdk/GX.h alone. */

/* Whatever is stored there goes down the chip's pipe. */
typedef union GXFifo {
    u8 mU8;
    s8 mS8;
    u16 mU16;
    s16 mS16;
    u32 mU32;
    f32 mF32;
} GXFifo;
#ifdef __MWERKS__
volatile GXFifo gGxFifo : 0xCC008000;       /* CodeWarrior's way to put a variable at an address */
#else
#define gGxFifo (*(volatile GXFifo*)0xCC008000)
#endif

/* gGxFifo's commands */
enum { kLoadCp = 0x08, kLoadXf = 0x10, kLoadPositionIndexed = 0x20, kLoadNormalIndexed = 0x28, kLoadTexIndexed = 0x30, kLoadBp = 0x61 };

/* Puts the lowest `size` bits of value into bits, `shift` places up. */
#ifdef __MWERKS__
#define SetBits(bits, size, shift, value)       ((bits) = __rlwimi((bits), (value), (shift), 32 - (shift) - (size), 31 - (shift)))
#else
/* CodeWarrior's __rlwimi: value turned left goes into the bits first to last, counted from the left */
static inline u32 __rlwimi(u32 bits, u32 value, s32 shift, s32 first, s32 last) {
    u32 mask = (0xFFFFFFFFu >> first) & (0xFFFFFFFFu << (31 - last));
    u32 turned = shift ? value << shift | value >> (32 - shift) : value;
    return (bits & ~mask) | (turned & mask);
}
#define BITS_MASK_(size, shift)                 ((u32)((1ull << (size)) - 1) << (shift))
#define SetBits(bits, size, shift, value)       \
    ((bits) = ((bits) & ~BITS_MASK_(size, shift)) | (((u32)(value) << (shift)) & BITS_MASK_(size, shift)))
#endif
/* The same with bits that lie `from` places up in the value. */
#ifdef __MWERKS__
#define MoveBits(bits, size, shift, value, from)    \
    ((bits) = __rlwimi((bits), (value), ((shift) - (from)) & 31, 32 - (shift) - (size), 31 - (shift)))
#else
#define MoveBits(bits, size, shift, value, from) SetBits(bits, size, shift, (u32)(value) >> (from))
#endif
#define SetNumber(bits, number) SetBits(bits, 8, 24, number)        /* which register a word is for */

#define SendBp(value)                           \
    do {                                        \
        gGxFifo.mU8 = kLoadBp;                  \
        gGxFifo.mU32 = (value);                 \
    } while (0)
#define SendXf(place, value)                    \
    do {                                        \
        gGxFifo.mU8 = kLoadXf;                  \
        gGxFifo.mU32 = (place);                 \
        gGxFifo.mU32 = (value);                 \
    } while (0)
#define SendCp(place, value)                    \
    do {                                        \
        gGxFifo.mU8 = kLoadCp;                  \
        gGxFifo.mU8 = (place);                  \
        gGxFifo.mU32 = (value);                 \
    } while (0)

/* Parts of the chip's memory that textures and palettes are read into. */
typedef struct GXTexRegion {
    u32 mEven;                      /* 0x0  bits 0 address / 32, 15 and 18 width and height, 21 loaded by hand */
    u32 mOdd;                       /* 0x4 */
    u16 mEvenSize;                  /* 0x8  / 32, of one that is loaded by hand (as in Red Two) */
    u16 mOddSize;                   /* 0xA */
    u8 mIs32Bit;                    /* 0xC */
    u8 mIsCache;                    /* 0xD */
} GXTexRegion;
CHECK_SIZEOF(GXTexRegion, 0x10);

typedef struct GXTlutRegion {
    u32 mPlace;                     /* 0x0  bits 0 address / 512, 10 size */
    GXTlutObj mPalette;             /* 0x4  the one that is there */
} GXTlutRegion;
CHECK_SIZEOF(GXTlutRegion, 0x10);

typedef GXTexRegion* (*GXTexRegionCallback)(GXTexObj* texture, s32 map);
typedef GXTlutRegion* (*GXTlutRegionCallback)(u32 palette);

/* The registers named after their number in the chip hold it in the top byte. */
typedef struct GXData {
    u16 mNoVertices;                /* 0x000  1 while mFlushVertices is 0 */
    u16 mXfLast;                    /* 0x002  1 after a command to the transform unit, 0 after one to the rasterizer */
    u16 mFlushVertices;             /* 0x004  how many empty vertices have to follow a change (GXSetMisc 1) */
    u16 mVertexSize;                /* 0x006  in bytes */
    u32 mCpEnable;                  /* 0x008  bits 0 reading, 1 breakpoint, 2 and 3 interrupts for too much and too little, 4 linked,
                                              5 interrupt at the breakpoint */
    u32 mCpStatus;                  /* 0x00C  bits 0 too much, 1 too little, 2 read idle, 3 commands idle, 4 breakpoint */
    u32 mCpClear;                   /* 0x010 */
    u32 mVertexLow;                 /* 0x014  how each part of a vertex is sent */
    u32 mVertexHigh;                /* 0x018 */
    u32 mVatA[8];                   /* 0x01C */
    u32 mVatB[8];                   /* 0x03C */
    u32 mVatC[8];                   /* 0x05C */
    u32 mLineSize;                  /* 0x07C */
    u32 mMatrixLow;                 /* 0x080  which matrices are in use */
    u32 mMatrixHigh;                /* 0x084 */
    u32 mArrays[4];                 /* 0x088  of the last four attributes */
    u32 mStrides[4];                /* 0x098 */
    u32 mAmbient[2];                /* 0x0A8 */
    u32 mMaterial[2];               /* 0x0B0 */
    u32 mTexSizeS[8];               /* 0x0B8 */
    u32 mTexSizeT[8];               /* 0x0D8 */
    u32 mScissorLow;                /* 0x0F8 */
    u32 mScissorHigh;               /* 0x0FC */
    u32 mTevOrder[8];               /* 0x100 */
    u32 mIndirectOrder;             /* 0x120 */
    u32 mMask;                      /* 0x124 */
    u32 mIndirectScale[2];          /* 0x128 */
    u32 mTevColor[16];              /* 0x130 */
    u32 mTevAlpha[16];              /* 0x170 */
    u32 mTevKonst[8];               /* 0x1B0  constants for two stages each; and the four tables that swap channels */
    u32 mBlend;                     /* 0x1D0 */
    u32 mDstAlpha;                  /* 0x1D4 */
    u32 mDepth;                     /* 0x1D8 */
    u32 mPixel;                     /* 0x1DC */
    u32 mDispSource;                /* 0x1E0  copies to the screen */
    u32 mDispSize;                  /* 0x1E4 */
    u32 mDispStride;                /* 0x1E8 */
    u32 mDispControl;               /* 0x1EC */
    u32 mCopySource;                /* 0x1F0  copies to textures */
    u32 mCopySize;                  /* 0x1F4 */
    u32 mCopyStride;                /* 0x1F8 */
    u32 mCopyControl;               /* 0x1FC */
    u8 mCopyIsDepth;                /* 0x200 */
    u32 mGenMode;                   /* 0x204  bits 4 channels, 9 antialias, 10 stages - 1, 16 indirect stages */
    GXTexRegion mTexRegions[8];         /* 0x208 */
    GXTexRegion mTexRegionsMipmap[8];   /* 0x288 */
    GXTexRegion mTexRegions32Bit[8];    /* 0x308  32-bit ones with levels */
    GXTlutRegion mTlutRegions[20];      /* 0x388 */
    GXTexRegionCallback mTexRegionCallback;     /* 0x4C8 */
    GXTlutRegionCallback mTlutRegionCallback;   /* 0x4CC */
    s32 mNormalType;                /* 0x4D0  (as in Red Two, these three) */
    u8 mHasNormal;                  /* 0x4D4 */
    u8 mHasNormals;                 /* 0x4D5 */
    u32 mProjectionType;            /* 0x4D8  1: without perspective */
    f32 mProjection[6];             /* 0x4DC  the parts of the matrix that aren't 0 or 1 */
    f32 mViewport[6];               /* 0x4F4  left, top, width, height, near, far */
    f32 mDepthOffset;               /* 0x50C */
    f32 mDepthScale;                /* 0x510 */
    u32 mTexImages[8];              /* 0x514  mImage0 of the textures in use */
    u32 mTexModes[8];               /* 0x534  their mMode0 */
    u32 mTexMaps[16];               /* 0x554  of the stages */
    u32 mTexCoordsByHand;           /* 0x594 */
    u32 mStagesWithCoord;           /* 0x598  a bit for each stage */
    s32 mCounter0;                  /* 0x59C  what the chip's two counters count */
    s32 mCounter1;                  /* 0x5A0 */
    u32 mCounterSelect;             /* 0x5A4 */
    u8 mInDisplayList;              /* 0x5A8 */
    u8 mSaveDisplayList;            /* 0x5A9 */
    u8 mAbortWaits;                 /* 0x5AA  a reset waits until the chip leaves the memory alone (GXSetMisc 3) */
    u8 mVatDirty;                   /* 0x5AB  a bit for each format */
    u32 mDirty;                     /* 0x5AC  what isn't sent yet: bits 0 texture sizes, 1 mMask, 2 mGenMode, 3 the vertices' parts, 4 formats */
} GXData;
CHECK_OFFSETOF(GXData, mAmbient, 0xA8);
CHECK_OFFSETOF(GXData, mScissorLow, 0xF8);
CHECK_OFFSETOF(GXData, mTevColor, 0x130);
CHECK_OFFSETOF(GXData, mBlend, 0x1D0);
CHECK_OFFSETOF(GXData, mGenMode, 0x204);
CHECK_OFFSETOF(GXData, mTexRegionCallback, 0x4C8);
CHECK_OFFSETOF(GXData, mProjectionType, 0x4D8);
CHECK_OFFSETOF(GXData, mTexImages, 0x514);
CHECK_OFFSETOF(GXData, mTexMaps, 0x554);
CHECK_OFFSETOF(GXData, mCounter0, 0x59C);
CHECK_OFFSETOF(GXData, mInDisplayList, 0x5A8);
CHECK_SIZEOF(GXData, 0x5B0);
extern GXData* const gGx;           /* 8027EA40, set in GXInit's file */

/* the hardware's registers that the library reaches through pointers (GXInit) */
extern volatile u32* gGxPi;         /* the processor's end of the commands */
extern volatile u16* gGxCp;         /* the chip's end */
extern volatile u16* gGxPe;         /* the pixels */
extern volatile u16* gGxMi;         /* counters of the memory */

/* the memory's count of the processor's requests (a guess): two halves, read until they belong together */
static inline u32 GXReadMemoryCount(void) {
    volatile u16* high = &gGxMi[39];
    volatile u16* low = &gGxMi[40];
    u32 now, before, rest;
    now = *high;
    do {
        before = now;
        now = *high;
        rest = *low;
    } while (now != before);
    return now << 16 | rest;
}

/* GXFifo */
void GXFifoInit(void);              /* 80041264 */
void GXCleanGPFifo(void);
void GXSaveCpuFifo(GXFifoObj* fifo);
/* GXMisc */
void GXResetChip(void);             /* 80042600 */
void GXMiscInit(void);              /* 80042D18  takes over the interrupts of the last stage */
/* GXAttr */
void GXSendVertexParts(void);       /* 800419F4  what mDirty's bit 3 stands for */
void GXUpdateVertexSize(void);      /* 80041AB0 */
void GXSendVertexFormats(void);     /* bit 4 */
/* GXGeometry */
void GXSendDirty(void);             /* 80042D8C  everything that mDirty names */
void GXSendEmptyVertices(void);     /* 80042EDC  so that the chip takes a change in */
void GXSendGenMode(void);           /* 800430E8 */
/* GXBump */
void GXFinishBefore(void);          /* 80045768  makes the chip finish what came before */
void GXSendIndirectMask(void);      /* 80045734  empty in this version */
void GXSendMaskStart(u32 textures); /* 80045738  mMask's textures */
/* GXTexture */
void GXCountTiles(s32 format, u16 width, u16 height, u32* across, u32* down, u32* planes);
void GXSendTexSizes(void);          /* 80044CD8 */
void GXLoadTexObjPreLoaded(GXTexObj* texture, GXTexRegion* region, s32 map);                                  /* 800447FC */
void GXSetTmemConfig(u32 config);   /* 80044E54 */
void GXInitTexCacheRegion(GXTexRegion* region, u8 is32Bit, u32 even, s32 evenSize, u32 odd, s32 oddSize);     /* 80044A9C */
void GXInitTlutRegion(GXTlutRegion* region, u32 address, s32 size);                                           /* 80044B90 */
GXTexRegionCallback GXSetTexRegionCallback(GXTexRegionCallback function);       /* 80044C10  gives back the one before */
GXTlutRegionCallback GXSetTlutRegionCallback(GXTlutRegionCallback function);    /* 80044C24 */
/* GXTransform */
void GXSendMatrixNumbers(s32 attribute);        /* 80046E98  the half of mMatrixLow and mMatrixHigh that holds it */
void GXSendViewport(void);          /* 80046C74 */

#endif
