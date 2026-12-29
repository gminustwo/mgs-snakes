#include "Game/ModelMix.h"
#include "Engine/Channel.h"
#include "Engine/Memory.h"
#include "Engine/Resource.h"
#include "Runtime/String.h"

ModelMix* NewModelMix(Body* body, s32 name, s32 otherName, const s32* numbers, s32 flags) {
    ModelMix* mix;
    Model* model;
    Model* other;
    LagFile* file;
    LagFile* otherFile;
    ModelPart** parts;
    s32 i;

    model = ResourceGet(ResourceId(name, 'k'));
    other = ResourceGet(ResourceId(otherName, 'k'));
    file = ResourceGet(ResourceId(name, 'c'));
    otherFile = ResourceGet(ResourceId(otherName, 'c'));
    if (model == NULL || other == NULL) {
        return NULL;
    }
    if (file != NULL && otherFile != NULL) {
        mix = GV_AllocMemory(model->mSkeleton * sizeof(ModelPart) + sizeof(Model) + (s32)(model->mSkeleton * sizeof(LagPart)) +
                             model->mSkeleton * sizeof(s16) + sizeof(ModelMix) + 0x10);
        if (mix == NULL) {
            return NULL;
        }
        mix->mMixed = (Model*)(mix + 1);
        mix->mMixedFile = (LagFile*)((ModelPart*)(mix->mMixed + 1) + model->mSkeleton);
        mix->mNumbers = (s16*)((u8*)mix->mMixedFile->mParts + model->mSkeleton * sizeof(LagPart));
        memcpy(mix->mMixed, model, sizeof(Model));
        memcpy(mix->mMixedFile, file, 0x10);
    } else {
        mix = GV_AllocMemory(model->mSkeleton * sizeof(ModelPart) + sizeof(Model) + model->mSkeleton * sizeof(s16) + sizeof(ModelMix));
        if (mix == NULL) {
            return NULL;
        }
        mix->mMixed = (Model*)(mix + 1);
        mix->mMixedFile = NULL;
        mix->mNumbers = (s16*)((ModelPart*)(mix->mMixed + 1) + model->mSkeleton);
        memcpy(mix->mMixed, model, sizeof(Model));
    }
    parts = GV_AllocMemory(model->mSkeleton * sizeof(ModelPart*));
    if (parts == NULL) {
        GV_FreeMemory(mix);
        return NULL;
    }
    /* the game's mistake: mMixed has mModel's mLevel, so mModel's own parts are overwritten, not a copy */
    for (i = 0; i < model->mSkeleton; i++) {
        if (numbers != NULL) {
            if (numbers[i] >= 0) {
                memcpy(&mix->mMixed->mLevel->mParts[i], &other->mLevel->mParts[numbers[i]], sizeof(ModelPart));
                parts[i] = &other->mLevel->mParts[numbers[i]];
            } else {
                memcpy(&mix->mMixed->mLevel->mParts[i], &model->mLevel->mParts[i], sizeof(ModelPart));
                parts[i] = &model->mLevel->mParts[i];
            }
            mix->mNumbers[i] = numbers[i];
        } else {
            memcpy(&mix->mMixed->mLevel->mParts[i], &model->mLevel->mParts[i], sizeof(ModelPart));
            parts[i] = &model->mLevel->mParts[i];
            mix->mNumbers[i] = -1;
        }
    }
    if (mix->mMixedFile != NULL) {
        for (i = 0; i < model->mSkeleton; i++) {
            if (numbers != NULL) {
                if (numbers[i] >= 0) {
                    memcpy(&mix->mMixedFile->mParts[i], &otherFile->mParts[numbers[i]], sizeof(LagPart));
                } else {
                    memcpy(&mix->mMixedFile->mParts[i], &file->mParts[i], sizeof(LagPart));
                }
            } else {
                memcpy(&mix->mMixedFile->mParts[i], &file->mParts[i], sizeof(LagPart));
            }
        }
    }
    if ((body->mObject = ObjectNewFromParts(model, flags, 0, parts, model->mSkeleton)) == NULL) {
        GV_FreeMemory(mix);
        GV_FreeMemory(parts);
        return NULL;
    }
    ObjectShow(body->mObject);
    body->mFlags = 0;
    mix->mObject = body->mObject;
    mix->mModel = model;
    mix->mOther = other;
    mix->mFile = file;
    mix->mOtherFile = otherFile;
    GV_FreeMemory(parts);
    return mix;
}
