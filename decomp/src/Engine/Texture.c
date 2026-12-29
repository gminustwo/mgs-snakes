#include "Engine/Memory.h"
#include "Engine/Texture.h"
#include "Engine/ObjectDraw.h"

/* The archives of textures in memory, and finding a texture by its name. An archive is a file of the PlayStation 2 version (a list of
 * textures with their registers) with a .tpl file behind it that has the pictures. */

extern s32 lbl_8059B6CC;
extern u32 gLoadedArchive;

s32 gSharedVideoMemory = 0xA0000;   /* the next free address for a shared archive */

static void TextureArchivePlace(TextureArchive* archive, s32 shared);

void TextureArchivesFree(void) {
    s32 i;

    for (i = 0; i < gTextureArchiveCount; i++) {
        GV_FreeMemory(gTextureArchives[i]);
        gTextureArchives[i] = NULL;
    }
    gTextureArchiveCount = 0;
    lbl_8059B6CC = 0;
    gSharedVideoMemory = 0xA0000;
}

s32 TextureArchiveAdd(TextureFile* file, s32 name, TextureArchive* archive) {
    s32 shared = 0;

    if (name & 0x80000000) {
        shared = 1;
    }
    gTextureArchives[gTextureArchiveCount++] = archive;
    MemClear(archive, sizeof(TextureArchive));
    name &= 0xFFFFFF;
    archive->mFile = file;
    archive->mTextures = file->mTextures;
    archive->mName = name;
    archive->x348 = 0;
    archive->mTpl = (TPLFile*)(file->mTplOffset + (s32)file);
    archive->x33c = (void*)(file->x1c + (s32)file);
    archive->mSize = (archive->mFile->mBlocks + archive->mFile->mPaletteBlocks) << 8;
    TextureArchivePlace(archive, shared);
    gLoadedArchive = name;
    if (!shared) {
        TPLBind(archive->mTpl);
    }
    return 1;
}

s32 TextureArchiveLoad(TextureFile* file, s32 name) {
    TextureArchive* archive = GV_AllocMemory(sizeof(TextureArchive));

    return TextureArchiveAdd(file, name, archive);
}

/* Takes the file's archive off the list. */
TextureArchive* TextureArchiveRemove(TextureFile* file) {
    s32 count;
    TextureArchive* archive;
    s32 i;
    TextureArchive* found;

    count = gTextureArchiveCount;
    for (i = 0; i < count; i++) {
        archive = gTextureArchives[i];
        if ((s32)file == (s32)archive->mFile) {
            found = archive;
            count--;
            for (; i < count; i++) {
                gTextureArchives[i] = gTextureArchives[i + 1];
            }
            gTextureArchiveCount--;
            return found;
        }
    }
    return NULL;
}

void TextureArchivesForget(void) {
    s32 i;

    for (i = 0; i < gTextureArchiveCount; i++) {
        gTextureArchives[i]->x340 = 0;
    }
}

Texture* TextureFind(u32 name) {
    TextureArchive* archive2;
    TextureArchive* archive;
    TextureFile* file;
    s32 count;
    s32 j;
    s32 i;
    Texture* texture;
    s32 k;
    Texture* texture2;
    s32 k2;

    count = gTextureArchiveCount;
    for (i = 0; i < count; i++) {
        archive = gTextureArchives[i];
        texture = archive->mTextures;
        for (k = archive->mFile->mCount; k > 0; k--, texture++) {
            if (texture->mName == name) {
                gFoundTpl = archive->mTpl;
                return texture;
            }
        }
    }
    for (j = 0; j < count; j++) {
        archive2 = gTextureArchives[j];
        file = archive2->mFile;
        if (!(file->mFlags & kTextureFileShared)) {
            for (k2 = file->mCount, texture2 = archive2->mTextures; k2 > 0; k2--, texture2++) {
                if (texture2->mName == name) {
                    gFoundTpl = archive2->mTpl;
                    return texture2;
                }
            }
        }
    }
    if (count != 0) {
        gFoundTpl = gTextureArchives[0]->mTpl;
        return gTextureArchives[0]->mTextures;
    }
    return NULL;
}

s32 TextureHasPalette(GXTexObj* texture) {
    switch (GXGetTexObjFmt(texture)) {
    default:
        return 0;
    case 8:
    case 9:
    case 10:
        return 1;
    }
}

void TextureImageLoad(TextureImage* image, TPLFile* tpl, u32 index) {
    u32 which;

    image->mTpl = tpl;
    which = image->mIndex = index;
    if (TPLGet(tpl, which)->mPalette != NULL) {
        TPLGetGXTexObjFromPaletteCI(tpl, &image->mTexture, &image->mPalette, 0, which);
    } else {
        TPLGetGXTexObjFromPalette(tpl, &image->mTexture, which);
    }
}

Texture* TextureFindImage(u32 name, TextureImage* image) {
    TextureArchive* archive;
    s32 count;
    TextureArchive* archive2;
    Texture* texture;
    s32 k;
    s32 i;
    TextureFile* file;
    s32 k2;
    s32 j;
    Texture* texture2;

    count = gTextureArchiveCount;
    for (i = 0; i < count; i++) {
        archive = gTextureArchives[i];
        texture = archive->mTextures;
        for (k = archive->mFile->mCount; k > 0; k--, texture++) {
            if (texture->mName == name) {
                TextureImageLoad(image, archive->mTpl, texture->mIndex);
                return texture;
            }
        }
    }
    for (j = 0; j < count; j++) {
        archive2 = gTextureArchives[j];
        file = archive2->mFile;
        if (!(file->mFlags & kTextureFileShared)) {
            for (k2 = file->mCount, texture2 = archive2->mTextures; k2 > 0; k2--, texture2++) {
                if (texture2->mName == name) {
                    TextureImageLoad(image, archive2->mTpl, texture2->mIndex);
                    return texture2;
                }
            }
        }
    }
    return NULL;
}

Texture* TextureFindImageIn(u32 from, u32 name, TextureImage* image) {
    TextureArchive* archive;
    TextureArchive* archive2;
    Texture* texture;
    s32 k2;
    s32 k;
    s32 count;
    Texture* texture2;
    s32 i;
    s32 j;

    count = gTextureArchiveCount;
    for (i = 0; i < count; i++) {
        archive = gTextureArchives[i];
        if (from == archive->mName) {
            texture = archive->mTextures;
            for (k = archive->mFile->mCount; k > 0; k--, texture++) {
                if (texture->mName == name) {
                    TextureImageLoad(image, archive->mTpl, texture->mIndex);
                    return texture;
                }
            }
        }
    }
    for (j = 0; j < count; j++) {
        archive2 = gTextureArchives[j];
        texture2 = archive2->mTextures;
        for (k2 = archive2->mFile->mCount; k2 > 0; k2--, texture2++) {
            if (texture2->mName == name) {
                TextureImageLoad(image, archive2->mTpl, texture2->mIndex);
                return texture2;
            }
        }
    }
    return NULL;
}

TPLFile* TextureArchiveTpl(u32 name) {
    s32 i;

    for (i = 0; i < gTextureArchiveCount; i++) {
        if (name == gTextureArchives[i]->mName) {
            return gTextureArchives[i]->mTpl;
        }
    }
    return NULL;
}

Texture* TextureFindIn(u32 from, u32 name) {
    TextureArchive* archive;
    s32 k;
    TextureArchive* archive2;
    Texture* texture2;
    s32 count;
    s32 k2;
    s32 i;
    Texture* texture;
    s32 j;

    count = gTextureArchiveCount;
    for (i = 0; i < count; i++) {
        archive = gTextureArchives[i];
        if (from == archive->mName) {
            texture = archive->mTextures;
            for (k = archive->mFile->mCount; k > 0; k--, texture++) {
                if (texture->mName == name) {
                    gFoundTpl = archive->mTpl;
                    return texture;
                }
            }
        }
    }
    for (j = 0; j < count; j++) {
        archive2 = gTextureArchives[j];
        texture2 = archive2->mTextures;
        for (k2 = archive2->mFile->mCount; k2 > 0; k2--, texture2++) {
            if (texture2->mName == name) {
                gFoundTpl = archive2->mTpl;
                return texture2;
            }
        }
    }
    if (count != 0) {
        gFoundTpl = gTextureArchives[0]->mTpl;
        return gTextureArchives[0]->mTextures;
    }
    return NULL;
}

TextureArchive* TextureArchiveFind(u32 name) {
    TextureArchive** at = gTextureArchives;
    s32 i;

    for (i = 0; i < gTextureArchiveCount; i++, at++) {
        if (((*at)->mName & 0xFFFFFF) == name) {
            return *at;
        }
    }
    return NULL;
}

s32 ModelTextureSet(Model* model) {
    return model->mTextureSet;
}

/* The size as TEX0 has it: powers of 2, always one texel more than the width. */
void TextureSize(s32* width, s32* height, s32* x, s32* y, Texture* texture) {
    s32 w = (1 << ((texture->mTex0 >> 26) & 15)) + 1;
    s32 h = (1 << ((texture->mTex0 >> 30) & 15)) + 1;

    if (width != NULL) {
        *width = w;
    }
    if (height != NULL) {
        *height = h;
    }
    if (x != NULL) {
        *x = 0;
    }
    if (y != NULL) {
        *y = 0;
    }
}

void TextureImageSize(s32* width, s32* height, s32* x, s32* y, GXTexObj* texture) {
    if (width != NULL) {
        *width = GXGetTexObjWidth(texture);
    }
    if (height != NULL) {
        *height = GXGetTexObjHeight(texture);
    }
    if (x != NULL) {
        *x = 0;
    }
    if (y != NULL) {
        *y = 0;
    }
}

void fn_7F3B6AEC(void* p) {
    MemoryFreeLater(p);
}

/* Out of its archive's list. */
void TextureUnlink(Texture* texture) {
    Texture* next;
    Texture* prev;
    TextureArchive* archive;

    if (texture == NULL) {
        return;
    }
    next = texture->mNext;
    archive = texture->mOwner;
    prev = texture->mPrev;
    if (next != NULL) {
        next->mPrev = prev;
    }
    if (prev != NULL) {
        prev->mNext = next;
    }
    if (next == NULL) {
        archive->mFirst = prev;
    }
}

static void TexturePlace(u32 name, Texture* texture, u64 address, s32 shared) {
    texture->mTex0 += address;
    texture->mUpload += address;
    if (shared) {
        texture->mArchive = name | 0x80000000;
    } else {
        texture->mArchive = name;
    }
}

/* Gives its textures their addresses in video memory. */
static void TextureArchivePlace(TextureArchive* archive, s32 loaded) {
    s32 shared;
    s32 i;
    s32 block;
    s32 palettes;
    Texture* texture;

    palettes = (archive->mFile->mPaletteBlocks + 31) & ~31;
    if (archive->mFile->mFlags & kTextureFileShared) {
block = gSharedVideoMemory / 64;
gSharedVideoMemory += (archive->mFile->mBlocks + palettes) << 6;
shared = 1;
    } else {
        block = 0x2800;
        shared = 0;
    }
    archive->mFirstBlock = block;
    archive->mPaletteBlock = block + archive->mFile->mBlocks;
    archive->mAddress = (u64)(u32)archive->mFirstBlock + ((u64)archive->mPaletteBlock << 32);
    texture = archive->mTextures;
    for (i = archive->mFile->mCount; i > 0; i--, texture++) {
        if (!loaded) {
            TexturePlace(archive->mName, texture, archive->mAddress, shared);
        }
    }
}
