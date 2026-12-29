#include "Engine/ObjectDraw.h"
#include "Game/BreakPotato.h"
#include "Game/SoundPlace.h"

/* How the box of potatoes moves: it rocks, tips over and lets the potatoes out, and is pushed around on the ground. */

static s16 (*sFlaps)[2];            /* 80581610  where the flaps are to go */

/* puts "place" so high that the lowest point of the box is at "height" */
static void PotatoBoxPutOn(PotatoBox* box, Vec4* place, f32 height) {
    s16* positions = box->mObject->mModel->mPositions;
    ModelMesh* mesh = box->mObject->mParts[0].mModel->mMeshes;
    s32 i, k, n;

    place->y = positions[mesh->mStrips[0].x0_[0] * 3 + 1];
    for (i = 0; i < box->mObject->mParts[0].mModel->mMeshCount; i++) {
        for (k = 0; k < mesh[i].mStripCount; k++) {
            ModelStrip* strip = &mesh[i].mStrips[k];

            for (n = 0; n < strip->mPointCount; n++) {
                s16* position = &((s16*)box->mObject->mModel->mPositions)[strip->x0_[n] * 3];
                s16 at[4];
                Vec4 point;

                at[0] = position[0];
                at[1] = position[1];
                at[2] = position[2];
                at[3] = 1;
                ShortsToPlace(at, (f32*)&point);
                MatrixApply(&box->mObject->mMatrix, &point, &point);
                if (point.y < place->y) {
                    place->y = point.y;
                }
            }
        }
    }
    place->y = height - place->y;
}

void PotatoBoxPlace(PotatoBox* box, s32 maps) {
    s32 n = 2;
    s32 turn = box->mTurn.z + box->mTurnSpeed.z;

    while (turn / 2 != 0 && --n >= 0) {
        turn /= 2;
    }
    box->mTurn.z += box->mTurnSpeed.z -= turn;
    box->mTurn.y += box->mTurnSpeed.y = box->mTurnSpeed.y * 7 / 8;
    box->mTurn.y = box->mTurn.y > box->mMostYaw ? box->mMostYaw : (box->mTurn.y < box->mLeastYaw ? box->mLeastYaw : box->mTurn.y);
    MatrixTurnXYZ(&box->mObject->mMatrix, &kIdentity, &box->mTurn);
    PotatoBoxPutOn(box, &box->mPlace, box->mGround);
    MatrixMove(&box->mObject->mMatrix, (Vec*)&box->mPlace);
    TargetSetMatrix(&box->mTarget, &box->mObject->mMatrix, maps);
}

void PotatoBoxPlaceFlaps(PotatoBox* box) {
    s32 i;

    sFlaps = box->mTurn.x > 0 ? gPotatoFlapsBack : gPotatoFlapsFront;
    i = box->mObject->mPartCount;
    while (--i > 0) {
        Matrix* matrix = &box->mObject->mParts[i].mMatrix;
        s32 angle = box->mFlaps[i] & 0xFFF;

        if (sFlaps[i][1] == 0) {
            MatrixTurnX(&kIdentity, matrix, kPi * (angle - ((angle >> 11) << 12)) / kHalfTurn);
        } else {
            MatrixTurnZ(&kIdentity, matrix, kPi * (angle - ((angle >> 11) << 12)) / kHalfTurn);
        }
        matrix->mRow[3].x = box->mObject->mModel->mLevel->mParts[i].x20_.x;
        matrix->mRow[3].y = box->mObject->mModel->mLevel->mParts[i].x20_.y;
        matrix->mRow[3].z = box->mObject->mModel->mLevel->mParts[i].x20_.z;
        PSMTX44Concat(matrix, &box->mObject->mMatrix, matrix);
    }
    box->mObject->mParts[i].mMatrix = box->mObject->mMatrix;
}

void PotatoBoxLies(BreakPotato* self) {
    PotatoBox* box = &self->mBox;
    Potato* potato;
    s32 isMoving = 0;
    s32 i, n, turn;

    turn = box->mTurn.x + box->mTurnSpeed.x - (box->mTurn.x > 0 ? 0x400 : -0x400);
    n = 2;
    while (turn / 2 != 0 && --n >= 0) {
        turn /= 2;
    }
    box->mTurn.x += box->mTurnSpeed.x -= turn;
    n = 2;
    turn = box->mTurn.z + box->mTurnSpeed.z;
    while (turn / 2 != 0 && --n >= 0) {
        turn /= 2;
    }
    box->mTurn.z += box->mTurnSpeed.z -= turn;
    box->mTurnSpeed.y = 0;
    sFlaps = box->mTurn.x > 0 ? gPotatoFlapsBack : gPotatoFlapsFront;
    i = box->mObject->mPartCount;
    while (--i > 0) {
        s32 step = (box->mFlaps[i] - sFlaps[i][0]) / 8;

        if (step != 0) {
            box->mFlaps[i] += box->mFlapSpeeds[i] -= (box->mFlapSpeeds[i] + box->mFlaps[i] - sFlaps[i][0]) / 8;
        } else {
            box->mFlaps[i] = sFlaps[i][0];
        }
        isMoving |= step;
    }
    PotatoBoxPlace(box, self->mMaps);
    PotatoBoxPlaceFlaps(box);
    if (!isMoving && box->mTurnSpeed.x == 0 && box->mTurnSpeed.z == 0) {
        box->mAct = NULL;
        box->mWait = 0;
    }
    if (box->mWait != 0) {
        box->mWait--;
    }
    i = self->mPotatoCount;
    potato = self->mPotatoes;
    while (--i >= 0) {
        if (potato->mAct == PotatoRests) {
            potato->mAct = PotatoFalls;
        }
        potato++;
    }
    self->mMoving = 1;
}

/* it has fallen, and only its flaps move */
static void PotatoBoxOpens(BreakPotato* self) {
    PotatoBox* box = &self->mBox;
    s32 isMoving = 0;
    s32 i;

    sFlaps = box->mTurn.x > 0 ? gPotatoFlapsBack : gPotatoFlapsFront;
    i = box->mObject->mPartCount;
    while (--i > 0) {
        s32 step = (box->mFlaps[i] - sFlaps[i][0]) / 8;

        if (step != 0) {
            box->mFlaps[i] += box->mFlapSpeeds[i] -= (box->mFlapSpeeds[i] + box->mFlaps[i] - sFlaps[i][0]) / 8;
        } else {
            box->mFlaps[i] = sFlaps[i][0];
        }
        isMoving |= step;
    }
    PotatoBoxPlaceFlaps(box);
    if (!isMoving) {
        box->mAct = NULL;
        box->mWait = 0;
    }
}

void PotatoBoxFalls(BreakPotato* self) {
    PotatoBox* box = &self->mBox;
    Potato* potato;
    s32 i;

    if (box->mTurn.x / 0x400 != 0) {
        box->mTurn.x /= 0x400;
        box->mTurn.x *= 0x400;
    } else {
        box->mTurn.x += box->mTurnSpeed.x += box->mTurnSpeed.x / 8;
    }
    sFlaps = box->mTurn.x > 0 ? gPotatoFlapsBack : gPotatoFlapsFront;
    i = box->mObject->mPartCount;
    while (--i > 0) {
        if (i == 2 || i == 3 || box->mTurn.x / 800 != 0) {
            if (box->mFlaps[i] / sFlaps[i][0] == 0) {
                box->mFlaps[i] += box->mFlapSpeeds[i] -= (box->mFlapSpeeds[i] + box->mFlaps[i] - sFlaps[i][0]) / 32;
            } else {
                box->mFlaps[i] = sFlaps[i][0];
            }
        }
    }
    PotatoBoxPlace(box, self->mMaps);
    PotatoBoxPlaceFlaps(box);
    if (box->mTurn.x / 800 != 0 && box->mLife != 0) {
        SoundPlayAt(0x899, &box->mPlace, 1);
        i = self->mPotatoCount;
        potato = self->mPotatoes;
        while (--i >= 0) {
            PSVEC4Scale(&box->mObject->mMatrix.mRow[1], &potato->mSpeed, 30.0f * Random01() + 120.0f);
            MatrixApply(&box->mObject->mMatrix, &potato->mPlace, &potato->mPlace);
            PSVEC4Add(&potato->mPlace, &box->mPlace, &potato->mPlace);
            fn_7F32A51C(self->mWalls, &potato->mPlace, &potato->mSpeed, &gPotatoBounce, &gPotatoSizes[self->mKind]);
            potato->mObject->mFlags &= ~(3 * kObjectNotIn);
            PotatoTargetInit(&potato->mTarget, &potato->mDamage, self->mMaps, 0, &self->mPotatoModel->mMax, &self->mPotatoModel->mMin,
                             &potato->mPlace, PotatoHit, potato);
            potato++;
        }
        self->mMoving = 1;
        box->mLife = 0;
    }
    if ((box->mTurn.x == 0x400 || box->mTurn.x == -0x400) && box->mTurn.z == 0) {
        box->mAct = PotatoBoxOpens;
    }
    i = self->mPotatoCount;
    potato = self->mPotatoes;
    while (--i >= 0) {
        if (potato->mAct == PotatoRests) {
            potato->mAct = PotatoFalls;
        }
        potato++;
    }
    self->mMoving = 1;
}

void PotatoBoxRocks(BreakPotato* self) {
    PotatoBox* box = &self->mBox;
    s32 n = 2;
    s32 turn = self->mBox.mTurn.x + box->mTurnSpeed.x;

    while (turn / 2 != 0 && --n >= 0) {
        turn /= 2;
    }
    box->mTurn.x += box->mTurnSpeed.x -= turn;
    PotatoBoxPlace(box, self->mMaps);
    PotatoBoxPlaceFlaps(box);
    if (box->mTurn.x == 0 && box->mTurn.z == 0) {
        self->mBox.mAct = NULL;
        box->mWait = 0;
    }
    if (box->mWait != 0) {
        box->mWait--;
    }
}
