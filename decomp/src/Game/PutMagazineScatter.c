#include "Engine/Message.h"
#include "Game/PutMagazine.h"

/* Magazines (PutMagazine.h) that all lie on the floor already. */

static Vec4 sDustSize = { 5.0f, 5.0f, 5.0f, 0.0f };

void MagazinesScatter(PutMagazines* self) {
    Magazine* magazine;
    Dust* dust;
    Vec4 size;
    Vec4 at;
    s32 i, k, part, n, count;

    self->mCount &= ~kNothingMoves;
    self->mDustNext &= ~kNothingMoves;
    magazine = self->mMagazines;
    for (i = self->mCount; --i >= 0; magazine++) {
        if (!(Random() & 0x1100) && self->mIsMessy == 0) {
            continue;
        }
        MagazineOpen(magazine);
        magazine->mSheet.mRoll = Random() & 0x10 ? 0x400 : -0x400;
        magazine->mSheet.mYaw = Random() & 0xFFF;
        magazine->mSheet.mRollSpeed = magazine->mSheet.mYawSpeed = 0;
        magazine->mOpen = Random() & 0x1000 ? 0.0f : magazine->mSheet.mRoll > 0 ? 175.0f * PI / 180.0f : PI;
        at = magazine->mSheet.mPlace;
        magazine->mSheet.mState = kSheetRests;
        magazine->mSheet.mSpeed.x = magazine->mSheet.mSpeed.z = 0.0f;
        magazine->mSheet.mSpeed.y = -5000.0f;
        if (self->mBoxesNumber == 1) {
            magazine->mSheet.mPlace.x = at.x;
            magazine->mSheet.mPlace.z = at.z + (200.0f * RandomBothWays() + 800.0f);
        } else {
            part = 200.0f * RandomBothWays() + 800.0f;
            magazine->mSheet.mPlace.z = part * self->mWay.z + at.z;
            magazine->mSheet.mPlace.x = part * self->mWay.x + at.x;
        }
        magazine->mSheet.mPlace.y = at.y;
        MatrixTurnZY(&magazine->mObject->mMatrix, &kIdentity, magazine->mSheet.mRoll, magazine->mSheet.mYaw);
        MagazineBox(magazine, &magazine->mObject->mMatrix, &size, &at);
        if (fn_7F32A51C(self->mBoxes, &magazine->mSheet.mPlace, &magazine->mSheet.mSpeed, &lbl_7F48A658, &size) & 1) {
            MatrixMoveBy(&magazine->mObject->mMatrix, &magazine->mSheet.mPlace);
            magazine->mObject->mMatrix.mRow[3].y += magazine->mHeight;
            MagazinePlaceParts(magazine);
            fn_7F33BF50(&magazine->mSheet.mPlace, &magazine->mLighting, 0.6f, self->mMap);
            LightsAt(&magazine->mSheet.mPlace, &magazine->mLighting, &magazine->mObject->mLights);
            TargetSetMatrix(&magazine->mTargets[0], &magazine->mObject->mParts[0].mMatrix, self->mMap);
            TargetSetMatrix(&magazine->mTargets[1], &magazine->mObject->mParts[1].mMatrix, self->mMap);
        }
        for (k = 20; --k >= 0;) {
            dust = &self->mDust[self->mDustNext];
            dust->mSheet.mSpeed.x = 0.0f;
            dust->mSheet.mSpeed.y = -100.0f;
            dust->mSheet.mSpeed.z = 0.0f;
            dust->mSheet.mPlace.x = 400.0f * RandomBothWays() + magazine->mSheet.mPlace.x;
            dust->mSheet.mPlace.y = magazine->mSheet.mPlace.y;
            dust->mSheet.mPlace.z = 400.0f * RandomBothWays() + magazine->mSheet.mPlace.z;
            MatrixTurnZY(&dust->mInstance->mMatrix, &kIdentity, 0x400, Random() & 0xFFF);
            if (fn_7F32A51C(self->mBoxes, &dust->mSheet.mPlace, &dust->mSheet.mSpeed, &lbl_7F48A658, &sDustSize) & 1) {
                fn_7F33C120(&dust->mInstance->mMatrix, 2);
                MatrixMoveBy(&dust->mInstance->mMatrix, &dust->mSheet.mPlace);
                if (++self->mDustNext >= kDust) {
                    self->mDustNext = 0;
                }
            }
        }
        self->mHitCount++;
    }
    self->mCount |= kNothingMoves;
    self->mDustNext |= kNothingMoves;
    count = self->mCount & 0xFF;
    for (n = 0; n < count; n++) {
        if (self->mMagazines[n].mObject != NULL) {
            ObjectMakeBox(self->mMagazines[n].mObject);
            self->mMagazines[n].mObject->x14c_ |= 8;
        }
    }
}

void MagazinesMessages(PutMagazines* self) {
    Message* message;
    s32 count;

    count = MessagesFor(self->mName, &message);
    while (count > 0) {
        switch (message->mWords[0]) {
        case 1:
            MagazinesScatter(self);
            break;
        }
        count--;
        message++;
    }
}
