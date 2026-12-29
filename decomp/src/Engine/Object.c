#include "Engine/Channel.h"
#include "Engine/gcn_dgd.h"
#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Script.h"

enum { kPlainTexture = 0x9576EF };

extern s32 gObjectsMade;

void fn_7F3AF720(s32 set, struct Part* part) {
}

void ChannelObjectsFreed(Channel* channel) {
}

s32 ObjectNextSerial(void) {
    return ++gObjectsMade;
}

void ObjectSpreadPlace(Object* object) {
    s32 i;

    if (object->mLevels[0] != NULL) {
        for (i = 0; i < kObjectLevels; i++) {
            object->mLevels[i]->mMatrix.mRow[3].x = object->mMatrix.mRow[3].x;
            object->mLevels[i]->mMatrix.mRow[3].y = object->mMatrix.mRow[3].y;
            object->mLevels[i]->mMatrix.mRow[3].z = object->mMatrix.mRow[3].z;
            ObjectSpreadPlace(object->mLevels[i]);
        }
    }
}

Object* ObjectNew(Model* model, s32 flags, s32 x5e) {
    Object* object;
    s32 size;

    flags |= 0xC000;
    size = model->mLevelCount * kObjectHeadSize;
    size += model->mPartCount * sizeof(ObjectPart);
    object = GV_AllocMemory(size);
    if (object == NULL) {
        return NULL;
    }
    MemClear(object, size);
    if (model->mName == 0xB253A3 || model->mName == 0x4E9AE2) {
        flags |= 0x10000;
    }
    ObjectInit(object, model, object, model->mLevel, flags, x5e);
    return object;
}

void* ObjectInit(Object* object, Model* model, Object* whole, ModelLevel* level, s32 flags, s32 x5e) {
    GXColor white = {255, 255, 255, 255};
    ObjectMesh* mesh;
    ObjectPart* part;
    s32 i, bent, other, k;
    Texture* plain;
    ModelMesh* from;

    object->mLevel = level;
    object->x14c_ = 0;
    object->mMatrix = kIdentity;
    object->mModel = model;
    object->mPartCount = level->mPartCount;
    object->mFlags = flags;
    object->x5e_ = x5e;
    object->mLight = (Lighting*)&gDefaultLight;
    object->mTextureSet = ModelTextureSet(model);
    object->mMin.x = model->mMin.x;
    object->mMin.y = model->mMin.y;
    object->mMin.z = model->mMin.z;
    object->mMin.w = 1.0f;
    object->mMax.x = model->mMax.x;
    object->mMax.y = model->mMax.y;
    object->mMax.z = model->mMax.z;
    object->mMax.w = 1.0f;
    object->mCenter.x = model->mCenter.x;
    object->mCenter.y = model->mCenter.y;
    object->mCenter.z = model->mCenter.z;
    object->mCenter.w = 1.0f;
    object->mSerial = ObjectNextSerial();
    object->x62_ = model->x4a_ + 3;
    LightSourcesClear(&object->mLights, 1);
    object->mColor = white;
    object->mGroups = 0x7FFFFFFF;
    object->mSkinBuffer = -1;
    object->mAlpha = 0;
    object->x13c_[0] = -1;
    object->x13c_[1] = -1;
    object->x13c_[2] = -1;
    object->x148_ = 0;
    part = object->mParts;
    bent = 0;
    plain = TextureFindIn(object->mModel->mTextureSet, kPlainTexture);
    for (i = 0; i < object->mPartCount; i++) {
        other = 0;
        part->mMatrix = kIdentity;
        part->mLight = (Lighting*)&gDefaultLight;
        part->mModel = &level->mParts[i];
        part->mFlags = object->mFlags;
        part->mMeshCount = level->mParts[i].mMeshCount;
        part->mParent = level->mParts[i].mParent;
        part->mModelFlags = level->mParts[i].mFlags;
        part->mMin.x = level->mParts[i].mMin.x;
        part->mMin.y = level->mParts[i].mMin.y;
        part->mMin.z = level->mParts[i].mMin.z;
        part->mMax.x = level->mParts[i].mMax.x;
        part->mMax.y = level->mParts[i].mMax.y;
        part->mMax.z = level->mParts[i].mMax.z;
        part->x120_.x = level->mParts[i].x20_.x;
        part->x120_.y = level->mParts[i].x20_.y;
        part->x120_.z = level->mParts[i].x20_.z;
        part->x120_.w = 1.0f;
        part->mNumber = i;
        if (part->mMeshCount == 0 && part->mModel->x42_ != -1) {
            part++;
            continue;
        }
        part->xdc_[0] = NULL;
        part->xdc_[1] = NULL;
        part->xdc_[2] = NULL;
        part->xdc_[3] = NULL;
        part->xdc_[4] = NULL;
        mesh = GV_AllocMemory(part->mMeshCount * sizeof(ObjectMesh));
        part->mMeshes = mesh;
        if (mesh == NULL) {
            ObjectFree(object);
            return NULL;
        }
        MemClear(mesh, part->mMeshCount * sizeof(ObjectMesh));
        from = level->mParts[i].mMeshes;
        for (k = 0; k < level->mParts[i].mMeshCount; k++) {
            mesh->mFlags = from->mFlags;
            mesh->x8_ = 0;
            mesh->xe_ = 0;
            mesh->xf_ = 0;
            mesh->x10_ = 0;
            mesh->x11_ = 0;
            mesh->x12_ = 0;
            if (!(mesh->mFlags & 0x40)) {
                mesh->x10_ = 0;
            }
            if (!(mesh->mFlags & 0x80)) {
                mesh->x11_ = 0;
            }
            if (!(mesh->mFlags & 0x100)) {
                mesh->x12_ = 0;
            }
            if (from->mTextures[0] != NULL) {
                mesh->mTextures[0] = from->mTextures[0]->x20_;
            }
            if (from->mTextures[1] != NULL) {
                mesh->mTextures[1] = from->mTextures[1]->x20_;
            }
            if (from->mTextures[2] != NULL) {
                mesh->mTextures[2] = from->mTextures[2]->x20_;
            }
            if (from->mTextures[0] != plain) {
                other = 1;
            }
            if (from->mKind == 3) {
                bent = 1;
            }
            mesh->mKind = from->mKind;
            mesh++;
            from++;
        }
        if (!other) {
            part->mModel->mPlainTexture = 1;
        }
        part++;
    }
    if (bent) {
        object->mLights.mMode = 3;
    }
    if (level->mFarther != NULL) {
        for (i = 0; i < kObjectLevels; i++) {
            object->mLevels[i] = (Object*)part;
            part = ObjectInit((Object*)part, model, whole, &level->mFarther[i], flags, x5e);
        }
    }
    return part;
}

void fn_7F3AFD10(Object* object) {
    object->x13c_[0] = -1;
    object->x13c_[1] = -1;
    object->x13c_[2] = -1;
}

/* Leaves each vertex at most the two parts that move it most, half each, then keeps every combination only once. */
void ObjectSimplifyWeights(Object* object) {
    s32 n;
    ModelWeights* at;
    ObjectPart* part = object->mParts;
    s32 k;
    s32 i;
    ModelWeights* weights = object->mModel->mWeights;
    s32 from;
    ModelWeights* one;
    s32 to;
    s32 byte;
    s16* now;
    ModelStrip* strip;
    s32 number;
    ModelMesh* mesh;

    now = GV_AllocMemory(object->mModel->mWeightCount * sizeof(s16));
    if (now == NULL) {
        return;
    }
    for (i = 0; i < object->mModel->mWeightCount; i++) {
        s32 most = -1;
        s32 second = -1;
        s32 mostAt = -1;
        s32 secondAt = -1;

        at = &weights[i];
        number = 0;
        for (k = 0; k < 4; k++) {
            if (at->mParts[k] != 0xFF) {
                if (at->mWeights[k] > most) {
                    most = at->mWeights[k];
                    mostAt = k;
                }
                number++;
            }
        }
        switch (number) {
        case 1:
            at->mWeights[0] = 0x80;
            at->mWeights[1] = 0xFF;
            at->mWeights[2] = 0xFF;
            at->mWeights[3] = 0xFF;
            at->mParts[0] = at->mParts[mostAt];
            at->mParts[1] = 0xFF;
            at->mParts[2] = 0xFF;
            at->mParts[3] = 0xFF;
            break;
        case 2:
        case 3:
        case 4:
            for (k = 0; k < 4; k++) {
                if (at->mParts[k] != 0xFF && at->mWeights[k] > second && at->mWeights[k] <= most && k != mostAt) {
                    second = at->mWeights[k];
                    secondAt = k;
                }
            }
            at->mWeights[0] = 0x40;
            at->mWeights[1] = 0x40;
            at->mWeights[2] = 0xFF;
            at->mWeights[3] = 0xFF;
            at->mParts[0] = at->mParts[mostAt];
            at->mParts[1] = at->mParts[secondAt];
            at->mParts[2] = 0xFF;
            at->mParts[3] = 0xFF;
            break;
        }
    }
    number = 0;
    for (from = 0; from < object->mModel->mWeightCount; from++) {
        one = &weights[from];
        for (to = 0; to < number; to++) {
            s32 same = 1;

            for (byte = 0; byte < 8; byte++) {
                if (((u8*)&weights[to])[byte] != ((u8*)one)[byte]) {
                    same = 0;
                }
            }
            if (same) {
                now[from] = to;
                break;
            }
        }
        if (to == number) {
            weights[number].mWeights[0] = one->mWeights[0];
            weights[number].mWeights[1] = one->mWeights[1];
            weights[number].mWeights[2] = one->mWeights[2];
            weights[number].mWeights[3] = one->mWeights[3];
            weights[number].mParts[0] = one->mParts[0];
            weights[number].mParts[1] = one->mParts[1];
            weights[number].mParts[2] = one->mParts[2];
            weights[number].mParts[3] = one->mParts[3];
            number++;
            now[from] = to;
        }
    }
    object->mModel->mWeightCount = number;
    for (i = 0; i < object->mPartCount; i++) {
        mesh = part->mModel->mMeshes;
        for (k = 0; k < part->mModel->mMeshCount; k++) {
            strip = mesh->mStrips;
            for (n = 0; n < mesh->mStripCount; n++) {
                s16* vertex = strip->mVertices;

                for (to = 0; to < strip->mVertexCount; to++) {
                    if (vertex[to] != -1) {
                        vertex[to] = now[vertex[to]];
                    }
                }
                strip++;
            }
            mesh++;
        }
        part++;
    }
    GV_FreeMemory(now);
}

Object* ObjectNewFromParts(Model* model, s32 flags, s32 x5e, ModelPart** parts, s32 count) {
    Object* object;
    s32 size;

    flags |= 0xC000;
    size = model->mLevelCount * kObjectHeadSize + model->mPartCount * sizeof(ObjectPart);
    object = GV_AllocMemory(size);
    if (object == NULL) {
        return NULL;
    }
    MemClear(object, size);
    if (model->mName == 0xB253A3 || model->mName == 0x4E9AE2) {
        flags |= 0x10000;
    }
    ObjectInitFromParts(object, model, object, model->mLevel, flags, x5e, parts, count);
    return object;
}

/* The parts come from a list; where it has none, from the level, last first. Meant for models with one level: the end calls itself with
   the same object. */
void* ObjectInitFromParts(Object* object, Model* model, Object* whole, ModelLevel* level, s32 flags, s32 x5e, ModelPart** parts,
                          s32 count) {
    GXColor white = {255, 255, 255, 255};
    ObjectMesh* mesh;
    ObjectPart* part;
    s32 i, bent, k;
    ModelMesh* from;

    object->mLevel = level;
    object->mMatrix = kIdentity;
    object->mModel = model;
    object->mPartCount = level->mPartCount;
    object->mFlags = flags;
    object->x5e_ = x5e;
    object->mLight = (Lighting*)&gDefaultLight;
    object->mTextureSet = ModelTextureSet(model);
    object->mMin.x = model->mMin.x;
    object->mMin.y = model->mMin.y;
    object->mMin.z = model->mMin.z;
    object->mMin.w = 1.0f;
    object->mMax.x = model->mMax.x;
    object->mMax.y = model->mMax.y;
    object->mMax.z = model->mMax.z;
    object->mMax.w = 1.0f;
    object->mCenter.x = model->mCenter.x;
    object->mCenter.y = model->mCenter.y;
    object->mCenter.z = model->mCenter.z;
    object->mCenter.w = 1.0f;
    object->mSerial = ObjectNextSerial();
    object->mGroups = 0x7FFFFFFF;
    object->mColor = white;
    object->x62_ = model->x4a_ + 3;
    LightSourcesClear(&object->mLights, 1);
    object->mAlpha = 0;
    object->x13c_[0] = -1;
    object->x13c_[1] = -1;
    object->x13c_[2] = -1;
    object->x148_ = 0;
    part = object->mParts;
    bent = 0;
    for (i = level->mPartCount; i > 0; i--) {
        part->mMatrix = kIdentity;
        part->mLight = (Lighting*)&gDefaultLight;
        part->mFlags = object->mFlags;
        if (count > 0 && *parts != NULL) {
            part->mModel = *parts;
        } else {
            part->mModel = &level->mParts[i];
        }
        part->mMeshCount = part->mModel->mMeshCount;
        part->mParent = part->mModel->mParent;
        part->mModelFlags = part->mModel->mFlags;
        part->mMin.x = part->mModel->mMin.x;
        part->mMin.y = part->mModel->mMin.y;
        part->mMin.z = part->mModel->mMin.z;
        part->mMax.x = part->mModel->mMax.x;
        part->mMax.y = part->mModel->mMax.y;
        part->mMax.z = part->mModel->mMax.z;
        part->x120_.x = part->mModel->x20_.x;
        part->x120_.y = part->mModel->x20_.y;
        part->x120_.z = part->mModel->x20_.z;
        part->x120_.w = 1.0f;
        part->xdc_[0] = NULL;
        part->xdc_[1] = NULL;
        part->xdc_[2] = NULL;
        part->xdc_[3] = NULL;
        part->xdc_[4] = NULL;
        mesh = GV_AllocMemory(part->mMeshCount * sizeof(ObjectMesh));
        part->mMeshes = mesh;
        part->mNumber = i;
        if (mesh == NULL) {
            ObjectFree(object);
            return NULL;
        }
        MemClear(mesh, part->mMeshCount * sizeof(ObjectMesh));
        from = part->mModel->mMeshes;
        for (k = 0; k < part->mMeshCount; k++) {
            mesh->mFlags = from->mFlags;
            mesh->x8_ = 0;
            mesh->xe_ = 0;
            mesh->xf_ = 0;
            mesh->x10_ = 0;
            mesh->x11_ = 0;
            mesh->x12_ = 0;
            if (!(mesh->mFlags & 0x40)) {
                mesh->x10_ = 0;
            }
            if (!(mesh->mFlags & 0x80)) {
                mesh->x11_ = 0;
            }
            if (!(mesh->mFlags & 0x100)) {
                mesh->x12_ = 0;
            }
            if (from->mTextures[0] != NULL) {
                mesh->mTextures[0] = from->mTextures[0]->x20_;
            }
            if (from->mTextures[1] != NULL) {
                mesh->mTextures[1] = from->mTextures[1]->x20_;
            }
            if (from->mTextures[2] != NULL) {
                mesh->mTextures[2] = from->mTextures[2]->x20_;
            }
            if (from->mKind == 3) {
                bent = 1;
            }
            mesh->mKind = from->mKind;
            mesh++;
            from++;
        }
        part++;
        parts++;
        count--;
    }
    if (bent) {
        object->mLights.mMode = 3;
    }
    if (level->mFarther != NULL) {
        for (i = 0; i < kObjectLevels; i++) {
            object->mLevels[i] = (Object*)part;
            part = ObjectInitFromParts(object, model, object, model->mLevel, flags, x5e, parts, count);
        }
    }
    return part;
}

void ObjectSetPart(Object* object, Model* model, s32 number, s32 which) {
    ObjectPart* part = &object->mParts[number];
    ModelPart* now = &model->mLevel->mParts[which];
    ObjectMesh* mesh;
    s32 other = 0;
    Texture* plain;
    ModelMesh* from;
    s32 i;

    plain = TextureFindIn(model->mTextureSet, kPlainTexture);
    if (part->mMeshes != NULL) {
        GV_FreeMemory(part->mMeshes);
    }
    part->mModel = now;
    part->mMeshCount = now->mMeshCount;
    part->mMeshes = NULL;
    part->xdc_[0] = NULL;
    part->xdc_[1] = NULL;
    part->xdc_[2] = NULL;
    part->xdc_[3] = NULL;
    part->xdc_[4] = NULL;
    part->mParent = now->mParent;
    part->mModelFlags = now->mFlags;
    part->mMin.x = now->mMin.x;
    part->mMin.y = now->mMin.y;
    part->mMin.z = now->mMin.z;
    part->mMax.x = now->mMax.x;
    part->mMax.y = now->mMax.y;
    part->mMax.z = now->mMax.z;
    part->x120_.x = now->x20_.x;
    part->x120_.y = now->x20_.y;
    part->x120_.z = now->x20_.z;
    part->x120_.w = 1.0f;
    ObjectDropLists(object, 1);
    fn_7F3AFD10(object);
    object->mModel = model;
    object->mTextureSet = object->mModel->mTextureSet;
    mesh = GV_AllocMemory(part->mMeshCount * sizeof(ObjectMesh));
    part->mMeshes = mesh;
    if (mesh == NULL) {
        return;
    }
    MemClear(mesh, part->mMeshCount * sizeof(ObjectMesh));
    from = now->mMeshes;
    for (i = 0; i < now->mMeshCount; i++) {
        mesh->mFlags = from->mFlags;
        mesh->x8_ = 0;
        mesh->xe_ = 0;
        mesh->xf_ = 0;
        mesh->x10_ = 0;
        mesh->x11_ = 0;
        mesh->x12_ = 0;
        if (!(mesh->mFlags & 0x40)) {
            mesh->x10_ = 0;
        }
        if (!(mesh->mFlags & 0x80)) {
            mesh->x11_ = 0;
        }
        if (!(mesh->mFlags & 0x100)) {
            mesh->x12_ = 0;
        }
        if (from->mTextures[0] != NULL) {
            mesh->mTextures[0] = from->mTextures[0]->x20_;
        }
        if (from->mTextures[1] != NULL) {
            mesh->mTextures[1] = from->mTextures[1]->x20_;
        }
        if (from->mTextures[2] != NULL) {
            mesh->mTextures[2] = from->mTextures[2]->x20_;
        }
        if (from->mTextures[0] != plain) {
            other = 1;
        }
        mesh++;
        from++;
    }
    if (!other) {
        part->mModel->mPlainTexture = 1;
    }
}

/* All but the object's own memory, which is a piece of the nearest level's. */
void ObjectFreeLevel(Object* object) {
    ObjectPart* part;
    s32 i;

    if (object == NULL) {
        return;
    }
    if (object->mLevels[0] != NULL) {
        for (i = 0; i < kObjectLevels; i++) {
            if (object->mLevels[i] != NULL) {
                ObjectFreeLevel(object->mLevels[i]);
            }
        }
    }
    part = object->mParts;
    if (!(object->mFlags & kObjectFreeLater)) {
        for (i = object->mPartCount; i > 0; i--) {
            if (part->mMeshes != NULL) {
                GV_FreeMemory(part->mMeshes);
            }
            part++;
        }
    } else {
        for (i = object->mPartCount; i > 0; i--) {
            if (part->mMeshes != NULL) {
                MemoryFreeLater(part->mMeshes);
            }
            part++;
        }
    }
}

void ObjectFree(Object* object) {
    ObjectPart* part;
    s32 i;

    fn_8004C788();
    fn_8004C388();
    gVBlanks = 0;
    ObjectDropLists(object, 0);
    if (object == NULL) {
        return;
    }
    if (object->mShadow != NULL) {
        ObjectFree(object->mShadow);
        object->mShadow = NULL;
    }
    if (object->mLevels[0] != NULL) {
        for (i = 0; i < kObjectLevels; i++) {
            if (object->mLevels[i] != NULL) {
                ObjectFreeLevel(object->mLevels[i]);
            }
        }
    }
    part = object->mParts;
    if (!(object->mFlags & kObjectFreeLater)) {
        for (i = object->mPartCount; i > 0; i--) {
            if (part->mMeshes != NULL) {
                GV_FreeMemory(part->mMeshes);
            }
            part++;
        }
        GV_FreeMemory(object);
    } else {
        for (i = object->mPartCount; i > 0; i--) {
            if (part->mMeshes != NULL) {
                MemoryFreeLater(part->mMeshes);
            }
            part++;
        }
        MemoryFreeLater(object);
    }
}

void ObjectAttach(Object* object, Object* more) {
    while (object->mNext != NULL) {
        object = object->mNext;
    }
    object->mNext = more;
}

void ObjectDetach(Object* object, Object* more) {
    if (more != NULL && object != NULL) {
        if (ObjectIsShown(object) == NULL) {
            return;
        }
        while (object->mNext != more) {
            object = object->mNext;
            if (object == NULL) {
                return;
            }
        }
        object->mNext = object->mNext->mNext;
    }
}

void ObjectSetShadow(Object* object, Object* shadow) {
    if (object == NULL || shadow == NULL) {
        return;
    }
    if (object->mModel->mSkeleton == shadow->mModel->mSkeleton) {
        object->mShadow = shadow;
    }
}

void ModelMeshFindTextures(s32 archive, ModelMesh* mesh, Model* model) {
    s32 i;

    for (i = 0; i < 3; i++) {
        if (mesh->mTextures[i] == NULL || mesh->mTextures[i] == (Texture*)1) {
            if (i == 0) {
                mesh->mTextures[i] = TextureFindIn(archive, (u32)mesh->mTextures[i]);
            }
        } else {
            mesh->mTextures[i] = TextureFindIn(archive, (u32)mesh->mTextures[i]);
        }
    }
}

s32 ModelReplaceTextures(u32 resource, PartTexture* list, s32 count) {
    s32 done = 0;
    Object* object;
    s32 i;

    object = ChannelFindObject(gChannels, resource);
    if (object != NULL) {
        TextureImage image;
        Texture* textures[10] = {0};

        for (i = 0; i < count; i++) {
            textures[i] = TextureFindImageIn(object->mModel->mTextureSet, list[i].mTexture, &image);
        }
        done = ObjectReplaceTextures(object, list, textures, count);
    }
    return done;
}

s32 ObjectReplaceTextures(Object* object, PartTexture* list, Texture** textures, s32 count) {
    s32 done = 0;
    s32 meshes, i, parts;
    ModelPart* part;
    s32 k;
    ModelMesh* mesh;
    s32 n, found;

    if (object->mLevels[0] != NULL) {
        for (i = 0; i < kObjectLevels; i++) {
            done = ObjectReplaceTextures(object->mLevels[i], list, textures, count);
        }
    }
    parts = object->mLevel->mPartCount;
    part = object->mLevel->mParts;
    for (i = 0; i < parts; i++) {
        found = 0;
        for (k = 0; k < count; k++) {
            if (part->mName == list[k].mPart) {
                found = 1;
                break;
            }
        }
        if (found) {
            meshes = part->mMeshCount;
            mesh = part->mMeshes;
            for (n = 0; n < meshes; n++) {
                mesh->mTextures[2] = textures[k];
                mesh++;
            }
            if (meshes > 0) {
                object->mFlags |= kObjectTexturesReplaced;
                done = 1;
            }
        }
        part++;
    }
    return done;
}

Object* ChannelFindObject(Channel* channel, u32 resource) {
    DrawList* list = channel->mLists;
    Object* found = NULL;
    void** at;
    Object* object;
    s32 i;

    if (list != NULL) {
        at = list->mItems;
        for (i = 0; i < list->mCount; i++, at++) {
            object = *at;
            if (object->mModel->mResource == resource) {
                found = object;
                break;
            }
        }
    }
    return found;
}

Object* ChannelFindObjectNamed(Channel* channel, s32 name) {
    DrawList* list = channel->mLists;
    Object* found = NULL;
    void** at;
    Object* object;
    s32 i;

    if (list != NULL) {
        at = list->mItems;
        for (i = 0; i < list->mCount; i++, at++) {
            object = *at;
            if (object->mName == name) {
                found = object;
                break;
            }
        }
    }
    return found;
}

void ObjectDropAll(Object* object, s32 later) {
    s32 i;

    ObjectDropLists(object, later);
    if (object == NULL) {
        return;
    }
    fn_7F3AB8E4(object, later);
    if (object->mLevels[0] != NULL) {
        for (i = 0; i < kObjectLevels; i++) {
            if (object->mLevels[i] != NULL) {
                ObjectDropLevel(object->mLevels[i], later);
            }
        }
    }
}

void ObjectDropLevel(Object* object, s32 later) {
    s32 i;

    if (object == NULL) {
        return;
    }
    fn_7F3AB8E4(object, later);
    if (object->mLevels[0] != NULL) {
        for (i = 0; i < kObjectLevels; i++) {
            if (object->mLevels[i] != NULL) {
                ObjectDropLevel(object->mLevels[i], later);
            }
        }
    }
}

void ChannelDropObjects(Channel* channel) {
    DrawList* list;
    void** at;
    Object* object;
    s32 i;

    fn_7F3ABF14();
    list = channel->mLists;
    if (list != NULL) {
        at = list->mItems;
        for (i = 0; i < list->mCount; i++, at++) {
            object = *at;
            ObjectDropAll(object, 0);
            if (object->mShadow != NULL) {
                ObjectDropAll(object->mShadow, 0);
            }
        }
    }
}

void ObjectsDropAll(void) {
    fn_8004C788();
    fn_8004C388();
    gVBlanks = 0;
    ChannelDropObjects(gChannels);
    ChannelObjectsFreed(gChannels);
}

void ObjectSetAlpha(Object* object, s32 alpha) {
    object->mAlpha = alpha;
}

/* k model [b 1: blended] [f 1: flag 4] [r number], for every object with that model */
void ObjectCommand(char* at) {
    Channel* channel = gChannels;
    s32 blend, flag, x148, alpha;
    void** item;
    DrawList* list;
    Object* object;
    s32 i;
    u32 model;

    blend = 0;
    alpha = 0;
    flag = 0;
    x148 = 0;
    if (ScriptFind('k') == NULL) {
        return;
    }
    model = ScriptNextNumber();
    if (ScriptFind('b') != NULL) {
        blend = ScriptNextNumber();
    }
    if (ScriptFind('f') != NULL) {
        flag = ScriptNextNumber();
    }
    if (ScriptFind('r') != NULL) {
        x148 = ScriptNextNumber();
    }
    switch (blend) {
    case 1:
        alpha = 0x48;
        break;
    }
    list = channel->mLists;
    if (list == NULL) {
        return;
    }
    item = list->mItems;
    for (i = 0; i < list->mCount; i++, item++) {
        object = *item;
        if (object->mModel->mResource == model) {
            ObjectSetAlpha(object, alpha);
            if (flag) {
                object->mFlags |= 4;
            }
            if (x148) {
                object->x148_ = x148;
            }
        }
    }
}
