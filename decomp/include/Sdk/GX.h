#ifndef SDK_GX_H
#define SDK_GX_H

#include "types.h"

/* The console's graphics library, as far as it is called so far. Its enumerations are plain numbers here; the ones a reader needs are
   named. A Mtx has three rows of four and is multiplied from the left (its last column is the offset): the engine's own matrices
   (Engine/Math.h) lie the other way round. */

typedef f32 Mtx[3][4];

typedef struct GXColor {
    u8 r, g, b, a;
} GXColor;

typedef struct GXColorS10 {
    s16 r, g, b, a;
} GXColorS10;

/* A texture: what the chip gets for it, and what the library notes. */
typedef struct GXTexObj {
    u32 mMode0;                     /* 0x00  bits 0 wrapS, 2 wrapT, 4 linear when large, 5 the filter when small, 8 edge off, 9 bias,
                                             19 anisotropy, 21 biasClamp */
    u32 mMode1;                     /* 0x04  the nearest and the farthest level, in sixteenths */
    u32 mImage0;                    /* 0x08  bits 0 width - 1, 10 height - 1, 20 format */
    u32 mImage3;                    /* 0x0C  its address / 32 */
    u32 mUserData;                  /* 0x10 */
    s32 mFormat;                    /* 0x14 */
    u32 mPalette;                   /* 0x18 */
    u16 mTiles;                     /* 0x1C  of the largest level */
    u8 mTileKind;                   /* 0x1E */
    u8 mFlags;                      /* 0x1F  1: has smaller levels, 2: without a palette */
} GXTexObj;
CHECK_SIZEOF(GXTexObj, 0x20);

typedef struct GXTlutObj {
    u32 mFormat;                    /* 0x0  bits 0 where it was loaded to, 10 the format */
    u32 mAddress;                   /* 0x4  / 32 */
    u16 mCount;                     /* 0x8 */
} GXTlutObj;
CHECK_SIZEOF(GXTlutObj, 0xC);

typedef struct GXLightObj {
    u32 x00_[3];
    u32 mColor;                     /* 0x0C */
    f32 mAngle[3];                  /* 0x10  the factors by the angle: 1, x, x * x */
    f32 mDistance[3];               /* 0x1C  and by the distance */
    f32 mPosition[3];               /* 0x28 */
    f32 mWay[3];                    /* 0x34 */
} GXLightObj;
CHECK_SIZEOF(GXLightObj, 0x40);

enum { kGXTexMtx0 = 30, kGXIdentity = 60, kGXTexMtxPost0 = 64, kGXPostIdentity = 125 };
enum { kGXRgba8 = 6 };
enum { kGXTriangleStrip = 0x98 };

/* vertices */
void GXSetVtxDesc(s32 attribute, s32 type);
void GXClearVtxDesc(void);
void GXBegin(s32 kind, s32 format, u16 count);
enum { kGXQuads = 0x80, kGXTriangles = 0x90, kGXLines = 0xA8, kGXLineStrip = 0xB0, kGXPoints = 0xB8 };     /* its kinds */
void GXSetVtxDescv(const s32* pairs);           /* attribute, type, ..., 0xFF */
void GXSetArray(s32 attribute, const void* from, u8 stride);
void GXSetLineWidth(u8 width, s32 texture);     /* sixths of a pixel */
void GXSetPointSize(u8 size, s32 texture);
void GXResetWriteGatherPipe(void);
void GXFlush(void);                             /* 80042570 */
void GXEnableTexOffsets(s32 coord, u8 lines, u8 points);        /* 80042FE4 */
void GXSetMisc(s32 what, u32 value);            /* 1: vertices after which it sends the state again, 0: never */
void GXSetTexCoordGen2(s32 to, s32 function, s32 from, u32 matrix, u8 normalize, u32 after);
void GXSetNumTexGens(u8 count);
void GXSetCullMode(s32 mode);
void GXGetCullMode(s32* mode);

/* the frame buffer */
void GXSetTexCopySrc(u16 left, u16 top, u16 width, u16 height);
void GXSetTexCopyDst(u16 width, u16 height, s32 format, u8 mipmap);
void GXCopyTex(void* to, u8 clear);
void GXSetCopyFilter(u8 antialias, u8 samples[12][2], u8 filter, u8 rows[7]);        /* 80043528: what copies are smoothed with */
void GXPixModeSync(void);
void GXSetDispCopySrc(u16 left, u16 top, u16 width, u16 height);                     /* 8004310C */
void GXSetDispCopyDst(u16 width, u16 height);   /* 80043204 */

/* lights and materials */
void GXInitSpecularDir(GXLightObj* light, f32 x, f32 y, f32 z);
void GXInitLightPos(GXLightObj* light, f32 x, f32 y, f32 z);
void GXInitLightDir(GXLightObj* light, f32 x, f32 y, f32 z);
void GXInitLightSpot(GXLightObj* light, f32 cutoff, s32 kind);                          /* degrees; 2: with a soft edge (cosine) */
void GXInitLightDistAttn(GXLightObj* light, f32 distance, f32 brightness, s32 kind);    /* it is that bright there; 1: gentle */
void GXInitLightAttnA(GXLightObj* light, f32 a0, f32 a1, f32 a2);
void GXInitLightAttnK(GXLightObj* light, f32 k0, f32 k1, f32 k2);
void GXInitLightAttn(GXLightObj* light, f32 a0, f32 a1, f32 a2, f32 k0, f32 k1, f32 k2);
void GXInitLightColor(GXLightObj* light, GXColor color);
void GXLoadLightObjImm(GXLightObj* light, s32 which);
void GXSetChanAmbColor(s32 channel, GXColor color);
void GXSetChanMatColor(s32 channel, GXColor color);
void GXSetNumChans(u8 count);
void GXSetChanCtrl(s32 channel, u8 enable, s32 ambient, s32 material, u32 lights, s32 diffuse, s32 attenuation);

/* textures */
u32 GXGetTexBufferSize(u16 width, u16 height, u32 format, u8 mipmap, u8 maxLod);
void GXInitTexObj(GXTexObj* texture, void* image, u16 width, u16 height, s32 format, s32 wrapS, s32 wrapT, u8 mipmap);
void GXInitTexObjLOD(GXTexObj* texture, s32 minFilter, s32 magFilter, f32 minLod, f32 maxLod, f32 bias, u8 biasClamp, u8 edge,
                     s32 anisotropy);
void GXInitTexObjCI(GXTexObj* texture, void* image, u16 width, u16 height, s32 format, s32 wrapS, s32 wrapT, u8 mipmap, u32 palette);
void GXInitTlutObj(GXTlutObj* palette, void* colors, s32 format, u16 count);
u16 GXGetTexObjWidth(GXTexObj* texture);
u16 GXGetTexObjHeight(GXTexObj* texture);
s32 GXGetTexObjFmt(GXTexObj* texture);
u8 GXGetTexObjMipMap(GXTexObj* texture);
void* GXGetTexObjData(GXTexObj* texture);
void GXLoadTexObj(GXTexObj* texture, s32 map);
void GXInitTexObjWrapMode(GXTexObj* texture, s32 wrapS, s32 wrapT);
void GXLoadTlut(GXTlutObj* palette, u32 which);

/* how a pixel's color is worked out */
void GXSetNumIndStages(u8 count);
void GXSetIndTexOrder(s32 stage, s32 coord, s32 map);
void GXSetIndTexCoordScale(s32 stage, s32 s, s32 t);
void GXSetTevDirect(s32 stage);
void GXSetTevIndirect(s32 stage, s32 indirect, s32 format, s32 bias, s32 matrix, s32 wrapS, s32 wrapT, u8 addPrevious, u8 lodAsIs,
                      s32 alpha);
void GXSetIndTexMtx(s32 which, f32 matrix[2][3], s8 scale);
void GXSetTevIndBumpST(s32 stage, s32 indirect, s32 matrix);
void GXSetTevColorIn(s32 stage, s32 a, s32 b, s32 c, s32 d);
void GXSetTevAlphaIn(s32 stage, s32 a, s32 b, s32 c, s32 d);
void GXSetTevColorOp(s32 stage, s32 op, s32 bias, s32 scale, u8 clamp, s32 to);
void GXSetTevAlphaOp(s32 stage, s32 op, s32 bias, s32 scale, u8 clamp, s32 to);
void GXSetTevColor(s32 which, GXColor color);
void GXSetTevColorS10(s32 which, GXColorS10 color);    /* -1024 to 1023 */
void GXSetTevKColor(s32 which, GXColor color);         /* a constant for GXSetTevKColorSel */
void GXSetTevKColorSel(s32 stage, s32 which);
void GXSetTevKAlphaSel(s32 stage, s32 which);
void GXSetZTexture(s32 op, s32 format, u32 bias);                       /* depths from a texture: 0 no, 1 added, 2 instead */
void GXSetTevOrder(s32 stage, s32 coord, s32 map, s32 channel);
void GXSetNumTevStages(u8 count);
enum { kGXFogNone = 0, kGXFogExp = 4 };
void GXSetFog(s32 kind, f32 start, f32 end, f32 nearest, f32 farthest, GXColor color);
void GXSetTevSwapModeTable(s32 table, s32 r, s32 g, s32 b, s32 a);                /* which channel each one is read from */
void GXSetTevSwapMode(s32 stage, s32 colorTable, s32 textureTable);
void GXSetTevOp(s32 stage, s32 mode);
void GXSetAlphaCompare(s32 compare0, u8 value0, s32 op, s32 compare1, u8 value1);

/* what happens to a finished pixel */
void GXSetBlendMode(s32 kind, s32 from, s32 to, s32 op);
void GXSetColorUpdate(u8 on);
void GXSetAlphaUpdate(u8 on);
void GXSetZMode(u8 compare, s32 function, u8 update);
void GXSetZCompLoc(u8 beforeTexture);
void GXSetPixelFmt(s32 format, s32 zFormat);
void GXSetDstAlpha(u8 on, u8 alpha);                                    /* the same alpha for every pixel */
void GXSetFieldMask(u8 odd, u8 even);                                   /* which lines are drawn */
void GXSetFieldMode(u8 field, u8 halfAspect);
void GXSetFogRangeAdj(u8 on, u16 center, const u16* table);             /* more fog towards the sides */
void GXSetDither(u8 on);

/* display lists */
void GXBeginDisplayList(void* list, u32 size);
u32 GXEndDisplayList(void);
void GXCallDisplayList(void* list, u32 size);

/* matrices and the window */
void GXSetProjection(f32 matrix[4][4], s32 kind);
void GXSetProjectionv(const f32* from);         /* 7 */
void GXGetProjectionv(f32* to);                 /* 7 */
void GXGetViewportv(f32* to);                   /* 6 */
void GXProject(f32 x, f32 y, f32 z, Mtx matrix, const f32* projection, const f32* viewport, f32* toX, f32* toY, f32* toZ);
void GXLoadPosMtxImm(Mtx matrix, u32 which);
void GXLoadNrmMtxImm(Mtx matrix, u32 which);
void GXSetCurrentMtx(u32 which);
void GXLoadTexMtxImm(Mtx matrix, u32 which, s32 kind);
void GXLoadPosMtxIndx(u16 index, u32 which);            /* from the array 0x15 */
void GXLoadNrmMtxIndx3x3(u16 index, u32 which);         /* 0x16 */
void GXLoadTexMtxIndx(u16 index, u32 which, s32 kind);  /* 0x17 */
void GXSetViewport(f32 x, f32 y, f32 width, f32 height, f32 zNear, f32 zFar);
void GXSetScissor(u32 x, u32 y, u32 width, u32 height);
void GXSetScissorBoxOffset(s32 x, s32 y);
void GXGetScissor(u32* x, u32* y, u32* width, u32* height);
void GXSetClipMode(s32 mode);                   /* 1: triangles aren't cut at the edges */

/* what the chip counts */
void GXSetGPMetric(s32 kind0, s32 kind1);
void GXClearGPMetric(void);

/* the usual way to pass a texture coordinate on */
INLINE void GXSetTexCoordGen(s32 to, s32 function, s32 from, u32 matrix) {
    GXSetTexCoordGen2(to, function, from, matrix, 0, kGXPostIdentity);
}

/* texture files (.tpl) */
typedef struct TPLImage {
    u16 mHeight, mWidth;            /* 0x00 */
    u32 mFormat;                    /* 0x04 */
    void* mData;                    /* 0x08 */
    s32 mWrapS, mWrapT;             /* 0x0C */
    s32 mMinFilter, mMagFilter;     /* 0x14 */
    f32 mLodBias;                   /* 0x1C */
    u8 mEdgeLod;                    /* 0x20 */
    u8 mMinLod, mMaxLod;            /* 0x21 */
    u8 mUnpacked;                   /* 0x23 */
} TPLImage;
CHECK_SIZEOF(TPLImage, 0x24);

typedef struct TPLPalette {
    u16 mCount;                     /* 0x0 */
    u8 mUnpacked;                   /* 0x2 */
    u32 mFormat;                    /* 0x4 */
    void* mColors;                  /* 0x8 */
} TPLPalette;
CHECK_SIZEOF(TPLPalette, 0xC);

typedef struct TPLEntry {
    TPLImage* mImage;               /* 0x0 */
    TPLPalette* mPalette;                 /* 0x4  NULL: its colors are in the image */
} TPLEntry;

typedef struct TPLFile {
    u32 mVersion;                   /* 0x0 */
    u32 mCount;                     /* 0x4 */
    TPLEntry* mEntries;             /* 0x8 */
} TPLFile;

void GXInvalidateTexAll(void);
void GXInvalidateVtxCache(void);                     /* 80042210 */
void TPLBind(TPLFile* file);
void TPLGetPalette(TPLFile** file, const char* name);
TPLEntry* TPLGet(TPLFile* file, u32 which);
void TPLGetGXTexObjFromPalette(TPLFile* file, GXTexObj* texture, u32 which);
void TPLGetGXTexObjFromPaletteCI(TPLFile* file, GXTexObj* texture, GXTlutObj* palette, s32 slot, u32 which);

/* How the picture is drawn, copied out and shown. */
typedef struct GXRenderModeObj {
    u32 mTvMode;                    /* 0x00  a kind of television times 4 and how its lines are sent (Sdk/VI.h) */
    u16 mWidth;                     /* 0x04  of what is drawn */
    u16 mHeight;
    u16 mCopiedHeight;              /* 0x08 */
    u16 mLeft;                      /* 0x0A  on the screen */
    u16 mTop;
    u16 mShownWidth;                /* 0x0E */
    u16 mShownHeight;
    u32 mFields;                    /* 0x14  whether each half picture comes from its own memory */
    u8 mFieldRendering;             /* 0x18 */
    u8 mAntialias;                  /* 0x19 */
    u8 mPattern[12][2];             /* 0x1A  where the samples of a pixel lie */
    u8 mFilter[7];                  /* 0x32  over the lines */
} GXRenderModeObj;
CHECK_OFFSETOF(GXRenderModeObj, mFields, 0x14);
CHECK_OFFSETOF(GXRenderModeObj, mFilter, 0x32);
CHECK_SIZEOF(GXRenderModeObj, 0x3C);
extern GXRenderModeObj gGxModeNtsc, gGxModeMpal, gGxModePal, gGxModeEurgb60;     /* 480 lines, but 528 for PAL; interlaced */

/* The commands' way from the processor to the chip: a ring in main memory. */
typedef struct GXFifoObj {
    u8* mBase;                      /* 0x00 */
    u8* mTop;                       /* 0x04  its last word */
    u32 mSize;                      /* 0x08 */
    u32 mHigh, mLow;                /* 0x0C  interrupts beyond these */
    u8* mRead;                      /* 0x14 */
    u8* mWrite;                     /* 0x18 */
    s32 mDistance;                  /* 0x1C */
    u32 x20_[24];
} GXFifoObj;
CHECK_SIZEOF(GXFifoObj, 0x80);

struct OSThread;
GXFifoObj* GXInit(void* fifo, u32 size);                                        /* 8003FA24 */
void GXInitFifoBase(GXFifoObj* fifo, void* memory, u32 size);                   /* 80040C28 */
void GXInitFifoPtrs(GXFifoObj* fifo, void* read, void* write);                  /* 80040C94 */
void GXInitFifoLimits(GXFifoObj* fifo, u32 high, u32 low);                      /* 80040D04 */
void GXSetCPUFifo(GXFifoObj* fifo);                                             /* 80040D10 */
void GXSetGPFifo(GXFifoObj* fifo);                                              /* 80040E38 */
void GXSaveCPUFifo(GXFifoObj* fifo);                                            /* 80040FB0 */
void GXGetGPStatus(u8* overHigh, u8* underLow, u8* readIdle, u8* commandIdle, u8* breakpoint);          /* 800410AC */
void GXGetFifoPtrs(GXFifoObj* fifo, void** read, void** write);                 /* 800410FC */
typedef void (*GXCallback)(void);
GXCallback GXSetBreakPtCallback(GXCallback callback);                           /* 80041194 */
void GXEnableBreakPt(void* place);                                              /* 800411D8  the chip waits there */
struct OSThread* GXSetCurrentGXThread(void);                                    /* 8004148C  returns the one before */
GXFifoObj* GXGetCPUFifo(void);                                                  /* 800414D8 */
GXFifoObj* GXGetGPFifo(void);                                                   /* 800414E0 */
u32 GXGetOverflowCount(void);                                                   /* 800414E8 */
u32 GXResetOverflowCount(void);                                                 /* 800414F0  returns what it was */
void GXSetVtxAttrFmt(s32 format, s32 attribute, s32 count, s32 type, u8 fraction);                      /* 80041C0C */
typedef struct GXVertexFormat {
    s32 mAttribute, mCount, mType;
    u8 mFraction;                   /* 0xC */
} GXVertexFormat;
CHECK_SIZEOF(GXVertexFormat, 0x10);
void GXSetVtxAttrFmtv(s32 format, const GXVertexFormat* list);                  /* 80041E68  up to the attribute 0xFF */
void GXAbortFrame(void);                                                        /* 8004276C */
void GXSetDrawDone(void);                                                       /* 800428DC */
void GXWaitDrawDone(void);                                                      /* 80042974 */
void GXDrawDone(void);                                                          /* 800429C0  both */
void GXPokeAlphaMode(s32 function, u8 threshold);                               /* 80042A64  what the processor writes itself */
void GXPokeAlphaRead(s32 mode);                                                 /* 80042A78 */
void GXPokeAlphaUpdate(u8 on);                                                  /* 80042A98 */
void GXPokeBlendMode(s32 type, s32 source, s32 destination, s32 op);            /* 80042AB0 */
void GXPokeColorUpdate(u8 on);                                                  /* 80042B14 */
void GXPokeDstAlpha(u8 on, u8 alpha);                                           /* 80042B2C */
void GXPokeDither(u8 on);                                                       /* 80042B50 */
void GXPokeZMode(u8 test, s32 function, u8 write);                              /* 80042B68 */
typedef void (*GXDrawSyncCallback)(u16 token);
GXDrawSyncCallback GXSetDrawSyncCallback(GXDrawSyncCallback callback);          /* 80042B88 */
GXCallback GXSetDrawDoneCallback(GXCallback callback);                          /* 80042C54 */
void GXSetCoPlanar(u8 on);                                                      /* 800430B4 */
void GXSetDispCopyFrame2Field(s32 fields);                                      /* 80043368 */
void GXSetCopyClamp(s32 clamp);                                                 /* 8004338C */
u32 GXSetDispCopyYScale(f32 scale);                                             /* 800433E4  the lines there will be */
void GXSetCopyClear(GXColor color, u32 depth);                                  /* 800434B0 */
void GXSetDispCopyGamma(s32 gamma);                                             /* 80043730 */
void GXCopyDisp(void* to, u8 clear);                                            /* 80043744 */
void GXClearBoundingBox(void);                                                  /* 80043A38 */

extern void* gGxBreakpoint;                 /* 8027E424  where the chip stops reading the queue */

#endif
