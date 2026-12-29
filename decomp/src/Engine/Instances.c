#include "Engine/Instances.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Scratchpad.h"
#include "Engine/ObjectDraw.h"
#include "Engine/gcn_dgd.h"
#include "Engine/Texture.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"
#include "Sdk/MTX.h"
#include "Sdk/OS.h"

enum { kListSize = 0x4000 };

/* What is to be drawn, and the archive that has its texture. */
typedef struct FoundInstances {
    Instances* mInstances;
    TextureArchive* mArchive;
} FoundInstances;

typedef struct WantedInstances {
    Instances* mInstances;
    s32 mTextureSet;
} WantedInstances;

extern s32 sReady;
extern DrawHook sHook;


void InstancesDraw(Channel* channel, s32 buffer, DrawList* list, s32 stage);
static void InstancesSetup(void);

void InstancesInit(void) {
    if (!sReady) {
        DrawHookInit(&sHook, 0x6940F2, 0xF1, 2, 0, InstancesDraw, 0x80);
        DrawHookAdd(&sHook);
        sReady = 1;
    }
}

s32 InstancesShow(Instances* instances) {
    if (!sReady) {
        return -1;
    }
    DrawListAddTo(sHook.mList, instances);
    return 0;
}

void InstancesHide(Instances* instances) {
    if (sReady) {
        DrawListRemoveFrom(sHook.mList, instances);
    }
}

void InstancesMakeList(Instances* instances) {
    ModelMesh* mesh = instances->mMesh;
    Texture* texture;
    s32 index, i;
    ModelStrip* strip;
    s32 k;

    instances->mList = DisplayListAlloc(kListSize);
    DCInvalidateRange(instances->mList, kListSize);
    GXBeginDisplayList(instances->mList, kListSize);
    GXResetWriteGatherPipe();
    GXSetArray(9, instances->mPositions, 6);
    GXSetArray(10, instances->mNormals, 3);
    GXSetArray(13, instances->mTexCoords, 4);
    if (mesh->mTextures[0] != NULL && mesh->mTextures[1] == NULL && mesh->mTextures[2] == NULL) {
        texture = mesh->mTextures[0];
    } else {
        texture = mesh->mTextures[1];
    }
    index = texture->mIndex;
    DrawForgetTextures2();
    DrawLoadTextures(gDrawTpl, index, -1, -1, 0, 0);
    for (i = 0; i < mesh->mStripCount; i++) {
        strip = &mesh->mStrips[i];
        GXBegin(kGXTriangleStrip, 1, strip->mPointCount);
        for (k = 0; k < strip->mPointCount; k++) {
            s16 position = strip->x0_[k];
            s16 normal = strip->x8_[k];
            s16 texCoord = mesh->x14_[strip->x4_[k]];

            GXPosition1x16(position);
            GXNormal1x16(normal);
            GXTexCoord1x16(texCoord);
        }
        GXEnd();
    }
    instances->mListSize = GXEndDisplayList();
}

s32 InstancesDrawOne(Instances* instances, Mtx view) {
    s32 i;
    Mtx matrix, none;
    GXColor color;

    InstancesSetup();
    GXSetAlphaCompare(7, 0, 0, 7, 0);
    GXSetZCompLoc(1);
    if (instances->mFlags & kInstancesCutOut) {
        GXSetZCompLoc(0);
        GXSetAlphaCompare(6, 15, 0, 3, 255);
    }
    if (instances->mList == NULL) {
        InstancesMakeList(instances);
    }
    for (i = 0; i < instances->mCount; i++) {
        color.r = instances->mInstances[i].r;
        color.g = instances->mInstances[i].g;
        color.b = instances->mInstances[i].b;
        color.a = 0;
        if (instances->mInstances[i].mAlpha != 0) {
            color.a = instances->mInstances[i].mAlpha * 2 - 1;
        }
        MatrixToMtx(&instances->mInstances[i].mMatrix, matrix);
        PSMTXConcat(view, matrix, matrix);
        GXSetCurrentMtx(0);
        GXLoadPosMtxImm(matrix, 0);
        if (instances->mFlags & kInstancesPlain) {
            GXSetZMode(1, 1, 0);
        } else if (color.a != 255) {
            GXSetZMode(1, 3, 0);
        } else {
            GXSetZMode(1, 3, 1);
        }
        GXSetTevColor(1, color);
        GXCallDisplayList(instances->mList, instances->mListSize);
    }
    PSMTXIdentity(none);
    GXSetCurrentMtx(0);
    GXLoadPosMtxImm(none, 0);
    if (instances->mFlags & kInstancesCutOut) {
        GXSetAlphaCompare(7, 0, 0, 7, 0);
        GXSetZCompLoc(1);
        GXSetZMode(1, 3, 1);
    }
    return 1;
}

void InstancesDraw(Channel* channel, s32 buffer, DrawList* list, s32 stage) {
    TextureArchive* at;
    Mtx view;
    Instances* instances;
    u8* pad;
    s32 i;
    Matrix projection;
    s32 k;
    s32 count;
    WantedInstances* wanted;
    TextureArchive** archive;
    void** item;
    FoundInstances* found;
    s32 foundCount;
    s32 hidden;
    s32 last;

    MTX44Transpose(&channel->mProjection, &projection);
    GXSetProjection((f32(*)[4])&projection, 0);
    MatrixToMtx(&channel->mView, view);
    pad = gScratchpad;
    hidden = kInstancesNotIn << channel->mNumber;
    if (list->mCount == 0) {
        return;
    }
    wanted = (WantedInstances*)(pad + 0x1040);
    item = list->mItems;
    count = 0;
    for (i = list->mCount; i > 0; i--) {
        instances = *item;
        if (!(instances->mFlags & hidden) && (instances->mGroups & gShownGroups)) {
            wanted[count].mInstances = instances;
            wanted[count].mTextureSet = instances->mTextureSet;
            count++;
        }
        item++;
    }
    if (count == 0) {
        return;
    }
    found = (FoundInstances*)lbl_80585E18;
    foundCount = 0;
    archive = gTextureArchives;
    for (i = gTextureArchiveCount; i > 0; i--) {
        at = *archive;
        if (!(at->mFile->mFlags & kTextureFileShared)) {
            for (k = 0; k < count; k++) {
                if ((s32)at->mName == wanted[k].mTextureSet) {
                    found->mInstances = wanted[k].mInstances;
                    found->mArchive = at;
                    foundCount++;
                    found++;
                }
            }
        }
        archive++;
    }
    last = -1;
    found = (FoundInstances*)lbl_80585E18;
    for (i = foundCount; i > 0; i--) {
        at = found->mArchive;
        if ((s32)at != last) {
            at->x348 = 1;
            gDrawTpl = at->mTpl;
            last = (s32)found->mArchive;
        }
        InstancesDrawOne(found->mInstances, view);
        found++;
    }
}

Instances* InstancesNew(ModelMesh* mesh, s32 flags, s32 count, s32 xc, Model* model) {
    Instances* instances;
    s32 size = count * sizeof(Instance) + 0x54;

    instances = GV_AllocMemory(size);
    if (instances == NULL) {
        return NULL;
    }
    MemClear(instances, size);
    instances->mFlags = flags | 0xC0;
    instances->mCount = count;
    instances->xc_ = xc;
    instances->mTexture = mesh->mTextures[0];
    instances->mMesh = mesh;
    instances->mTextureSet = model->mTextureSet;
    instances->mPositions = model->mPositions;
    instances->mNormals = model->mNormals;
    instances->mTexCoords = model->mTexCoords;
    instances->mPositionCount = model->mPositionCount;
    instances->mNormalCount = model->mNormalCount;
    instances->mTexCoordCount = model->mTexCoordCount;
    return instances;
}

void InstancesFree(Instances* instances) {
    if (instances->mList != NULL) {
        MemoryFreeLater(instances->mList);
    }
    MemoryFreeLater(instances);
}

static void InstancesSetup(void) {
    DrawSetCull(0, 0);
    GXInvalidateVtxCache();
    GXClearVtxDesc();
    GXSetVtxDesc(9, 3);
    GXSetVtxDesc(10, 3);
    GXSetVtxDesc(13, 3);
    {
        GXColor color = {255, 255, 255, 255};
        GXSetChanMatColor(4, color);
    }
    GXSetNumChans(1);
    {
        GXColor color = {255, 255, 255, 255};
        GXSetChanAmbColor(4, color);
    }
    {
        GXColor color = {255, 255, 255, 255};
        GXSetTevColor(1, color);
    }
    GXSetNumChans(1);
    GXSetChanCtrl(4, 0, 0, 0, 0, 0, 2);
    GXSetTevOrder(0, 0, 3, 4);
    GXSetTevColorIn(0, 15, 8, 2, 15);
    GXSetTevAlphaIn(0, 7, 4, 1, 7);
    GXSetTevColorOp(0, 0, 0, 0, 1, 0);
    GXSetTevAlphaOp(0, 0, 0, 0, 1, 0);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetNumIndStages(0);
    GXSetTexCoordGen(0, 0, 4, kGXIdentity);
    GXSetBlendMode(1, 4, 5, 3);
    GXSetZMode(1, 3, 1);
    GXSetColorUpdate(1);
    GXSetAlphaUpdate(0);
}
