#include "Engine/Channel.h"
#include "Engine/Script.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/MantisThing.h"
#include "Game/PutMagazine.h"
#include "Game/Situation.h"

/* A magazine (PutMagazine.h) is hit. */

void MagazineMoveTexture(Magazine* magazine, s32 copy) {
    s32 i;
    Model* model = magazine->mObject->mModel;
    ModelPart* modelPart = model->mLevel->mParts;
    ObjectPart* part = magazine->mObject->mParts;
    s32 k;
    Texture* texture;
    s32 v, u;

    for (i = 0; i < (s32)model->mSkeleton; i++) {
        MeshCopyInit(&magazine->mCopies[i + copy], part, kCopyOnce | kCopyTexCoords, model, magazine->mObject);
        texture = modelPart->mMeshes->mTextures[0];
        if (magazine->mOwner->mBoxesNumber == 1) {
            u = -0x2A;
            v = 4096.0f * (texture->mScaleV * magazine->mTitle / 8.97f);
        } else {
            u = -0x14;
            v = 4096.0f * (texture->mScaleV * magazine->mTitle / 9.0f);
        }
        for (k = model->mTexCoordCount; --k >= 0;) {
            ((s16*)part->xdc_[2])[k * 2] += u;
            ((s16*)part->xdc_[2])[k * 2 + 1] += v;
        }
        modelPart++;
        part++;
    }
}

s32 MagazineOpen(Magazine* magazine) {
    Object* object = ObjectNew(magazine->mOpenModel, 0x22, 0);

    if (object == NULL) {
        return Complain("Can't initialize DG_OBJS(Maybe no memory) :: NewPutMagazineObject\n");
    }
    ObjectShow(object);
    ObjectUseTextures(object, magazine->mOwner->mMap);
    PSMTX44Copy(&magazine->mObject->mMatrix, &object->mMatrix);
    MagazineFree(magazine);
    magazine->mObject = object;
    ObjectSetLighting(object, &magazine->mLighting);
    LightsAt(&magazine->mSheet.mPlace, &magazine->mLighting, &magazine->mObject->mLights);
    MagazineMoveTexture(magazine, 1);
    magazine->mWait = 0;
    MagazineMakeTarget(magazine, &magazine->mTargets[0], &magazine->mDamages[0], magazine->mOwner->mMap, 0x4000,
                       &magazine->mOpenModel->mLevel->mParts[0].mMin, &magazine->mOpenModel->mLevel->mParts[0].mMax, &magazine->mSheet.mPlace);
    MagazineMakeTarget(magazine, &magazine->mTargets[1], &magazine->mDamages[1], magazine->mOwner->mMap, 0x4000,
                       &magazine->mOpenModel->mLevel->mParts[1].mMin, &magazine->mOpenModel->mLevel->mParts[1].mMax, &magazine->mSheet.mPlace);
    return 0;
}

void MagazineHit(Magazine* magazine) {
    PutMagazines* owner = magazine->mOwner;

    if (magazine->mWait == 0) {
        magazine->mWait = 5;
        fn_7F228CE4((Control*)magazine);        /* only a place is looked at */
        if (owner->mSpot.mValue & kSpotCalls) {
            NoiseMake(6, &magazine->mSheet.mPlace, owner->mMap);
        }
        SoundPlaySpaced(0x236, &magazine->mSheet.mPlace, 1, 15);
        if (magazine->mSheet.mState == kMagazineNew) {
            magazine->mSheet.mState = kMagazineOpens;
            if (owner->mHitFunc != 0) {
                ScriptCall(owner->mHitFunc, NULL);
            }
        } else if (magazine->mSheet.mState != kMagazineOpens) {
            magazine->mSheet.mSpeed.y = 90.0f;
            magazine->mSheet.mRollSpeed = (Random() & 0xE0) - 0x80;
            magazine->mSheet.mYawSpeed = (Random() & 0xE0) - 0x80;
            if (magazine->mSheet.mRoll < 0) {
                magazine->mOpenSpeed = magazine->mOpen > 0.0f ? PI / 9.0f : -PI / 9.0f;
            }
            magazine->mSheet.mState = kMagazineDust;
        }
        if (owner->mManyFunc != 0 && owner->mHitCount == 11) {
            ScriptCall(owner->mManyFunc, NULL);
        }
        magazine->mOwner->mCount &= ~kNothingMoves;
    }
}
