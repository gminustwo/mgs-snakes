#ifndef ENGINE_TEXTURE_H
#define ENGINE_TEXTURE_H

#include "Engine/Math.h"
#include "Sdk/GX.h"

/* A picture as the PlayStation 2 version knew it: its name, and the graphics registers it would set. The pixels are in the archive's
   .tpl file, under mIndex. */
typedef struct Texture {
    f32 mU, mV;                     /* 0x00  its part of a bigger picture (a guess) */
    f32 mScaleU, mScaleV;           /* 0x08 */
    u32 mName;                      /* 0x10  NameHash of its file */
    u32 mArchive;                   /* 0x14  its archive's name; 0x80000000: of a shared archive */
    u8 x18_[4];
    u32 mIndex;                     /* 0x1C */
    u8 x20_[0x10];
    struct TextureArchive* mOwner;  /* 0x30 */
    struct Texture* mNext;          /* 0x34 */
    struct Texture* mPrev;          /* 0x38 */
    u8 x3c_[4];
    u64 mUpload;                    /* 0x40  where it goes in video memory (BITBLTBUF) */
    u8 x48_[8];
    u64 mTex0;                      /* 0x50  the register TEX0: address, size, palette */
    u8 x58_[8];
    Vec4 mTurnedScale;              /* 0x60  for texture coordinates made from normals (a guess) */
    Vec4 mTurnedOffset;             /* 0x70 */
} Texture;
CHECK_SIZEOF(Texture, 0x80);
CHECK_OFFSETOF(Texture, mUpload, 0x40);
CHECK_OFFSETOF(Texture, mTex0, 0x50);

/* The beginning of an archive's file. The textures follow. */
typedef struct TextureFile {
    u8 x00_[4];
    s32 mBlocks;                    /* 0x04  video memory for the pictures, in pages of 2048 words */
    u8 x08_[4];
    s32 mPaletteBlocks;             /* 0x0C */
    s32 mCount;                     /* 0x10 */
    s32 mFlags;                     /* 0x14  2: shared, stays in video memory */
    s32 mTplOffset;                 /* 0x18 */
    s32 x1c;                        /* 0x1C  another offset */
    Texture mTextures[1];           /* 0x20 */
} TextureFile;
CHECK_OFFSETOF(TextureFile, mTextures, 0x20);

enum { kTextureFileShared = 2 };

typedef struct TextureArchive {
    u8 x000_[0x320];
    u32 mAddress;                   /* 0x320 */
    u32 mName;                      /* 0x324  24 bits */
    s32 mFirstBlock;                /* 0x328 */
    s32 mPaletteBlock;              /* 0x32C */
    TextureFile* mFile;             /* 0x330 */
    Texture* mTextures;             /* 0x334 */
    TPLFile* mTpl;                  /* 0x338 */
    void* x33c;                     /* 0x33C */
    s32 x340;                       /* 0x340 */
    s32 mSize;                      /* 0x344 */
    u16 x348;                       /* 0x348 */
    u8 x34a_[6];
    Texture* mFirst;                /* 0x350 */
    u8 x354_[0xC];
} TextureArchive;
CHECK_SIZEOF(TextureArchive, 0x360);
CHECK_OFFSETOF(TextureArchive, mFirst, 0x350);

/* A picture ready to be drawn with. */
typedef struct TextureImage {
    GXTexObj mTexture;              /* 0x00 */
    GXTlutObj mPalette;             /* 0x20 */
    TPLFile* mTpl;                  /* 0x2C */
    u32 mIndex;                     /* 0x30 */
} TextureImage;
CHECK_SIZEOF(TextureImage, 0x34);

extern s32 gTextureArchiveCount;
extern TextureArchive* gTextureArchives[224];       /* what fits before the next variable: a guess */
extern TPLFile* gFoundTpl;          /* where the last texture found has its pixels */

void TextureArchivesFree(void);
s32 TextureArchiveAdd(TextureFile* file, s32 name, TextureArchive* archive);
s32 TextureArchiveLoad(TextureFile* file, s32 name);
TextureArchive* TextureArchiveRemove(TextureFile* file);
void TextureArchivesForget(void);
Texture* TextureFind(u32 name);                                 /* not found: the first there is */
s32 TextureHasPalette(GXTexObj* texture);
void TextureImageLoad(TextureImage* image, TPLFile* tpl, u32 index);
Texture* TextureFindImage(u32 name, TextureImage* image);       /* not found: NULL */
Texture* TextureFindImageIn(u32 archive, u32 name, TextureImage* image);
TPLFile* TextureArchiveTpl(u32 name);
Texture* TextureFindIn(u32 archive, u32 name);                  /* that archive first, then all */
TextureArchive* TextureArchiveFind(u32 name);                   /* the archive with that name */
void TextureSize(s32* width, s32* height, s32* x, s32* y, Texture* texture);
void TextureImageSize(s32* width, s32* height, s32* x, s32* y, GXTexObj* texture);
void fn_7F3B6AEC(void* p);                                      /* frees it at the end of the frame */
void TextureUnlink(Texture* texture);                           /* out of its archive's list */

#endif
