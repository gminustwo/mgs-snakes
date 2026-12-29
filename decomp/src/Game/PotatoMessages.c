#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/ObjectDraw.h"
#include "Game/Body.h"
#include "Game/BoxGround.h"
#include "Game/BreakPotato.h"
#include "Game/Control.h"
#include "Game/LightsScaled.h"
#include "Sdk/MTX.h"

/* What others tell the box of potatoes, and what it looks like when it was broken long ago. */

static void PotatoFeetAdd(BreakPotato* self, Body* body);

void fn_7F337D5C(BreakPotato* self) {
    Vec4 way;
    s32 i;
    s32 k;
    Potato* potato;
    Object* object = self->mBox.mObject;

    self->mBox.mLife = 0;
    self->mBox.mTurn.x = 0x400;
    self->mBox.mTurn.z = 0;
    self->mBox.mTurn.y = 0;
    self->mBox.mAct = NULL;
    self->mBox.mWait = 0;
    i = object->mPartCount;
    while (--i > 0) {
        self->mBox.mFlaps[i] = gPotatoFlapsBack[i][0];
    }
    PotatoBoxPlace(&self->mBox, self->mMaps);
    PotatoBoxPlaceFlaps(&self->mBox);
    i = object->mPartCount;
    while (--i > 0) {
        ModelPart* part = &object->mModel->mLevel->mParts[i];
        Vec4 size, middle;

        PotatoMiddle(&size, &middle, &part->mMax, &part->mMin);
        self->mParts[i] = fn_7F329FF8(0x8001, &object->mParts[i].mMatrix, NULL, &size, &middle, 0);
    }
    self->mParts[0]->mFlags = 0x8008;
    potato = self->mPotatoes;
    for (k = 0; k < self->mPotatoCount; potato++, k++) {
        if (k < 5 || k > 15) {
            PSVEC4Scale(&object->mMatrix.mRow[1], &potato->mPlace, 300.0f * Random01() + 500.0f);
        } else {
            potato->mPlace = lbl_7F493220;
        }
        PSVEC4Add(&potato->mPlace, &self->mBox.mTarget.mPosition, &potato->mPlace);
        potato->mSpeed = lbl_7F493220;
        potato->mPlace.x += 400.0f * RandomBothWays();
        potato->mPlace.z += 400.0f * RandomBothWays();
        potato->mPieceCount = 0;
        if (k > 5) {
            PotatoSetModel(potato, self->mMaps, self->mPotatoModel, 0x12, PotatoRests);
            way.z = way.x = way.w = 0.0f;
            way.y = -2000.0f;
            if (fn_7F32A51C(self->mWalls, &potato->mPlace, &way, &lbl_7F48A658, &gPotatoSizes[self->mKind]) & 1) {
                if (!(lbl_805814EC & 0x20)) {
                    MatrixTurnXY(&potato->mObject->mMatrix, &kIdentity, 0, Random() & 0xFFF);
                    MatrixMove(&potato->mObject->mMatrix, (Vec*)&potato->mPlace);
                    PotatoTargetInit(&potato->mTarget, &potato->mDamage, self->mMaps, 0, &self->mPotatoModel->mMax, &self->mPotatoModel->mMin,
                                &potato->mPlace, PotatoHit, potato);
                    fn_7F33BF50(&potato->mPlace, &potato->mLighting, 1.0f, self->mMaps);
                    LightsAt(&potato->mPlace, &potato->mLighting, &potato->mObject->mLights);
                }
            } else {
                potato->mAct = NULL;
                potato->mPieceCount = 0;
                TargetInit(&potato->mTarget, 0x2000000, self->mMaps, 3, &lbl_7F493220, &lbl_7F493220);
                potato->mObject->mFlags |= 3 * kObjectNotIn;
            }
        } else {
            PotatoSetModel(potato, self->mMaps, self->mBrokenModel, 0x22, NULL);
            potato->mPieceCount = 0;
            i = self->mBrokenModel->mSkeleton;
            while (--i >= 0) {
                potato->mObject->mParts[i].mFlags |= 3 * kObjectNotIn;
                if (fn_7F33B0D0(&potato->mObject->mParts[i].mMatrix, &potato->mPlace, 0xFFF, 0xFFF, 200.0f, self->mWalls,
                                     &gPotatoPieceSizes[self->mKind]) &&
                    !(lbl_805814EC & 0x20) && potato->mPlace.y > potato->mObject->mParts[i].mMatrix.mRow[3].y) {
                    potato->mObject->mParts[i].mFlags &= ~kObjectNotIn;
                }
            }
            fn_7F33BF50(&potato->mPlace, &potato->mLighting, 1.0f, self->mMaps);
            LightsAt(&potato->mPlace, &potato->mLighting, &potato->mObject->mLights);
        }
    }
    self->mMoving = 1;
    PotatoesPushApart(self, 9216.0f);
}

void fn_7F3383AC(BreakPotato* self) {
    Message* message;
    s32 count;

    for (count = MessagesFor(self->mName, &message); count > 0; count--, message++) {
        s32* words = message->mWords;

        switch (words[0]) {
        case 0:
            if (self->mFootCount < self->mMostFigures) {
                PotatoFeetAdd(self, words[1] != 0 ? (Body*)words[1] : SnakeActorPtr);
            }
            break;
        case 1:
            fn_7F337D5C(self);
            break;
        case 2:
            *(Potato**)words[1] = &self->mPotatoes[words[2]];
            break;
        case 3:
            *(s32**)words[1] = &self->mPotatoCount;
            break;
        case 4:
            *(Vec4**)words[1] = &self->mBox.mPlace;
            break;
        }
    }
}

/* Two that go along with parts of a figure (Snake's when nobody is named). */
static void PotatoFeetAdd(BreakPotato* self, Body* body) {
    Potato* potato = &self->mFeet[self->mFootCount++];

    potato->mObject = NULL;
    potato->mOwner = NULL;
    potato->mPieceCount = 0;
    potato->mFollows = &body->mObject->mParts[16].mMatrix.mRow[3];
    potato->mTarget.mSize.x = 200.0f;
    potato->mAct = PotatoFollows;
    potato = &self->mFeet[self->mFootCount++];
    potato->mObject = NULL;
    potato->mOwner = NULL;
    potato->mPieceCount = 0;
    potato->mFollows = &body->mObject->mParts[20].mMatrix.mRow[3];
    potato->mTarget.mSize.x = 200.0f;
    potato->mAct = PotatoFollows;
}
