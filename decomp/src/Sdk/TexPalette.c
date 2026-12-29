#include "Sdk/DVD.h"
#include "Sdk/GX.h"
#include "Sdk/NameCache.h"
#include "Sdk/OS.h"

/* Texture files (.tpl): several pictures in one file, each perhaps with a palette. */

enum { kTplVersion = 0x20AF30 };

static u8 sKeepFiles;               /* whether files stay in gTplFiles; nothing turns it on */

static void TPLLoad(TPLFile** file, const char* name);
static void TPLUnpack(TPLFile* file);
static void TPLFree(void** file);

void TPLGetPalette(TPLFile** file, const char* name) {
    void (*release)(void** file) = TPLFree;
    if (sKeepFiles) *file = NameCacheGet(&gTplFiles, name);
    if (*file == NULL) {
        TPLLoad(file, name);
        if (sKeepFiles) {
            NameCacheAdd(&gTplFiles, name, *file, release);
            NameCacheGet(&gTplFiles, name);
        }
    }
}

static void TPLLoad(TPLFile** file, const char* name) {
    DVDFileInfo info;
    DVDOpen(name, &info);
    *file = OSAllocFromHeap(gOSCurrentHeap, (info.mLength + 31) & ~31);
    DVDReadPrio(&info, *file, (info.mLength + 31) & ~31, 0, 2);
    DVDClose(&info);
    TPLUnpack(*file);
}

/* Turns the offsets in the file into addresses; pictures and palettes can be shared, so each notes that it is done. */
static void TPLUnpack(TPLFile* file) {
    u16 i;
    if (file->mVersion != kTplVersion) OSPanic("texPalette.c", 86, "invalid version number for texture palette");
    file->mEntries = (TPLEntry*)((u32)file->mEntries + (u32)file);
    for (i = 0; i < file->mCount; i++) {
        if (file->mEntries[i].mImage != NULL) {
            file->mEntries[i].mImage = (TPLImage*)((u8*)file + (u32)file->mEntries[i].mImage);
            if (!file->mEntries[i].mImage->mUnpacked) {
                file->mEntries[i].mImage->mData = (u8*)file + (u32)file->mEntries[i].mImage->mData;
                file->mEntries[i].mImage->mUnpacked = 1;
            }
        }
        if (file->mEntries[i].mPalette != NULL) {
            file->mEntries[i].mPalette = (TPLPalette*)((u8*)file + (u32)file->mEntries[i].mPalette);
            if (!file->mEntries[i].mPalette->mUnpacked) {
                file->mEntries[i].mPalette->mColors = (u8*)file + (u32)file->mEntries[i].mPalette->mColors;
                file->mEntries[i].mPalette->mUnpacked = 1;
            }
        }
    }
}

TPLEntry* TPLGet(TPLFile* file, u32 which) {
    return &file->mEntries[which];
}

static void TPLFree(void** file) {
    OSFreeToHeap(gOSCurrentHeap, *file);
    *file = NULL;
}

void TPLGetGXTexObjFromPalette(TPLFile* file, GXTexObj* texture, u32 which) {
    TPLEntry* entry = TPLGet(file, which);
    u8 mipmap;
    if (entry->mImage->mMinLod == entry->mImage->mMaxLod) {
        mipmap = 0;
    } else {
        mipmap = 1;
    }
    GXInitTexObj(texture, entry->mImage->mData, entry->mImage->mWidth, entry->mImage->mHeight, entry->mImage->mFormat,
                 entry->mImage->mWrapS, entry->mImage->mWrapT, mipmap);
    GXInitTexObjLOD(texture, entry->mImage->mMinFilter, entry->mImage->mMagFilter, entry->mImage->mMinLod, entry->mImage->mMaxLod,
                    entry->mImage->mLodBias, 0, entry->mImage->mEdgeLod, 0);
}

void TPLGetGXTexObjFromPaletteCI(TPLFile* file, GXTexObj* texture, GXTlutObj* palette, s32 slot, u32 which) {
    TPLEntry* entry = TPLGet(file, which);
    u8 mipmap;
    if (entry->mImage->mMinLod == entry->mImage->mMaxLod) {
        mipmap = 0;
    } else {
        mipmap = 1;
    }
    GXInitTlutObj(palette, entry->mPalette->mColors, entry->mPalette->mFormat, entry->mPalette->mCount);
    GXInitTexObjCI(texture, entry->mImage->mData, entry->mImage->mWidth, entry->mImage->mHeight, entry->mImage->mFormat,
                   entry->mImage->mWrapS, entry->mImage->mWrapT, mipmap, slot);
    GXInitTexObjLOD(texture, entry->mImage->mMinFilter, entry->mImage->mMagFilter, entry->mImage->mMinLod, entry->mImage->mMaxLod,
                    entry->mImage->mLodBias, 0, entry->mImage->mEdgeLod, 0);
}
