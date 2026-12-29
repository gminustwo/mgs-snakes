#include "Sdk/GX.h"

/* The offsets in a file of textures become addresses. Several entries may share a picture or its colors: those are done once. */
void TPLBind(TPLFile* file) {
    u16 i;

    file->mEntries = (TPLEntry*)((u32)file->mEntries + (u32)file);
    for (i = 0; i < file->mCount; i++) {
        if (file->mEntries[i].mImage != NULL) {
            file->mEntries[i].mImage = (TPLImage*)((u32)file + (u32)file->mEntries[i].mImage);
            if (!file->mEntries[i].mImage->mUnpacked) {
                file->mEntries[i].mImage->mData = (void*)((u32)file + (u32)file->mEntries[i].mImage->mData);
                file->mEntries[i].mImage->mUnpacked = 1;
            }
        }
        if (file->mEntries[i].mPalette != NULL) {
            file->mEntries[i].mPalette = (TPLPalette*)((u32)file + (u32)file->mEntries[i].mPalette);
            if (!file->mEntries[i].mPalette->mUnpacked) {
                file->mEntries[i].mPalette->mColors = (void*)((u32)file + (u32)file->mEntries[i].mPalette->mColors);
                file->mEntries[i].mPalette->mUnpacked = 1;
            }
        }
    }
}
