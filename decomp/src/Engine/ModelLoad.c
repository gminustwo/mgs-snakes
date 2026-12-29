#include "Engine/Light.h"
#include "Engine/ModelLoad.h"
#include "Engine/Resource.h"

/* Turns the offsets in freshly loaded files into pointers. */

/* 0 stays 0. */
#define RELOCATE(p, base) ((p) = (void*)((p) == NULL ? 0 : (s32)(p) + (s32)(base)))
#define ADD_BASE(p, base) ((p) = (void*)((s32)(p) + (s32)(base)))

typedef struct Track {
    u8 x0_[8];
    void* x8;                       /* 0x8 */
    void* xc;                       /* 0xC */
} Track;

typedef struct Tracks {
    Track mTracks[3];
} Tracks;
CHECK_SIZEOF(Tracks, 0x30);

typedef struct TracksMore {
    Track mTracks[3];
    void* x30;                      /* 0x30 */
    void* x34;                      /* 0x34 */
} TracksMore;
CHECK_SIZEOF(TracksMore, 0x38);

/* A 'c' file: how things move, one set of tracks each. */
typedef struct TrackFile {
    s32 mVersion;                   /* 0x0 */
    s32 mCount;                     /* 0x4 */
    s32 mFlags;                     /* 0x8  which pointers there are */
    u8 xc_[4];
    union {
        Tracks mOld[1];             /* 0x10 */
        TracksMore mNew[1];
    } u;
} TrackFile;

enum { kTracksOld = 0x6710FC };

typedef struct PartPiece {
    void* x0;
    void* x4;
    void* x8;
    u8 xc_[4];
} PartPiece;
CHECK_SIZEOF(PartPiece, 0x10);

typedef struct Part {
    u8 x00_[0x14];
    u16 mPieceCount;                /* 0x14 */
    u8 x16_[0x12];
    void* x28[6];                   /* 0x28 */
    u8 x40_[4];
    void* x44;                      /* 0x44 */
    PartPiece* mPieces;             /* 0x48 */
} Part;
CHECK_SIZEOF(Part, 0x4C);

typedef struct PartFile {
    u8 x00_[0x24];
    s32 mTextureSet;                /* 0x24  a guess */
    s32 mCount;                     /* 0x28 */
    u8 x2c_[4];
    Part* mParts;                   /* 0x30 */
    void* x34;                      /* 0x34 */
} PartFile;

typedef struct PackEntry {
    Model* mModel;                  /* 0x0 */
    s32 mName;                      /* 0x4 */
    u8 x8_[8];
} PackEntry;
CHECK_SIZEOF(PackEntry, 0x10);

typedef struct ModelPack {
    s32 mVersion;                   /* 0x0 */
    u8 x4_[8];
    s32 mCount;                     /* 0xC */
    PackEntry mEntries[1];          /* 0x10 */
} ModelPack;

enum { kModelPackVersion = 0x1BA13 };


static void fn_7F3BE2D0(Model* model) {
}

static void TracksRelocateOld(TrackFile* file) {
    Tracks* at = file->u.mOld;
    s32 i;

    for (i = file->mCount; i > 0; i--) {
        ADD_BASE(at->mTracks[0].x8, file);
        ADD_BASE(at->mTracks[1].x8, file);
        ADD_BASE(at->mTracks[2].x8, file);
        ADD_BASE(at->mTracks[0].xc, file);
        ADD_BASE(at->mTracks[1].xc, file);
        ADD_BASE(at->mTracks[2].xc, file);
        at++;
    }
}

static void TracksRelocate(TrackFile* file) {
    TracksMore* at = file->u.mNew;
    s32 i;

    for (i = file->mCount; i > 0; i--) {
        if (file->mFlags & 1) {
            ADD_BASE(at->mTracks[0].x8, file);
            ADD_BASE(at->mTracks[0].xc, file);
        }
        if (file->mFlags & 2) {
            ADD_BASE(at->mTracks[1].x8, file);
            ADD_BASE(at->mTracks[1].xc, file);
        }
        if (file->mFlags & 4) {
            ADD_BASE(at->mTracks[2].x8, file);
            ADD_BASE(at->mTracks[2].xc, file);
        }
        if (file->mFlags & 8) {
            ADD_BASE(at->x30, file);
        }
        if (file->mFlags & 0x10) {
            ADD_BASE(at->x34, file);
        }
        at++;
    }
}

/* The loops had something to do on the PlayStation 2 (a guess): here they only count. */
static void LightsRelocate(LightResource* file) {
    LightSet* group = file->mSets;
    s32 i, k;

    for (i = 0; i < file->mSetCount; i++) {
        ADD_BASE(group->mLights, file);
        if (group->mKind & 1) {
            for (k = group->mCount; k > 0; k--) {
            }
        } else if (group->mKind & 2) {
            for (k = group->mCount; k > 0; k--) {
            }
        } else if (group->mKind & 0x10) {
            for (k = group->mCount; k > 0; k--) {
            }
        } else if (group->mKind & 4) {
            for (k = group->mCount; k > 0; k--) {
            }
        }
        group++;
    }
}

static void PartsRelocate(PartFile* file) {
    s32 i;
    Part* part;
    s32 k;
    PartPiece* piece;

    RELOCATE(file->x34, file);
    RELOCATE(file->mParts, file);
    part = file->mParts;
    for (i = file->mCount; i > 0; i--, part++) {
        RELOCATE(part->x28[0], file);
        RELOCATE(part->x28[1], file);
        RELOCATE(part->x28[2], file);
        RELOCATE(part->x28[3], file);
        RELOCATE(part->x28[4], file);
        RELOCATE(part->x28[5], file);
        if (part->x44 != NULL) {
            RELOCATE(part->x44, file);
        }
        if (part->mPieces != NULL) {
            RELOCATE(part->mPieces, file);
        }
        if (part->mPieces != NULL) {
            piece = part->mPieces;
            for (k = 0; k < part->mPieceCount; k++) {
                if (piece->x0 != NULL) {
                    RELOCATE(piece->x0, file);
                }
                if (piece->x4 != NULL) {
                    RELOCATE(piece->x4, file);
                }
                if (piece->x8 != NULL) {
                    RELOCATE(piece->x8, file);
                }
                piece++;
            }
        }
        fn_7F3AF720(file->mTextureSet, part);
    }
}

s32 ModelLoad(Model* model, s32 name) {
    if (name & 0x80000000) {
        fn_7F3BE2D0(model);
        return 1;
    }
    ModelRelocate(model);
    fn_7F3BE2D0(model);
    return 1;
}

s32 MotionPlacesLoad(void* file, s32 name) {
    if (name & 0x80000000) {
        return 1;
    }
    if (((TrackFile*)file)->mVersion == kTracksOld) {
        TracksRelocateOld(file);
    } else {
        TracksRelocate(file);
    }
    return 1;
}

s32 LightsLoad(void* file, s32 name) {
    if (name & 0x80000000) {
        return 1;
    }
    LightsRelocate(file);
    return 1;
}

s32 LoadE(void* file, s32 name) {
    if (name & 0x80000000) {
        return 1;
    }
    PartsRelocate(file);
    return 1;
}

s32 ModelPackLoad(void* file, s32 name) {
    ModelPack* pack = file;
    u32 done;
    s32 i;
    Model* model;

    switch (pack->mVersion) {
    case kModelPackVersion:
        done = name & 0x80000000;
        for (i = 0; i < pack->mCount; i++) {
            if (!done) {
                model = (Model*)((s32)pack->mEntries[i].mModel + (s32)pack);
                ModelRelocateAgain(model);
            } else {
                model = pack->mEntries[i].mModel;
            }
            pack->mEntries[i].mModel = model;
            ResourcePut(ResourceId(pack->mEntries[i].mName, 'k'), model);
        }
        break;
    }
    return 1;
}

static void ModelLevelRelocate(ModelLevel* level, void* base, u32 set, Model* model) {
    s32 i, k, n;
    ModelMesh* mesh;
    ModelStrip* strip;

    ADD_BASE(level->mParts, base);
    for (i = 0; i < level->mPartCount; i++) {
        level->mParts[i].mMeshes = (ModelMesh*)((s32)base + (s32)level->mParts[i].mMeshes);
        if (level->mParts[i].mMeshCount == 0) {
            level->mParts[i].mMeshes = NULL;
        }
        for (k = 0; k < level->mParts[i].mMeshCount; k++) {
            mesh = &level->mParts[i].mMeshes[k];
            if (mesh->x14_ != NULL) {
                ADD_BASE(mesh->x14_, base);
            }
            if (mesh->x18_ != NULL) {
                ADD_BASE(mesh->x18_, base);
            }
            ModelMeshFindTextures(set, mesh, model);
            if (mesh->mStrips != NULL) {
                ADD_BASE(mesh->mStrips, base);
            }
            if (mesh->mStripCount != 0 && mesh->mStrips != NULL) {
                for (n = 0; n < mesh->mStripCount; n++) {
                    strip = &mesh->mStrips[n];
                    if (strip->x0_ != NULL) {
                        ADD_BASE(strip->x0_, base);
                    }
                    /* what it doesn't have of its own is the one before */
                    if (strip->x4_ != NULL) {
                        ADD_BASE(strip->x4_, base);
                    } else {
                        strip->x4_ = strip->x0_;
                    }
                    if (strip->x8_ != NULL) {
                        ADD_BASE(strip->x8_, base);
                    } else {
                        strip->x8_ = strip->x0_;
                    }
                    if (strip->xc_ != NULL) {
                        ADD_BASE(strip->xc_, base);
                    } else {
                        strip->xc_ = strip->x8_;
                    }
                    if (strip->x10_ != NULL) {
                        ADD_BASE(strip->x10_, base);
                    } else {
                        strip->x10_ = strip->xc_;
                    }
                    if (strip->mVertices != NULL) {
                        ADD_BASE(strip->mVertices, base);
                    }
                    if (strip->x18_ != NULL) {
                        ADD_BASE(strip->x18_, base);
                    }
                }
            }
        }
    }
    if (level->mFarther != NULL) {
        ADD_BASE(level->mFarther, base);
        for (i = 0; i < kObjectLevels; i++) {
            ModelLevelRelocate(&level->mFarther[i], base, set, model);
        }
    }
}

static void ModelLevelRelocateAgain(ModelLevel* level, void* base, s32 set, Model* model) {
    s32 i, k;

    ADD_BASE(level->mParts, base);
    for (i = 0; i < level->mPartCount; i++) {
        level->mParts[i].mMeshes = (ModelMesh*)((s32)base + (s32)level->mParts[i].mMeshes);
        for (k = 0; k < level->mParts[i].mMeshCount; k++) {
            ModelMeshFindTextures(set, &level->mParts[i].mMeshes[k], model);
        }
    }
    if (level->mFarther != NULL) {
        ADD_BASE(level->mFarther, base);
        for (i = 0; i < kObjectLevels; i++) {
            ModelLevelRelocateAgain(&level->mFarther[i], base, set, model);
        }
    }
}

void ModelRelocateAgain(Model* model) {
    if (model->mLevel != NULL) {
        ADD_BASE(model->mLevel, model);
    }
    ModelLevelRelocateAgain(model->mLevel, model->mLevel, model->mTextureSet, model);
}

void ModelRelocate(Model* model) {
    if (model->mLevel != NULL) {
        ADD_BASE(model->mLevel, model);
    }
    if (model->mPositions != NULL) {
        ADD_BASE(model->mPositions, model->mLevel);
    }
    if (model->mNormals != NULL) {
        ADD_BASE(model->mNormals, model->mLevel);
    }
    if (model->mTexCoords != NULL) {
        ADD_BASE(model->mTexCoords, model->mLevel);
    }
    if (model->mWeights != NULL) {
        ADD_BASE(model->mWeights, model->mLevel);
    }
    ModelLevelRelocate(model->mLevel, model->mLevel, model->mTextureSet, model);
}
