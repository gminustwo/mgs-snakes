#include "Engine/ObjectPass.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Scratchpad.h"
#include "Engine/Texture.h"
#include "Engine/View.h"
#include "Engine/ViewClear.h"
#include "Engine/gcn_dgd.h"
#include "Sdk/MTX.h"


/* What the passes keep in the scratchpad. */
typedef struct PassPad {
    s32 mChannel;                   /* 0x00 */
    Matrix mView;                   /* 0x04 */
    s32 mNotIn;                     /* 0x44  kObjectNotIn << mChannel */
    WantedObject mWanted[1];        /* 0x48 */
} PassPad;



void ObjectDrawBlended(Object* object, s32 blended, s32 buffer);

s32 ObjectHasLists(Object* object) {
    if (object->x1a4_[0].x0_ != NULL || object->x1a4_[1].x0_ != NULL || object->x1a4_[2].x0_ != NULL) {
        return 1;
    }
    if (ObjectModelIndex(object, gModelCount, gModels) != -1 || ObjectModelIndex(object, gSkinModelCount, gSkinModels) != -1) {
        return 1;
    }
    return 0;
}

s32 ObjectModelIndex(Object* object, s32 count, u32* resources) {
    s32 found = -1;
    s32 i;

    for (i = 0; i < count; i++) {
        if (object->mModel->mResource == resources[i]) {
            found = i;
            break;
        }
    }
    return found;
}

void fn_7F3ADA9C(Object* object) {
    ObjectPart* part = object->mParts;
    s32 i;
    ObjectMesh* mesh;
    s32 k;

    for (i = 0; i < object->mPartCount; i++) {
        for (k = 0; k < part->mModel->mMeshCount; k++) {
            mesh = part->mMeshes;
            if (mesh->mFlags & 0x1000) {
                mesh->mFlags &= ~0x1000;
                break;
            }
        }
        part++;
    }
}

/* Of the shown objects those that blend. mask: only the ones with these bits in x14c_; 0: only those with none. */
void ObjectsDrawPass(Channel* channel, s32 buffer, s32 blended, s32 mask, s32 cull) {
    Mtx turned;
    s32 m;
    Mtx matrix;
    void** item;
    s32 on;
    Matrix projection;
    s32 last;
    WantedObject* wanted;
    s32 listed;
    s32 k;
    Object* object;
    s32 count;
    s32 foundCount;
    TextureArchive* at;
    TextureArchive** archive;
    s32 groups;
    s32 i;
    DrawList* list;
    PassPad* pad = (PassPad*)gScratchpad;
    s32 mirrored;
    FoundObject* found;

    list = channel->mLists;
    if (list == NULL) {
        return;
    }
    groups = gShownGroups;
    pad->mNotIn = kObjectNotIn << channel->mNumber;
    pad->mView = channel->mView;
    pad->mChannel = channel->mNumber;
    PSMTXTrans(matrix, 0.5f, 0.5f, 0.0f);
    GXLoadTexMtxImm(matrix, 0x52, 0);
    fn_7F3A911C(NULL, 1);
    MTX44Transpose(&channel->mProjection, &projection);
    GXSetProjection((f32(*)[4])&projection, 0);
    wanted = pad->mWanted;
    item = list->mItems;
    if (list->mCount != 0) {
        ReflectionsPrepare();
    }
    count = 0;
    listed = list->mCount;
    for (i = 0; i < listed; i++, item++) {
        object = *item;
        if (mask) {
            if (!(object->x14c_ & mask)) {
                continue;
            }
        } else if (object->x14c_ != 0) {
            continue;
        }
        if (object->mFlags & pad->mNotIn) {
            continue;
        }
        if (object->mFlags & kObjectHidden) {
            continue;
        }
        if (object->mParts[0].xf0_ != NULL && !(object->x14c_ & 1)) {
            object->x14c_ |= 1;
            continue;
        }
        if (!blended) {
            continue;
        }
        if (!(object->mFlags & 0x800)) {
            continue;
        }
        if (!gShowAllMaps && !(object->mGroups & gShownGroups)) {
            continue;
        }
        if (object->mFlags & 0x2000080) {
            continue;
        }
        if (!gShowAllMaps && object->mGroups != 0 && !(object->mGroups & groups)) {
            continue;
        }
        if (object->x60_ == 2) {
            continue;
        }
        wanted[count].mObject = object;
        wanted[count].mTextureSet = object->mTextureSet;
        count++;
    }
    if (count == 0) {
        return;
    }
    found = (FoundObject*)lbl_80585E18;
    foundCount = 0;
    for (m = 0; m < count; m++) {
        archive = gTextureArchives;
        for (k = gTextureArchiveCount; k > 0; k--) {
            at = *archive;
            if (!(at->mFile->mFlags & kTextureFileShared) && (s32)at->mName == wanted[m].mTextureSet) {
                found->mObject = wanted[m].mObject;
                found->mArchive = at;
                foundCount++;
                found++;
            }
            archive++;
        }
    }
    if (foundCount == 0) {
        return;
    }
    last = -1;
    DrawForgetTextures();
    MatrixToMtx(&channel->mProjection, turned);
    for (lbl_80561AB4.mRound = 0; lbl_80561AB4.mRound < 2; lbl_80561AB4.mRound++) {
        found = (FoundObject*)lbl_80585E18;
        for (i = foundCount; i > 0; i--) {
            mirrored = 0;
            at = found->mArchive;
            if ((s32)at != last) {
                at->x348 = 1;
                gDrawTpl = at->mTpl;
                last = (s32)found->mArchive;
            }
            BumpSetScale(found->mObject->x62_);
            if (channel->mNumber == kChannelSecond) {
                GXSetNumIndStages(0);
                GXSetTevDirect(1);
                GXSetTevDirect(2);
                GXSetTevDirect(3);
            }
            if (found->mObject->mFlags & 0x80000 || channel->mFlags & kChannelMirrored) {
                DrawSetCull(1, 0);
                mirrored = 1;
            }
            if (found->mObject->mFlags & 4) {
                fn_7F1DED48(0);
            } else if (lbl_8059F24C & 1 && (found->mObject->mFlags & 0x100 || found->mObject->mFlags & 0x20000000)) {
                fn_7F1DED48(0);
            } else {
                fn_7F1DED48(1);
            }
            DrawSetBlend(found->mObject->mAlpha);
            on = 0;
            if ((lbl_8059F24C & 1 && found->mObject->mFlags & 0x100) || lbl_8059BA80 & 1 || found->mObject->mFlags & 0x800000) {
                on = 1;
            }
            ObjectSetColor(on, found->mObject);
            if (found->mObject->mColor.a != 255 && ObjectHasLists(found->mObject)
                && ObjectModelIndex(found->mObject, gModelCount, gModels) != -1) {
                /* see-through: first only its depth, then the nearest surface */
                lbl_80561AB4.x14_ = 0;
                DrawBegin(2, channel->mWidth, channel->mHeight, channel->mX, channel->mY, 1, 0, 0);
                GXSetColorUpdate(0);
                GXSetAlphaUpdate(0);
                GXSetZCompLoc(0);
                GXSetAlphaCompare(6, 200, 0, 3, 255);
                ObjectDrawBlended(found->mObject, blended, buffer);
                lbl_80561AB4.x14_ = 1;
                DrawBegin(cull, channel->mWidth, channel->mHeight, channel->mX, channel->mY, 0, 0, found->mObject->mAlpha);
                on = 0;
                if ((lbl_8059F24C & 1 && found->mObject->mFlags & 0x100) || lbl_8059BA80 & 1 || found->mObject->mFlags & 0x800000) {
                    on = 1;
                }
                ObjectSetColor(on, found->mObject);
                GXSetZMode(1, 3, 1);
                ObjectDrawBlended(found->mObject, blended, buffer);
                GXSetZMode(1, 3, 1);
                GXSetColorUpdate(1);
                DrawBegin(cull, channel->mWidth, channel->mHeight, channel->mX, channel->mY, 1, 0, 0);
            } else {
                ObjectDrawBlended(found->mObject, blended, buffer);
            }
            if (mirrored) {
                DrawSetCull(cull, 0);
            }
            found++;
        }
    }
    lbl_80561AB4.mRound = 1;
    GXSetZCompLoc(1);
    GXSetAlphaCompare(7, 0, 0, 7, 0);
}

void ObjectPassBlended(Channel* channel, s32 buffer) {
    s32 cull = 2;

    if (channel->mFlags & kChannelMirrored) {
        cull = 1;
    }
    DrawBegin(cull, channel->mWidth, channel->mHeight, channel->mX, channel->mY, 1, 0, 0);
    ObjectsDrawPass(channel, buffer, 1, 0, cull);
    GXSetZCompLoc(1);
    GXSetAlphaCompare(7, 0, 0, 7, 0);
}

void ObjectPassAdded(Channel* channel, s32 buffer) {
    s32 cull = 2;

    if (channel->mFlags & kChannelMirrored) {
        cull = 1;
    }
    DrawBeginSkin(cull, channel->mWidth, channel->mHeight, channel->mX, channel->mY, 0, 1);
    lbl_80561AB4.mAdded = 1;
    ObjectsDrawPass(channel, buffer, 1, 1, cull);
    lbl_80561AB4.mAdded = 0;
    GXSetZCompLoc(1);
    GXSetAlphaCompare(7, 0, 0, 7, 0);
}

void ObjectDrawBlended(Object* object, s32 blended, s32 buffer) {
    PassPad* pad = (PassPad*)gScratchpad;
    Mtx view;
    s32 i;

    MatrixToMtx(&pad->mView, view);
    ObjectMakeSkin(object, pad->mChannel);
    for (i = 0; i < gModelCount; i++) {
        if (object->mModel->mResource == gModels[i]) {
            ObjectSetSkin(object, buffer, pad->mChannel);
            if (ObjectSkin(object, view, buffer, pad->mChannel)) {
                ObjectFlushSkin(object, object->mModel->mWeightCount, buffer, pad->mChannel);
            }
            if (!(object->mFlags & 0x10000000)) {
                ObjectDrawLists(gModelOwners[i], object, object, view, blended, 1, 1, 0, pad->mNotIn, pad->mChannel, 1);
            }
            return;
        }
    }
    if (gModelCount == kMostModels) {
        return;
    }
    gModelOwners[gModelCount] = ObjectMakeLists(object, object, blended, 0, 1, 1, 1);
    gModels[gModelCount] = object->mModel->mResource;
    gModelCount++;
    ObjectSetSkin(object, buffer, pad->mChannel);
    if (ObjectSkin(object, view, buffer, pad->mChannel)) {
        ObjectFlushSkin(object, object->mModel->mWeightCount, buffer, pad->mChannel);
    }
    if (!(object->mFlags & 0x10000000)) {
        ObjectDrawLists(gModelOwners[gModelCount - 1], object, object, view, blended, 1, 1, 0, pad->mNotIn, pad->mChannel, 1);
    }
}

void ObjectForget(Object* object) {
    s32 kept = 0;
    s32 i;
    u32 model;

    for (i = 0; i < gModelCount; i++) {
        model = gModels[i];
        gModelOwners[kept] = gModelOwners[i];
        gModels[kept] = model;
        if (gModelOwners[i] != object) {
            kept++;
        }
    }
    if (kept != gModelCount) {
        gModelOwners[kept] = NULL;
        gModels[kept] = 0;
        gModelCount--;
    }
}
