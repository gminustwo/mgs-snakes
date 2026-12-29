#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Game/BoxGround.h"
#include "Game/FallFragile.h"
#include "Game/FallingFloor.h"
#include "Game/FortSideDust.h"
#include "Game/PadVibration.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Wading.h"
#include "Sdk/MTX.h"

/* A piece of a floor that falls: how it moves. */

static void FloorHingeAt(FallingFloor* self, const Vec4* hinge);
static void FloorLift(FallingFloor* self, f32 part);
static void FloorLand(FallingFloor* self);
static void TurnToFlat(s16* turn, s16* spin, s32 isHalfFlat);
static void FloorLandStart(FallingFloor* self);
static void FloorFall(FallingFloor* self);
static void FloorFallStart(FallingFloor* self);
static void FloorHang(FallingFloor* self);
static s32 Halve(s32 times, s32 value);
static void FloorHangStart(FallingFloor* self);
static void FloorSink(FallingFloor* self);
static void FloorSinkStart(FallingFloor* self);
static void FloorReset(FallingFloor* self);

void FloorPlace(FallingFloor* self) {
    Matrix* matrix = &self->mObject->mMatrix;

    PSMTX44Copy(&kIdentity, matrix);
    *(Vec*)&matrix->mRow[3] = *(Vec*)&self->mHinge;
    MatrixTurnZ(matrix, matrix, 3.1415927f * self->mTurn.z / 32768.0f);
    MatrixTurnX(matrix, matrix, 3.1415927f * self->mTurn.x / 32768.0f);
    MatrixTurnY(matrix, matrix, 3.1415927f * self->mTurn.y / 32768.0f);
    PSVEC4Add(&matrix->mRow[3], &self->mPlace, &matrix->mRow[3]);
    matrix->mRow[3].w = 1.0f;
}

/* It turns about another point from now on. */
static void FloorHingeAt(FallingFloor* self, const Vec4* hinge) {
    Vec4 way;

    PSVEC4Subtract(&self->mHinge, hinge, &way);
    way.w = 0.0f;
    MatrixApply(&self->mObject->mMatrix, &way, &way);
    PSVEC4Add(&self->mPlace, &way, &self->mPlace);
    *(Vec*)&self->mHinge = *(Vec*)hinge;
}

/* It has turned: up by a part of half its height, so that it doesn't go into the ground. */
static void FloorLift(FallingFloor* self, f32 part) {
    Vec4 size;

    fn_7F33B3AC(self->mObject, &self->mObject->mMatrix, &size);
    self->mObject->mMatrix.mRow[3].y += size.y * (part < 0.0f ? 0.0f : part > 1.0f ? 1.0f : part);
}

void FloorMove(FallingFloor* self) {
    switch (self->mState) {
    case kFloorRests:
        break;
    case kFloorReset:
        FloorReset(self);
        break;
    case kFloorSinkStart:
        FloorSinkStart(self);
    case kFloorSinks:
        FloorSink(self);
        break;
    case kFloorHangStart:
        FloorHangStart(self);
    case kFloorHangs:
        FloorHang(self);
        break;
    case kFloorFallStart:
        FloorFallStart(self);
    case kFloorFalls:
        FloorFall(self);
        break;
    case kFloorLandStart:
        FloorLandStart(self);
    case kFloorLands:
        FloorLand(self);
        break;
    }
}

static void FloorLand(FallingFloor* self) {
    TurnToFlat(&self->mTurn.x, &self->mSpin.x, 1);
    TurnToFlat(&self->mTurn.z, &self->mSpin.z, 0);
    self->mTurn.y += (self->mSpin.y = self->mSpin.y * 15 / 16);
    if (self->mSpin.x == 0 && self->mSpin.y == 0 && self->mSpin.z == 0) {
        self->mState = kFloorRests;
    }
    FloorPlace(self);
    FloorLift(self, 1.0f);
}

/* An angle goes faster and faster to 0, or, with isHalfFlat, to half a turn. */
static void TurnToFlat(s16* turn, s16* spin, s32 isHalfFlat) {
    s32 step;
    s16 next;

    if (isHalfFlat) {
        step = 182;
        if (*turn < 0) {
            step = -182;
        }
        *spin += step;
    } else {
        step = 182;
        if (*turn > 0) {
            step = -182;
        }
        *spin += step;
    }
    next = *turn + *spin;
    if ((next < 0 && *turn >= 0) || (next >= 0 && *turn < 0)) {
        next = isHalfFlat ? 0x8000 : 0;
        *spin = 0;
    }
    *turn = next;
}

static void FloorLandStart(FallingFloor* self) {
    self->mSpin.x = self->mSpin.z = 0;
    self->mState = kFloorLands;
    NoiseMake(9, &self->mPlace, self->mMap);
}

static void FloorFall(FallingFloor* self) {
    self->mTurn.x += self->mSpin.x;
    self->mTurn.y += self->mSpin.y;
    self->mTurn.z += self->mSpin.z;
    if (self->mPlace.y + self->mFall < lbl_80556DEC && self->mPlace.y >= lbl_80556DEC) {
        WaterSplashLarge(&self->mPlace);
    }
    self->mFall -= 4.0f;
    if (self->mFall > 300.0f) {     /* never: the game's mistake, it means -300 */
        self->mFall = 300.0f;
    }
    self->mPlace.y += self->mFall;
    if (self->mPlace.y < self->mGround) {
        if (self->mGround > lbl_80556DEC) {
            SoundPlayAt(0x50B, &self->mPlace, 1);
        }
        self->mPlace.y = self->mGround;
        self->mState = kFloorLandStart;
    }
    FloorPlace(self);
    FloorLift(self, 1.0f - (self->mPlace.y - self->mGround) / self->mHeight);
}

static void FloorFallStart(FallingFloor* self) {
    if (self->mCount == 0) {
        self->mSpin.x = (Random() & 0x3FF) - 0x200;
        self->mSpin.y = (Random() & 0x1FF) - 0x100;
        self->mSpin.z = (Random() & 0x3FF) - 0x200;
    }
    self->mHeight = self->mPlace.y - self->mGround;
    self->mState = kFloorFalls;
    SoundPlayAt(0x57F, &self->mPlace, 1);
    FloorHingeAt(self, &lbl_7F493220);
}

static void FloorHang(FallingFloor* self) {
    s16 old = self->mSpin.x;

    self->mTurn.x += (self->mSpin.x -= Halve(6, self->mSpin.x + self->mTurn.x - self->mEndTurn.x));
    self->mTurn.y += (self->mSpin.y -= Halve(6, self->mSpin.y + self->mTurn.y - self->mEndTurn.y));
    self->mTurn.z += (self->mSpin.z -= Halve(6, self->mSpin.z + self->mTurn.z - self->mEndTurn.z));
    if (self->mSpin.x * old <= 0 && ++self->mCount > 3) {
        self->mState = kFloorFallStart;
    }
    FloorPlace(self);
}

/* Halves a value so many times, but not down to 0. */
static s32 Halve(s32 times, s32 value) {
    while (value / 2 != 0 && --times >= 0) {
        value /= 2;
    }
    return value;
}

/* by the edge or corner it hangs by: the turns; 0: as it is */
static s16 sHangTurns[8][3] = {
    { -0x2000, 0, 0x38E3 }, { -0x2000, 0, -0x38E3 }, { 0x2000, 0, 0x38E3 }, { 0x2000, 0, -0x38E3 },
    { 0, 0, 0x4000 }, { -0x4000, 0, 0 }, { 0x4000, 0, 0 }, { 0, 0, -0x4000 }
};

static void FloorHangStart(FallingFloor* self) {
    Vec4 hinge;

    self->mState = kFloorHangs;
    self->mSpin.x = 0;
    self->mSpin.y = 0;
    self->mSpin.z = 0;
    if (sHangTurns[self->mCount][0] != 0) {
        self->mEndTurn.x = sHangTurns[self->mCount][0];
    }
    if (sHangTurns[self->mCount][2] != 0) {
        self->mEndTurn.z = sHangTurns[self->mCount][2];
    }
    if (sHangTurns[self->mCount][1] != 0) {
        self->mEndTurn.y = sHangTurns[self->mCount][1];
    }
    hinge.x = self->mCount & 1 ? self->mObject->mModel->mMax.x : self->mObject->mModel->mMin.x;
    hinge.y = 0.0f;
    hinge.z = self->mCount & 2 ? self->mObject->mModel->mMax.z : self->mObject->mModel->mMin.z;
    if (self->mCount & 4) {
        if (((self->mCount >> 1) ^ self->mCount) & 1) {
            hinge.x = 0.0f;
        } else {
            hinge.z = 0.0f;
        }
    }
    SoundPlayAt(0x509, &self->mPlace, 1);
    FloorHingeAt(self, &hinge);
    self->mCount = 0;
}

static void FloorSink(FallingFloor* self) {
    if (--self->mCount <= 0) {
        self->mState = kFloorHangStart;
        self->mCount = self->mWay;
    } else if ((self->mCount & 0xF) == 0) {
        Vec4 at;
        f32 middleX, middleY, middleZ, halfX, halfZ;

        gCurrentMap = self->mMap;
        halfX = (self->mObject->mModel->mMax.x - self->mObject->mModel->mMin.x) * 0.5f;
        halfZ = (self->mObject->mModel->mMax.z - self->mObject->mModel->mMin.z) * 0.5f;
        middleX = (self->mObject->mModel->mMax.x + self->mObject->mModel->mMin.x) * 0.5f;
        middleY = (self->mObject->mModel->mMax.y + self->mObject->mModel->mMin.y) * 0.5f;
        middleZ = (self->mObject->mModel->mMax.z + self->mObject->mModel->mMin.z) * 0.5f;
        at.x = middleX + halfX;
        at.y = middleY;
        at.z = halfZ * RandomBothWays() + middleZ;
        at.w = 1.0f;
        MatrixApply(&self->mObject->mMatrix, &at, &at);
        NewFallFragile(&at, 4, 120, 0, 100.0f);
        NewFortSideDust(&at, 4, 5, 4.0f);
        at.x = middleX - halfX;
        at.y = middleY;
        at.z = halfZ * RandomBothWays() + middleZ;
        at.w = 1.0f;
        MatrixApply(&self->mObject->mMatrix, &at, &at);
        NewFallFragile(&at, 4, 120, 0, 100.0f);
        NewFortSideDust(&at, 4, 5, 4.0f);
        SoundPlayAt(0x507, &self->mPlace, 1);
    }
    self->mTurn.x += (self->mSpin.x -= Halve(6, self->mSpin.x + self->mTurn.x - self->mEndTurn.x));
    self->mTurn.z += (self->mSpin.z -= Halve(6, self->mSpin.z + self->mTurn.z - self->mEndTurn.z));
    FloorPlace(self);
}

static void FloorSinkStart(FallingFloor* self) {
    self->mState = kFloorSinks;
    self->mPlace.y = self->mStart.y - 50.0f;
    self->mSpin.x = (1 - (Random() & 2)) * 50;
    self->mSpin.z = (1 - (Random() & 2)) * 100;
    NewPadVibrationTimed(0xD6B746, 0);
    SoundPlayAt(0x506, &self->mPlace, 1);
}

static void FloorReset(FallingFloor* self) {
    self->mState = kFloorRests;
    self->mPlace = self->mStart;
    self->mTurn.x = self->mEndTurn.x;
    self->mTurn.y = self->mEndTurn.y;
    self->mTurn.z = self->mEndTurn.z;
    FloorPlace(self);
}
