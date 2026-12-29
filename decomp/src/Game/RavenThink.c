#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/Pad.h"
#include "Engine/System.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/Ocelot.h"
#include "Game/Raven.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Sound/Voice.h"

/* What Vulcan Raven does: he walks from point to point of his grid, turns there with his heavy gun in several steps, and stands and shoots when
 * he sees Snake. */

static void RavenNothing(Raven* self) {
}

/* From his gun to Snake, or to where he takes him to be; in steps of 16. */
static s32 RavenDistance(Raven* self, s32 toSnake) {
    Vec4* gun = &self->mBody.mObject->mParts[6].mMatrix.mRow[3];
    f32 x = gun->x;
    f32 y = gun->y;
    f32 z = gun->z;
    Vec4 to, at;
    s32 dx, dy, dz;

    if (toSnake) {
        to = lbl_80580A90;
    } else {
        to = self->mAim;
    }
    at = to;
    dx = (x - at.x) / 16.0f;
    dy = (y - at.y) / 16.0f;
    dz = (z - at.z) / 16.0f;
    return (s32)SqrtAbs(dx * dx + dy * dy + dz * dz) * 16;
}

static void AnglesFromTo(Vec4* from, Vec4* to, Angles* angles) {
    s16 way[4];
    s16 y;

    way[0] = to->x - from->x;
#ifndef __MWERKS__
    way[0] = (s32)(to->x - from->x);        /* beyond 32 m the game goes on with the lower half; clang only when told */
#endif
    way[1] = (s32)(to->y - from->y);
    way[2] = (s32)(to->z - from->z);
    angles->y = YawOf(way[0], way[2]) & 0xFFF;
    y = way[1];
    way[1] = 0;
    angles->x = YawOf(ShortsLength(way), y) & 0xFFF;
    angles->x -= 0x400;
    angles->z = 0;
}

static void RavenForgetTurns(Raven* self, s32 count) {
    Angles none = {0, 0, 0, 0};
    Angles* turn = self->mTurns;
    s32 i;

    self->mLookTime = 0;
    self->mAims = 0;
    for (i = 0; i < count; i++) {
        *turn++ = none;
    }
}

static s32 YawBetween(Vec4* from, s32 yaw, Vec4* to) {
    s32 way = fn_7F17427C(from, to);

    return AngleBetween(yaw, way);
}

static void RavenChooseAim(Raven* self) {
    if (gNikitaState[0] == 1 && YawBetween(&self->mControl.mPosition, self->mControl.mTurn.y, &gNikitaPlace) < 0x400) {
        self->mAim = gNikitaPlace;
        return;
    }
    self->mSeesNikita = 0;
    if ((gMissilesFly & 1) && YawBetween(&self->mControl.mPosition, self->mControl.mTurn.y, &gStingerPlace) < 0x400) {
        self->mAim = gStingerPlace;
        return;
    }
    self->mSeesMissile = 0;
    self->mAim = lbl_80580A90;
}

static void RavenFindPoint(Raven* self) {
    s16 halfZ = (self->mGrid[0][1].z - self->mGrid[0][0].z) / 2;
    s16 halfX = (self->mGrid[1][0].x - self->mGrid[0][0].x) / 2;
    s16 x, z;

    for (x = 0; x < kRavenGrid; x++) {
        if (self->mControl.mPosition.x < self->mGrid[x][0].x + halfX) {
            break;
        }
    }
    for (z = 0; z < kRavenGrid; z++) {
        if (self->mControl.mPosition.z < self->mGrid[0][z].z + halfZ) {
            break;
        }
    }
    self->mNear.x = x;
    self->mNear.z = z;
}

/* turns his head to one side and the other */
static void RavenLookAround(Raven* self) {
    if (self->mLookTime < 48) {
        self->mTurns[12].y += 8;
    } else if (self->mLookTime < 144) {
        self->mTurns[12].y -= 8;
    } else if (self->mLookTime < 192) {
        self->mTurns[12].y += 8;
    }
    self->mLookTime++;
    if (self->mLookTime >= 192) {
        self->mLookTime = 0;
    }
}

/* Which turn (kRavenTurns2, 3) leads from one way to another across it. */
static s32 TurnFromWay(s32 way, s32 next) {
    if (way <= 1) {
        way = 1 - way;
    }
    return ((1 - way % 2 * 2) * (1 - next % 2 * 2) + 1) / 2 + 2;
}

static void RavenHitWarning(Raven* self) {
    s32 isOut = gSnakeStatus & 0x400;

    if (!isOut) {
        if (self->mHitTime > 0) {
            self->mHitTime--;
        } else {
            self->mHitTime = 1;
            fn_7F23ADAC(&gSnakePosition, 1, 500, 1, 0, 0, 9, 11);
        }
    }
}

static void RavenHitSnake(Raven* self) {
    Angles angles;
    Matrix matrix;

    AnglesFromTo(&self->mControl.mPosition, &lbl_80580A90, &angles);
    TransformMake(&lbl_80580A90, &angles);
    TransformGet(&matrix);
    fn_7F27727C(&matrix, 8, 1, 30, 10, 30000, 100, 4);
    RavenHitWarning(self);
}

/* The turn towards Snake at the next point, -1: none. */
static s32 RavenTurnToSnake(Raven* self) {
    s16 x, z;
    s32 nextX, nextZ;
    Vec4 aim;

    if (self->mIsAlert != 1 && RandomUnsigned(4) > 0) {
        return -1;
    }
    if (self->mPhase == kRavenCircles || self->mPhase == kRavenRounds) {
        x = self->mAt.x;
        z = self->mAt.z;
    } else {
        x = self->mTo.x;
        z = self->mTo.z;
    }
    nextX = self->mGrid[x][z].x;
    nextZ = self->mGrid[x][z].z;
    aim = self->mAim;
    switch (self->mWay) {
    case kRavenLessX:
    case kRavenMoreX:
        if (lbl_80558E34[0] && (z == 0 || z == 1) && x == 1 || lbl_80558E34[3] && (z == 2 || z == 3) && x == 2) {
            return -1;
        }
        if (nextZ < aim.z && nextZ < 9000) {
            return TurnFromWay(self->mWay, kRavenMoreZ);
        }
        if (nextZ > aim.z && nextZ > -6000) {
            return TurnFromWay(self->mWay, kRavenLessZ);
        }
        break;
    case kRavenLessZ:
    case kRavenMoreZ:
        if (lbl_80558E34[1] && (x == 2 || x == 3) && z == 1 || lbl_80558E34[2] && (x == 0 || x == 1) && z == 2) {
            return -1;
        }
        if (nextX < aim.x && nextX < 9000) {
            return TurnFromWay(self->mWay, kRavenMoreX);
        }
        if (nextX > aim.x && nextX > -9000) {
            return TurnFromWay(self->mWay, kRavenLessX);
        }
        break;
    }
    return -1;
}

/* 1: he sees something to shoot at. Close to Snake he hits him at once. */
static s32 RavenSeesSnake(Raven* self, s32 aims) {
    Vec4 eye;
    Vec4 muzzle;
    Vec4 way;
    Angles angles;
    s32 yaw, apart, distance, seesSnake;

    eye.x = self->mBody.mObject->mParts[6].mMatrix.mRow[3].x;
    eye.y = self->mBody.mObject->mParts[6].mMatrix.mRow[3].y;
    eye.z = self->mBody.mObject->mParts[6].mMatrix.mRow[3].z;
    AnglesFromTo(&eye, &self->mAim, &angles);
    yaw = fn_7F173D6C(&self->mBody.mObject->mParts[12].mMatrix);
    apart = AngleBetween(angles.y, yaw);
    VecSubtract(&self->mAim, &eye, &way);
    self->mPitch = VecPitch(&way);
    if (aims) {
        muzzle.x = -800.0f;
        muzzle.y = 0.0f;
        muzzle.z = 0.0f;
        TransformMake(&eye, &angles);
        TransformPoints(&muzzle, &eye, 1);
    }
    seesSnake = 0;
    distance = 0;
    if (gNikitaState[0] == 1 || (gMissilesFly & 1)) {
        if (!fn_7F10B744(self->mControl.mMap, &eye, &self->mAim, 12, 32, 0)) {
            if (!fn_7F10B744(self->mControl.mMap, &eye, &lbl_80580A90, 12, 32, 0)) {
                distance = RavenDistance(self, 1);
                if (self->mDistance > distance) {
                    seesSnake = 1;
                    self->mAim = lbl_80580A90;
                }
            }
            if (self->mIsAlert && (gMissilesFly & 1)) {
                self->mSeesMissile = 1;
                return 1;
            }
        } else if (!fn_7F10B744(self->mControl.mMap, &eye, &lbl_80580A90, 12, 32, 0)) {
            distance = RavenDistance(self, 1);
            seesSnake = 1;
            self->mAim = lbl_80580A90;
        } else {
            self->x13d4_ = 0;
            return 0;
        }
    } else if (!fn_7F10B744(self->mControl.mMap, &eye, &lbl_80580A90, 12, 32, 0)) {
        distance = RavenDistance(self, 1);
        seesSnake = 1;
    } else {
        self->x13d4_ = 0;
        return 0;
    }
    if (!seesSnake) {
        if (apart > 0x200) {
            return self->mDistance < 3500;
        }
        self->mAimAngles = angles;
        if (gNikitaState[0] == 1 && self->x1708_ < 0) {
            self->mSeesNikita = 1;
        } else if (gMissilesFly & 1) {
            self->mSeesMissile = 1;
        } else {
            self->mIsAlert = 0;
        }
        return 1;
    }
    if (distance < 3000) {
        if (apart < 0x164) {
            s32 isSafe = gSnakeStatus & 0x200;

            if (!isSafe) {
                if (self->mSoundTime == 0) {
                    RavenSay(0, 127, 0x6DB);
                    self->mSoundTime = 30;
                }
                RavenHitSnake(self);
            }
        }
        return 1;
    }
    if (apart > 0x200) {
        if (self->mDistance < 4000 || self->mHurtTime > 0) {
            return 1;
        }
        return 0;
    }
    self->mAimAngles = angles;
    self->mIsAlert = 0;
    return 1;
}

static void RavenLightUp(Raven* self) {
    Control* control = &self->mControl;
    Vec4 lights[2];

    lights[0].x = RandomUnsigned(0x200);
    lights[0].y = RandomUnsigned(0x200) + 0x100;
    lights[0].z = 500.0f;
    lights[1].x = RandomUnsigned(0x100);
    lights[1].y = RandomUnsigned(0x100);
    lights[1].z = 200.0f;
    TransformMake(&control->mPosition, &control->mRotation);
    TransformPoints(lights, lights, 2);
    LightAddWhite(&lights[0], 500.0f, 1000.0f);
    LightAddWhite(&lights[0], 500.0f, 500.0f);          /* the second light isn't used: a mistake of the game's */
}

static Vec4 sMuzzle = {14.0f, -2000.0f, -110.0f, 0.0f};
static Angles sMuzzleAngles = {0, 0, 0, 0};

/* A shot every fifth frame. */
static void RavenShoot(Raven* self) {
    s32 spread;

    if (self->mNikitaAimed == 0 && self->mSeesNikita == 1) {
        self->mNikitaAimed = 1;
        if (self->mPhase != kRavenRounds) {
            self->mNikitaTime = RandomUnsigned(2) + 3;
        } else {
            self->mNikitaTime = RandomUnsigned(0x20) + 3;
        }
    }
    if (self->mNikitaAimed == 1) {
        self->mNikitaTime--;
        if (self->mNikitaTime == 0) {
            lbl_8057F96C = 1;
            self->x1708_ = 3;
            self->mSeesNikita = 0;
            self->mNikitaAimed = 0;
        }
    }
    if (self->mMissileAimed == 0 && self->mSeesMissile == 1) {
        self->mMissileAimed = 1;
        self->mMissileTime = RandomUnsigned(2) + 12;
    }
    if (self->mMissileAimed == 1) {
        self->mMissileTime--;
        if (self->mMissileTime == 0) {
            lbl_8057FB78 = 1;
            self->mSeesMissile = 0;
            self->mMissileAimed = 0;
        }
    }
    if (self->mTime % 5 == 0) {
        if (self->x1534_++ > 1) {
            self->x1534_ = 0;
            if (self->mIsAiming) {
                s32 time = self->mTime % 100;

                if (time == 0) {
                    switch (RandomUnsigned(4)) {
                    case 0:
                        SoundPlayAt(0x702, &self->mSoundPlace, 1);
                        break;
                    case 1:
                        SoundPlayAt(0x706, &self->mSoundPlace, 1);
                        break;
                    case 2:
                    case 3:
                        SoundPlayAt(0x704, &self->mSoundPlace, 1);
                        break;
                    }
                } else if (time == 50) {
                    if (RandomUnsigned(2) == 0) {
                        SoundPlayAt(0x703, &self->mSoundPlace, 1);
                    }
                }
            }
        }
        switch (gState->mDifficulty) {
        case 10:
        case 20:
        default:
            spread = 10;
            break;
        case 30:
            spread = 15;
            break;
        case 40:
            spread = 20;
            break;
        case 50:
            spread = 25;
            break;
        }
        if (self->mGun == kRavenGunStops) {
            RavenSetGun(self, kRavenGunBegins);
        } else {
            Matrix matrix;
            Vec4 at;
            Angles angles;

            if (gState->mDifficulty == 50) {
                self->mTurns[2].y += RandomSigned(0x20);
            }
            TransformSet(&self->mBody.mObject->mParts[6].mMatrix);
            TransformMove(&sMuzzle);
            angles = sMuzzleAngles;
            TransformTurn(&angles);
            TransformGet(&matrix);
            fn_7F27727C(&matrix, 13, 1, 30, spread, 30000, 1000, 4);
            at = lbl_7F493220;
            fn_7F266570(&matrix, &at, 1.0f);
            RavenLightUp(self);
        }
    }
}

/* Has he come to his next point? Keeps him on the line to it. */
static void RavenArrive(Raven* self) {
    if (self->mTurn != kRavenGoesOn) {
        return;
    }
    switch (self->mWay) {
    case kRavenLessX:
        RavenFindPoint(self);
        self->mControl.mPosition.z = self->mGrid[self->mNear.x][self->mNear.z].z;
        if (self->mPlace.x < self->mGoal.x) {
            self->mTurn = kRavenArrived;
        }
        break;
    case kRavenMoreX:
        RavenFindPoint(self);
        self->mControl.mPosition.z = self->mGrid[self->mNear.x][self->mNear.z].z;
        if (self->mPlace.x > self->mGoal.x) {
            self->mTurn = kRavenArrived;
        }
        break;
    case kRavenLessZ:
        RavenFindPoint(self);
        self->mControl.mPosition.x = self->mGrid[self->mNear.x][self->mNear.z].x;
        if (self->mPlace.z < self->mGoal.z) {
            self->mTurn = kRavenArrived;
        }
        break;
    case kRavenMoreZ:
        RavenFindPoint(self);
        self->mControl.mPosition.x = self->mGrid[self->mNear.x][self->mNear.z].x;
        if (self->mPlace.z > self->mGoal.z) {
            self->mTurn = kRavenArrived;
        }
        break;
    }
}

static s32 RandomTurn(void) {
    s32 turn = 1;

    turn += RandomUnsigned(0x1000) % 3;
    return turn;
}

static s32 RavenTurnPatrol(Raven* self) {
    s32 turn = kRavenGoesOn;

    self->x1480_ = 0;
    self->mHeardTurn = RavenTurnToSnake(self);
    if (self->mHeardTurn != -1) {
        return self->mHeardTurn;
    }
    switch (self->mWay) {
    case kRavenLessX:
        if (self->mAt.x == 1) {
            turn = kRavenTurnsBack;
            self->x1480_ = 1;
        } else if (lbl_80558E34[2] && self->mAt.x == 2 && self->mAt.z == 2) {
            turn = RandomTurn();
        }
        break;
    case kRavenMoreX:
        if (self->mAt.x == 2) {
            turn = kRavenTurnsBack;
            self->x1480_ = 1;
        } else if (lbl_80558E34[1] && self->mAt.x == 1 && self->mAt.z == 1) {
            turn = RandomTurn();
        }
        break;
    case kRavenLessZ:
        if (self->mAt.z == 1) {
            turn = kRavenTurnsBack;
            self->x1480_ = 1;
        } else if (lbl_80558E34[0] && self->mAt.x == 1 && self->mAt.z == 2) {
            turn = RandomTurn();
        }
        break;
    case kRavenMoreZ:
        if (self->mAt.z == 2) {
            turn = kRavenTurnsBack;
            self->x1480_ = 1;
        } else if (lbl_80558E34[3] && self->mAt.x == 2 && self->mAt.z == 1) {
            turn = RandomTurn();
        }
        break;
    }
    return turn;
}

/* The way to the corner 0, 0, where his rounds begin. */
static s32 RavenTurnToCorner(Raven* self) {
    self->x1480_ = 1;
    if (self->mAt.z == 0) {
        if (self->mAt.x == 0 && self->mTo.x == 0) {
            if (self->mTo.z == 1) {
                self->mMargin = 0;
                self->mPhaseBefore = self->mPhase;
                if (lbl_80558E34[0] && lbl_80558E34[2]) {
                    self->mPhase = kRavenRounds;
                } else {
                    self->mPhase = kRavenCircles;
                }
                self->mTime = 0;
                self->x12b0_ = 0;
            }
            if (self->mWay == kRavenLessX || self->mWay == kRavenMoreX) {
                return TurnFromWay(self->mWay, kRavenMoreZ);
            }
            if (self->mWay == kRavenLessZ) {
                return kRavenTurnsBack;
            }
            self->x1480_ = 0;
            return kRavenGoesOn;
        }
        if (self->mWay == kRavenLessZ || self->mWay == kRavenMoreZ) {
            return TurnFromWay(self->mWay, kRavenLessX);
        }
        if (self->mWay == kRavenMoreX) {
            return kRavenTurnsBack;
        }
        if (self->mAt.x == 1) {
            return kRavenTurns3;
        }
        self->x1480_ = 0;
        return kRavenGoesOn;
    }
    if (self->mWay == kRavenLessX || self->mWay == kRavenMoreX) {
        if (lbl_80558E34[3] && (self->mAt.x == 1 && self->mAt.z == 3 && self->mWay == kRavenMoreX ||
                                self->mAt.x == 3 && self->mAt.z == 3 && self->mWay == kRavenLessX)) {
            return kRavenGoesOn;
        }
        if (lbl_80558E34[0]) {
            if (self->mAt.x == 1 && self->mAt.z == 2) {
                return TurnFromWay(self->mWay, kRavenLessX);
            }
            if (self->mAt.x == 0 && self->mAt.z == 1 && self->mWay == kRavenMoreX ||
                self->mAt.x == 2 && self->mAt.z == 1 && self->mWay == kRavenLessX) {
                return kRavenGoesOn;
            }
        }
        return TurnFromWay(self->mWay, kRavenLessZ);
    }
    if (self->mWay == kRavenMoreZ) {
        return kRavenTurnsBack;
    }
    if (self->mAt.z == 1) {
        return self->mAt.x == 0 ? kRavenTurnsBack : kRavenTurns3;
    }
    if (lbl_80558E34[0] && self->mAt.x == 1 && self->mAt.z == 2) {
        return TurnFromWay(self->mWay, kRavenLessX);
    }
    self->x1480_ = 0;
    return kRavenGoesOn;
}

static s32 RavenTurnCircle(Raven* self) {
    s32 turn = kRavenGoesOn;

    self->x1480_ = 0;
    self->x12b0_++;
    switch (self->mWay) {
    case kRavenLessX:
        if (self->mAt.x == 1 && lbl_80558E34[0] && lbl_80558E34[2]) {
            turn = kRavenTurns3;
            self->mPhase = kRavenRounds;
            self->mTime = 0;
            self->x12b0_ = 0;
        }
        break;
    case kRavenMoreX:
        if (self->mAt.x == 2) {
            turn = kRavenTurnsBack;
        }
        break;
    case kRavenLessZ:
        if (self->mAt.z == 1) {
            turn = kRavenTurns2;
        }
        break;
    case kRavenMoreZ:
        if (self->mAt.z == 2) {
            turn = kRavenTurnsBack;
        }
        break;
    }
    return turn;
}

static s32 RavenTurnRound(Raven* self) {
    s16 x, z;
    s32 turn;

    RavenFindPoint(self);
    if (self->mRoute[self->mRouteStep].x == self->mNear.x && self->mRoute[self->mRouteStep].z == self->mNear.z) {
        self->mRouteStep++;
        if (self->mRouteStep >= kRavenRoute) {
            self->mRouteStep = 0;
        }
    }
    turn = kRavenGoesOn;
    x = self->mRoute[self->mRouteStep].x - self->mNear.x;
    z = self->mRoute[self->mRouteStep].z - self->mNear.z;
    if (x > 0) {
        if (self->mWay == kRavenLessZ || self->mWay == kRavenMoreZ) {
            turn = TurnFromWay(self->mWay, kRavenMoreX);
        } else if (self->mWay == kRavenLessX) {
            turn = kRavenTurnsBack;
        }
    } else if (x < 0) {
        if (self->mWay == kRavenLessZ || self->mWay == kRavenMoreZ) {
            turn = TurnFromWay(self->mWay, kRavenLessX);
        } else if (self->mWay == kRavenMoreX) {
            turn = kRavenTurnsBack;
        }
    } else if (z > 0) {
        if (self->mWay == kRavenLessX || self->mWay == kRavenMoreX) {
            turn = TurnFromWay(self->mWay, kRavenMoreZ);
        } else if (self->mWay == kRavenLessZ) {
            turn = kRavenTurnsBack;
        }
    } else if (z < 0) {
        if (self->mWay == kRavenLessX || self->mWay == kRavenMoreX) {
            turn = TurnFromWay(self->mWay, kRavenLessZ);
        } else if (self->mWay == kRavenMoreZ) {
            turn = kRavenTurnsBack;
        }
    }
    if (turn != kRavenGoesOn) {
        RavenForgetTurns(self, kRavenBones);
    }
    return turn;
}

static s32 RavenNextTurn(Raven* self) {
    s32 turn = kRavenGoesOn;

    switch (self->mPhase) {
    case kRavenPatrols:
        turn = RavenTurnPatrol(self);
        break;
    case kRavenToCorner:
        turn = RavenTurnToCorner(self);
        break;
    case kRavenCircles:
        turn = RavenTurnCircle(self);
        break;
    case kRavenRounds:
        turn = RavenTurnRound(self);
        break;
    }
    return turn;
}

/* mTo becomes the point behind mTo on mNextWay; at the grid's edge he goes somewhere else. */
static void RavenNextPoint(Raven* self) {
    self->mAt.x = self->mTo.x;
    self->mAt.z = self->mTo.z;
    switch (self->mPhase) {
    case kRavenPatrols:
    case kRavenRounds:
        switch (self->mNextWay) {
        case kRavenLessX:
            self->mTo.x--;
            if (self->mTo.x < 0) {
                self->mTo.x = 1;
            }
            break;
        case kRavenMoreX:
            self->mTo.x++;
            if (self->mTo.x > 3) {
                self->mTo.x = 2;
            }
            break;
        case kRavenLessZ:
            self->mTo.z--;
            if (self->mTo.z < 0) {
                self->mTo.z = 1;
            }
            break;
        case kRavenMoreZ:
            self->mTo.z++;
            if (self->mTo.z > 3) {
                self->mTo.z = 2;
            }
            break;
        }
        break;
    case kRavenToCorner:
        switch (self->mNextWay) {
        case kRavenLessX:
            self->mTo.x--;
            if (self->mTo.x < 0) {
                self->mTo.x = 0;
                self->mTo.z--;
                if (self->mTo.z < 0) {
                    self->mTo.z = 1;
                }
            }
            break;
        case kRavenMoreX:
            self->mTo.x++;
            if (self->mTo.x > 3) {
                self->mTo.x = 3;
                self->mTo.z--;
                if (self->mTo.z < 0) {
                    self->mTo.x = 2;
                    self->mTo.z = 0;
                }
            }
            break;
        case kRavenLessZ:
            self->mTo.z--;
            if (self->mTo.z < 0) {
                self->mTo.x--;
                self->mTo.z = 0;
                if (self->mTo.x < 0) {
                    self->mTo.x = 0;
                    self->mTo.z = 1;
                }
            }
            break;
        case kRavenMoreZ:
            self->mTo.z++;
            if (self->mTo.z > 3) {
                self->mTo.x--;
                self->mTo.z = 3;
                if (self->mTo.x < 0) {
                    self->mTo.x = 0;
                    self->mTo.z = 2;
                }
            }
            break;
        }
        break;
    case kRavenCircles:
        switch (self->mNextWay) {
        case kRavenLessX:
            self->mTo.x--;
            if (self->mTo.x < 0) {
                self->mNextWay = kRavenMoreZ;
                self->mTo.x = 0;
                self->mTo.z = 1;
            }
            break;
        case kRavenMoreX:
            self->mTo.x++;
            if (self->mTo.x > 3) {
                self->mTo.x = 2;
            }
            break;
        case kRavenLessZ:
            self->mTo.z--;
            if (self->mTo.z < 0) {
                self->mNextWay = kRavenMoreX;
                self->mTo.x = 1;
                self->mTo.z = 0;
            }
            break;
        case kRavenMoreZ:
            self->mTo.z++;
            if (self->mTo.z > 3) {
                self->mTo.z = 2;
            }
            break;
        }
        break;
    }
}

/* From mAt and mTo: which way it is, and where he has arrived. */
static void RavenNextWay(Raven* self) {
    s32 x, z;

    if (self->mPhase == kRavenCircles) {
        self->mMargin = 0;
    } else if (self->mPhase == kRavenRounds || self->mPhase == kRavenToCorner && self->mPhaseBefore != kRavenPatrols) {
        self->mMargin = 500;
    } else if (self->mPhase == kRavenPatrols && self->mPhaseBefore == kRavenCircles ||
               self->mPhase == kRavenToCorner && self->mPhaseBefore == kRavenPatrols) {
        self->mMargin = 0;
    } else {
        self->mMargin = 2800;
    }
    x = self->mTo.x - self->mAt.x;
    z = self->mTo.z - self->mAt.z;
    if (x < 0) {
        self->mWay = kRavenLessX;
        self->mGoal.x = self->mGrid[self->mTo.x][self->mTo.z].x + self->mMargin;
    } else if (x > 0) {
        self->mWay = kRavenMoreX;
        self->mGoal.x = self->mGrid[self->mTo.x][self->mTo.z].x - self->mMargin;
    } else if (z < 0) {
        self->mWay = kRavenLessZ;
        self->mGoal.z = self->mGrid[self->mTo.x][self->mTo.z].z + self->mMargin;
    } else if (z > 0) {
        self->mWay = kRavenMoreZ;
        self->mGoal.z = self->mGrid[self->mTo.x][self->mTo.z].z - self->mMargin;
    }
}

/* A turn to the side: at once, or in an arc of 95 frames to the line he goes on along. */
static void RavenTurnSide(Raven* self) {
    s32 side = self->mSide;

    if (self->mPhase == kRavenToCorner && self->mPhaseBefore != kRavenPatrols || self->mPhase == kRavenCircles ||
        self->mPhase == kRavenRounds || self->mMargin == 0 || self->mPhaseBefore == kRavenCircles ||
        self->mPhaseBefore == kRavenRounds) {
        if (self->mPhaseBefore == kRavenCircles || self->mPhaseBefore == kRavenRounds) {
            self->mPhaseBefore = self->mPhase;
        }
        switch (self->mWay) {
        case kRavenLessX:
            if (side > 0) {
                self->mNextWay = kRavenLessZ;
            } else {
                self->mNextWay = kRavenMoreZ;
            }
            break;
        case kRavenMoreX:
            if (side > 0) {
                self->mNextWay = kRavenMoreZ;
            } else {
                self->mNextWay = kRavenLessZ;
            }
            break;
        case kRavenLessZ:
            if (side > 0) {
                self->mNextWay = kRavenMoreX;
            } else {
                self->mNextWay = kRavenLessX;
            }
            break;
        case kRavenMoreZ:
            if (side > 0) {
                self->mNextWay = kRavenLessX;
            } else {
                self->mNextWay = kRavenMoreX;
            }
            break;
        }
        self->mControl.mTurn.y = self->mYaws[self->mNextWay];
        RavenNextPoint(self);
        RavenNextWay(self);
        self->mTurn = kRavenGoesOn;
        self->mTurnTime = 0;
        return;
    }
    self->mTurnTime--;
    if (self->mTurnTime >= 8) {
        self->mControl.mTurn.y -= side * 5;
    } else if (self->mTurnTime >= 0) {
        switch (self->mWay) {
        case kRavenLessX:
            if (side > 0) {
                self->mNextWay = kRavenLessZ;
            } else {
                self->mNextWay = kRavenMoreZ;
            }
            self->mControl.mPosition.x = (self->mControl.mPosition.x + self->mGrid[self->mTo.x][self->mTo.z].x) / 2.0f;
            break;
        case kRavenMoreX:
            if (side > 0) {
                self->mNextWay = kRavenMoreZ;
            } else {
                self->mNextWay = kRavenLessZ;
            }
            self->mControl.mPosition.x = (self->mControl.mPosition.x + self->mGrid[self->mTo.x][self->mTo.z].x) / 2.0f;
            break;
        case kRavenLessZ:
            if (side > 0) {
                self->mNextWay = kRavenMoreX;
            } else {
                self->mNextWay = kRavenLessX;
            }
            self->mControl.mPosition.z = (self->mControl.mPosition.z + self->mGrid[self->mTo.x][self->mTo.z].z) / 2.0f;
            break;
        case kRavenMoreZ:
            if (side > 0) {
                self->mNextWay = kRavenLessX;
            } else {
                self->mNextWay = kRavenMoreX;
            }
            self->mControl.mPosition.z = (self->mControl.mPosition.z + self->mGrid[self->mTo.x][self->mTo.z].z) / 2.0f;
            break;
        }
        self->mControl.mTurn.y = self->mYaws[self->mNextWay];
    } else {
        RavenNextPoint(self);
        RavenNextWay(self);
        self->mTurn = kRavenGoesOn;
        self->mTurnTime = 0;
    }
}

/* The same back to where he comes from: a swing to one side, then the other way round, 72 frames. */
static void RavenTurnBack(Raven* self) {
    if (self->mPhase == kRavenToCorner && self->mPhaseBefore != kRavenPatrols || self->mPhase == kRavenCircles ||
        self->mPhase == kRavenRounds || self->mMargin == 0 || self->mPhaseBefore == kRavenCircles ||
        self->mPhaseBefore == kRavenRounds) {
        if (self->mPhaseBefore == kRavenCircles || self->mPhaseBefore == kRavenRounds) {
            self->mPhaseBefore = self->mPhase;
        }
        switch (self->mWay) {
        case kRavenLessX:
            self->mControl.mTurn.y = self->mYaws[kRavenMoreX];
            self->mNextWay = kRavenMoreX;
            break;
        case kRavenMoreX:
            self->mControl.mTurn.y = self->mYaws[kRavenLessX];
            self->mNextWay = kRavenLessX;
            break;
        case kRavenLessZ:
            self->mControl.mTurn.y = self->mYaws[kRavenMoreZ];
            self->mNextWay = kRavenMoreZ;
            break;
        case kRavenMoreZ:
            self->mControl.mTurn.y = self->mYaws[kRavenLessZ];
            self->mNextWay = kRavenLessZ;
            break;
        }
        self->mControl.mRotation.y = self->mControl.mTurn.y;
        RavenNextPoint(self);
        RavenNextWay(self);
        self->mTurn = kRavenGoesOn;
        self->mTurnTime = 0;
        return;
    }
    self->mTurnTime--;
    if (self->mTurnTime >= 40) {
        self->mControl.mTurn.y += 8;
    } else if (self->mTurnTime >= 8) {
        self->mControl.mTurn.y -= 32;
    } else if (self->mTurnTime >= 0) {
        switch (self->mWay) {
        case kRavenLessX:
            self->mControl.mPosition.z = (self->mControl.mPosition.z + self->mGrid[self->mAt.x][self->mAt.z].z) / 2.0f;
            self->mControl.mTurn.y = self->mYaws[kRavenMoreX];
            self->mNextWay = kRavenMoreX;
            break;
        case kRavenMoreX:
            self->mControl.mPosition.z = (self->mControl.mPosition.z + self->mGrid[self->mAt.x][self->mAt.z].z) / 2.0f;
            self->mControl.mTurn.y = self->mYaws[kRavenLessX];
            self->mNextWay = kRavenLessX;
            break;
        case kRavenLessZ:
            self->mControl.mPosition.x = (self->mControl.mPosition.x + self->mGrid[self->mAt.x][self->mAt.z].x) / 2.0f;
            self->mControl.mTurn.y = self->mYaws[kRavenMoreZ];
            self->mNextWay = kRavenMoreZ;
            break;
        case kRavenMoreZ:
            self->mControl.mPosition.x = (self->mControl.mPosition.x + self->mGrid[self->mAt.x][self->mAt.z].x) / 2.0f;
            self->mControl.mTurn.y = self->mYaws[kRavenLessZ];
            self->mNextWay = kRavenLessZ;
            break;
        }
    } else {
        RavenNextPoint(self);
        RavenNextWay(self);
        self->mTurn = kRavenGoesOn;
        self->mTurnTime = 0;
    }
}

static s32 sLiftArm = -0x20;
static s32 sLiftArm2 = -0x20;
static s32 sLiftHead = -0x40;
static s32 sLiftLegs = -0x200;

/* Stands still and turns towards what he shoots at. */
static void RavenAim(Raven* self) {
    s32 z, x, length, height, pitch, yaw;
    Vec4 way;

    self->mControl.mPosition.x = self->mStoodAt.x;
    self->mControl.mPosition.z = self->mStoodAt.z;
    z = self->mAim.z - self->mPlace.z;
    x = self->mAim.x - self->mPlace.x;
    yaw = (YawOf(x, z) + RandomSigned(0x40)) & 0xFFF;
    length = SqrtAbs(z * z + x * x);
    height = self->mAim.y - self->mPlace.y;
    VecSubtract(&lbl_80580A90, &self->mControl.mPosition, &way);
    pitch = YawOf(length, height) + RandomSigned(8);
    pitch = (pitch - 0x3F0) & 0xFFF;
    self->mControl.mTurn.y = yaw;
    self->mControl.mTurn.x = 0;
    if (self != NULL) {
        self->mAims = 1;
        return;
    }
    /* how it was before RavenTurnBones: never reached */
    self->mTurns[6].x = pitch - 0x20;
    self->mTurns[12].x = pitch - 0x20;
    self->mTurns[8].x = pitch - 0x40;
    self->mTurns[10].x = -0x200;
    self->mTurns[2].y = YawOf(way.x, way.z) - self->mControl.mRotation.y;
    self->mTurns[6].x = pitch + sLiftArm;
    self->mTurns[12].x = pitch + sLiftArm2;
    self->mTurns[8].x = pitch + sLiftHead;
    self->mTurns[10].x = sLiftLegs;
}

static void RavenDrop(Raven* self, s32 which, s32 r5) {
}

static void RavenBeginAim(Raven* self) {
    if (self->mAge >= 30 && RavenSeesSnake(self, 1) && (self->mFarTime >= 30 || self->mDistance <= 8000)) {
        self->mStoodAt = self->mControl.mPosition;
        self->mStateTime = 0;
        self->mStoodYaw = self->mControl.mTurn.y;
        self->mWalkState = self->mState;
        self->mWalkAction = self->mAction;
        if (self->x12dc_ > 150) {
            self->x12dc_ = 0;
            self->mFarTime = 0;
            RavenSay(0, 63, 0x53);
            fn_7F219808(&self->mBody.mObject->mParts[12].mMatrix, 0);
            if (self->x153c_++ > 1) {
                self->x153c_ = 0;
                switch (self->mPhase) {
                case kRavenToCorner:
                    SoundPlayAt(0x6FF, &self->mSoundPlace, 1);
                    break;
                case kRavenCircles:
                    SoundPlayAt(0x700, &self->mSoundPlace, 1);
                    break;
                case kRavenRounds:
                    SoundPlayAt(0x708, &self->mSoundPlace, 1);
                    break;
                }
            }
        }
        self->mState = kRavenAims;
        self->mAction = 12;
    }
}

static void RavenPlay(Raven* self, s32 motion, s32 frames) {
    self->mMotion = motion;
    fn_7F042C94(&self->mBody, 0, motion, 0, -1, frames);
}

/* the motion once, then another step */
static void RavenPlayThen(Raven* self, s32 motion, s32 action) {
    if (self->mMotion != motion) {
        self->mStepTime = 0;
        RavenPlay(self, motion, 40);
    } else if (self->mBody.mMotion->mLayers->mFlags & 4) {
        self->mAction = action;
    }
}

static void RavenPlayNow(Raven* self, s32 motion) {
    RavenPlay(self, motion, 40);
}

/* The steps of what he does: 0 to 3 standing, 4 to 6 and 8, 9 walking, 12 to 14 aiming, 17 to 26 turning, 27 to 30 hurt. */
static void RavenAct(Raven* self) {
    s32 time;

    switch (self->mAction) {
    case 0:
        RavenSetGun(self, kRavenGunStops);
        if (self->mLife <= 0) {
            self->mAction = 0;
        } else {
            self->mAction = 1;
        }
        /* fall through */
    case 1:
        RavenPlayNow(self, 0);
        break;
    case 2:
        RavenSetGun(self, kRavenGunStops);
        self->mAction = 3;
        self->mActionTime = RandomUnsigned(0x80) + 0x40;
        /* fall through */
    case 3:
        RavenPlayNow(self, 0);
        if (self->mActionTime-- <= 0) {
            self->mAction = 4;
        }
        break;
    case 4:
        if (gState->mDifficulty == 50 && gFrames % 256 < 240) {
            RavenShoot(self);
        } else {
            RavenSetGun(self, kRavenGunStops);
        }
        self->mAction = 5;
        RavenPlayThen(self, 1, 4);
        time = self->mStepTime % 22;
        if (time == 0) {
            SoundPlayAt(0x6FE, &self->mSoundPlace, 1);
        } else if (time == 24) {
            SoundPlayAt(0x6FE, &self->mSoundPlace, 1);
        }
        self->mStepTime++;
        break;
    case 5:
        RavenPlayThen(self, 1, 4);
        break;
    case 6:
        RavenPlayThen(self, 1, 0);
        break;
    case 8:
        RavenSetGun(self, kRavenGunStops);
        self->mAction = 9;
        RavenPlayThen(self, 2, 8);
        time = self->mStepTime % 30;
        if (time == 0) {
            SoundPlayAt(0x6FE, &self->mSoundPlace, 1);
        } else if (time == 31) {
            SoundPlayAt(0x6FE, &self->mSoundPlace, 1);
        }
        self->mStepTime++;
        break;
    case 9:
        RavenPlayThen(self, 2, 8);
        break;
    case 12:
        self->mTurnStep = 1;
        self->mActionTime = 8;
        self->mAction = 13;
        /* fall through */
    case 13:
        RavenPlayNow(self, 3);
        if (self->mActionTime-- <= 0) {
            self->mAction = 14;
            self->mTurnStep = 2;
        }
        break;
    case 14:
        RavenShoot(self);
        RavenPlayThen(self, 4, 14);
        break;
    case 17:
        self->mTurnStep = 1;
        self->mActionTime = 8;
        self->mAction = 18;
        /* fall through */
    case 18:
        RavenPlayNow(self, 3);
        if (self->mActionTime-- <= 0) {
            self->mAction = 19;
            self->mTurnStep = 2;
        }
        break;
    case 19:
        RavenShoot(self);
        RavenPlayThen(self, 5, 20);
        break;
    case 20:
        self->mActionTime = 8;
        self->mTurnStep = 3;
        RavenShoot(self);
        self->mAction = 21;
        break;
    case 21:
        RavenShoot(self);
        RavenPlayNow(self, 2);
        if (self->mActionTime-- <= 0) {
            RavenSetGun(self, kRavenGunStops);
            self->mTurnStep = 0;
            self->mControl.mTurn.y = self->mYaws[self->mWay];
        }
        break;
    case 22:
        self->mTurnStep = 1;
        self->mActionTime = 8;
        self->mAction = 23;
        /* fall through */
    case 23:
        RavenPlayNow(self, 3);
        if (self->mActionTime-- <= 0) {
            self->mAction = 24;
            self->mTurnStep = 2;
        }
        break;
    case 24:
        RavenShoot(self);
        RavenPlayThen(self, 6, 25);
        break;
    case 25:
        self->mActionTime = 8;
        self->mTurnStep = 3;
        RavenShoot(self);
        self->mAction = 26;
        break;
    case 26:
        RavenShoot(self);
        RavenPlayNow(self, 2);
        if (self->mActionTime-- <= 0) {
            RavenSetGun(self, kRavenGunStops);
            self->mTurnStep = 0;
            self->mControl.mTurn.y = self->mYaws[self->mWay];
        }
        break;
    case 27:
        RavenSetGun(self, kRavenGunStops);
        RavenPlayThen(self, 7, 28);
        self->mActionTime = 8;
        self->mTurnStep = 1;
        break;
    case 28:
        RavenPlayNow(self, 2);
        if (self->mActionTime-- <= 0) {
            self->mTurnStep = 0;
        }
        break;
    case 29:
        RavenSetGun(self, kRavenGunStops);
        RavenPlayThen(self, 8, 30);
        self->mActionTime = 8;
        self->mTurnStep = 1;
        break;
    case 30:
        RavenPlayNow(self, 2);
        if (self->mActionTime-- <= 0) {
            self->mTurnStep = 0;
        }
        break;
    }
}

static void RavenWalk(Raven* self) {
    if (self->mAge < 300) {
        self->mAge++;
    }
    if (self->x1708_ > -10) {
        self->x1708_--;
    }
    if (self->mTurnStep == 0) {
        switch (self->mPhase) {
        case kRavenToCorner:
            if (self->mPhaseBefore == kRavenPatrols) {
                self->mAction = 8;
            } else {
                self->mAction = 4;
            }
            break;
        case kRavenCircles:
            self->mAction = 4;
            break;
        case kRavenRounds:
            self->mAction = 4;
            RavenShoot(self);
            break;
        default:
            self->mAction = 8;
            break;
        }
    }
    if (self->mAction != 17) {
        RavenArrive(self);
    }
    if (self->mTurn == kRavenArrived) {
        if (self->mPhase == kRavenToCorner && self->mPhaseBefore == kRavenPatrols) {
            self->mPhaseBefore = self->mPhase;
        }
        if (self->mPhase == kRavenPatrols) {
            switch (gState->mDifficulty) {
            case 10:
            case 20:
            default:
                if (self->mLife <= self->mMaxLife / 2 + 1) {
                    self->mTime = 0;
                    self->mPhaseBefore = self->mPhase;
                    self->mPhase = kRavenToCorner;
                }
                break;
            case 30:
                if (self->mLife <= self->mMaxLife * 4 / 5 + 1) {
                    self->mTime = 0;
                    self->mPhaseBefore = self->mPhase;
                    self->mPhase = kRavenToCorner;
                }
                break;
            case 40:
                if (self->mLife <= self->mMaxLife * 5 / 6 + 1) {
                    self->mTime = 0;
                    self->mPhaseBefore = self->mPhase;
                    self->mPhase = kRavenToCorner;
                }
                break;
            case 50:
                self->mTime = 0;
                self->mPhaseBefore = self->mPhase;
                self->mPhase = kRavenRounds;
                break;
            }
        }
        self->mTurn = RavenNextTurn(self);
        if (self->mTurn == kRavenGoesOn) {
            RavenNextPoint(self);
            RavenNextWay(self);
        }
        if (self->mTurn == kRavenTurnsBack) {
            self->mTurnTime = 72;
        } else {
            self->mTurnTime = 95;
        }
        self->x13d4_ = 1;
    }
    if (self->mTurnStep == 0 || self->mPhase == kRavenRounds) {
        switch (self->mTurn) {
        case kRavenTurnsBack:
            RavenTurnBack(self);
            break;
        case kRavenTurns2:
            self->mSide = 1;
            RavenTurnSide(self);
            break;
        case kRavenTurns3:
            self->mSide = -1;
            RavenTurnSide(self);
            break;
        }
    }
    if (self->x13d4_ && self->mSees == 1) {
        self->x13d4_ = 2;
    }
    if (self->mPhase == kRavenRounds) {
        self->x13d4_ = 0;
    }
    if (gGameStatus & 0x20) {
        RavenSay(0, 63, 0x706);
    }
    switch (self->x13d4_) {
    case 1:
        if (self->mPhase == kRavenCircles && self->x12b0_ >= 1) {
            switch (self->mWay) {
            case kRavenLessX:
            case kRavenMoreX:
                if (lbl_80558E34[0] >= 2 && self->mAt.x == 1 && self->mAt.z == 0) {
                    self->x1480_ = 1;
                } else {
                    self->mControl.mTurn.y = self->mYaws[kRavenMoreZ];
                }
                break;
            case kRavenLessZ:
            case kRavenMoreZ:
                if (lbl_80558E34[2] >= 2 && self->mAt.x == 0 && self->mAt.z == 2) {
                    self->x1480_ = 1;
                } else {
                    self->mControl.mTurn.y = self->mYaws[kRavenMoreX];
                }
                break;
            }
            self->mControl.mPosition.z = self->mGrid[self->mAt.x][self->mAt.z].z;
            self->mControl.mPosition.x = self->mGrid[self->mAt.x][self->mAt.z].x;
        }
        if (self->x1480_ == 0) {
            if (self->x1540_++ > 2) {
                self->x1540_ = 0;
                if (RandomUnsigned(2)) {
                    SoundPlayAt(0x705, &self->mSoundPlace, 1);
                } else {
                    SoundPlayAt(0x701, &self->mSoundPlace, 1);
                }
            }
            self->mAction = 17;
        }
        self->x13d4_ = 0;
        break;
    case 2:
        RavenBeginAim(self);
        break;
    default:
        if (self->mSees == 1) {
            RavenBeginAim(self);
        }
        break;
    }
}

/* He stands and shoots until Snake is gone for some time. */
static void RavenAimFrame(Raven* self) {
    s32 turned, yaw, other;

    if (self->mSees == 1) {
        self->mSeeColor = 2;
        RavenAim(self);
    } else if (self->mStateTime == 0) {
        self->mStateTime = RandomUnsigned(4) + 26;
    }
    if (self->mStateTime > 0) {
        self->mStateTime--;
        self->mControl.mTurn.y += RandomSigned(8);
        if (self->mSees == 1) {
            self->mStateTime = 0;
        }
    }
    if (self->mFarTime > 120) {
        if (self->mPhase == kRavenCircles || self->mPhase == kRavenRounds) {
            yaw = (self->mControl.mTurn.y & 0xFFF) + 0x1000;
            other = (self->mYaws[self->mNextWay] & 0xFFF) + 0x1000;
        } else {
            yaw = (self->mControl.mTurn.y & 0xFFF) + 0x1000;
            other = (self->mStoodYaw & 0xFFF) + 0x1000;
        }
        turned = yaw - other < 0 ? -(yaw - other) : yaw - other;
        if (turned < 0x100 || self->mFarTime > 600) {
            self->mFarTime = 0;
            self->x12dc_ = 0;
            self->mStateTime = 1;
        }
    }
    if (self->mStateTime == 1) {
        self->mSeeColor = 1;
        RavenForgetTurns(self, kRavenBones);
        self->mState = self->mWalkState;
        self->mAction = self->mWalkAction;
        self->x13d4_ = 0;
        self->mTurnStep = 0;
        if (self->mPhase == kRavenCircles || self->mPhase == kRavenRounds) {
            self->mControl.mTurn.y = self->mYaws[self->mNextWay];
            if (self->mPhase == kRavenCircles) {
                self->mPhaseBefore = self->mPhase;
            }
        } else {
            self->mControl.mTurn.y = self->mStoodYaw;
        }
        self->mTime = 0;
    }
}

static void RavenCry(Raven* self);

static void RavenHurtFrame(Raven* self) {
    if (self->mStateTime == 0) {
        self->mStoodAt = self->mControl.mPosition;
        self->mStateTime = 35;
        RavenCry(self);
        if (RandomUnsigned(2) == 0) {
            self->mAction = 27;
        } else {
            self->mAction = 29;
        }
    }
    if (self->mStateTime > 0) {
        self->mStateTime--;
        if (self->mStateTime > 15 && self->mStateTime % 2 == 0) {
            RavenDrop(self, RandomUnsigned(8), 2);
        }
        if (self->mStateTime == 1) {
            self->mState = self->mHurtState;
            self->mAction = self->mHurtAction;
            RavenForgetTurns(self, kRavenBones);
            self->mTurnStep = 0;
            self->mTime = 0;
            self->x13d4_ = 0;
            if (self->mPhase == kRavenCircles || self->mPhase == kRavenRounds) {
                self->mControl.mTurn.y = self->mYaws[self->mNextWay];
                if (self->mPhase == kRavenCircles) {
                    self->mPhaseBefore = self->mPhase;
                }
            }
        }
    }
}

static s32 sAimsWithChest = 1;
static s32 sAimsUp = 1;
static s32 sTiltStep = 20;
static s32 sTilt;

/* Turns his bones so that the gun points at Snake. */
static void RavenTurnBones(Raven* self) {
    s32 aims = self->mAims != 0;
    s32 pitch = 0;

    if (aims) {
        Vec4 target = lbl_80580A90;
        Vec4 at, way;
        s16 between[4], from[4], to[4];

        self->mAims = 0;
        if (sAimsWithChest) {
            PlaceToShorts(&self->mControl.mPosition.x, from);
            PlaceToShorts(&target.x, to);
            ShortsSubtract(to, from, between);
            self->mAimPitch = -YawOf(between[1], SqrtAbs(between[0] * between[0] + between[2] * between[2]));
            {
                Vec4 gun, muzzle;
                Vec4 offset = {14.0f, 0.0f, -110.0f, 0.0f};

                gun.x = self->mBody.mObject->mParts[6].mMatrix.mRow[3].x;
                gun.y = self->mBody.mObject->mParts[6].mMatrix.mRow[3].y;
                gun.z = self->mBody.mObject->mParts[6].mMatrix.mRow[3].z;
                at = gun;
                MatrixApply(&self->mBody.mObject->mParts[6].mMatrix, &offset, &muzzle);
                PSVEC4Add(&at, &muzzle, &at);
                VecSubtract(&target, &at, &way);
                self->mAimTurn = 4096.0f * Atan2F(way.x, way.z) / 3.1415927f / 2.0f;
                self->mAimTurn -= self->mAimYaw;
                self->mAimTurn -= self->mControl.mRotation.y;
            }
        }
    }
    self->mTurns[2].y = EaseAngleBy4(self->mTurns[2].y, self->mAimYaw);
    if (sAimsUp) {
        pitch = EaseAngleBy4(self->mTurns[4].x, self->mAimPitch);
        self->mTurns[4].x = pitch;
    } else {
        if (gPads[0].mPressed & kPadR1) {
            sTilt += sTiltStep;
            sTilt = sTilt > 0xFFF ? 0 : sTilt;
        }
        self->mTurns[4].x = sTilt;
    }
    self->mTurns[5].y = EaseAngleBy4(self->mTurns[5].y, self->mAimTurn);
    self->mTurns[8].x = pitch;
    self->mTurns[9].x = pitch;
    if (aims) {
        BodyTurnBone(&self->mBody, &self->mTurns[2], 2);
        BodyTurnBone(&self->mBody, &self->mTurns[4], 4);
        BodyTurnBone(&self->mBody, &self->mTurns[5], 6);
        BodyTurnBone(&self->mBody, &self->mTurns[8], 8);
        BodyTurnBone(&self->mBody, &self->mTurns[9], 9);
    }
}

static void RavenDecide(Raven* self) {
    self->mSawBefore = self->mSees;
    self->mSees = RavenSeesSnake(self, 0);
    switch (self->mState) {
    case kRavenWalks:
        self->mIsAiming = 0;
        RavenWalk(self);
        RavenLookAround(self);
        break;
    case kRavenAims:
        self->mIsAiming = 1;
        RavenAimFrame(self);
        break;
    case kRavenHurt:
        self->mIsAiming = 0;
        RavenHurtFrame(self);
        break;
    }
    RavenTurnBones(self);
    RavenAct(self);
}

void RavenThink(Raven* self) {
    s16 x, z;

    if (fn_7F0688B8() - self->mSpokeAt > self->mSpeakAfter) {
        self->mSpeakAfter = RandomUnsigned(0x40) + 120;
        self->mSpokeAt = fn_7F0688B8();
        if ((self->mPhase == kRavenRounds || self->mPhase == kRavenCircles) && self->mHurtTime == -1) {
            SoundPlayAt(0x707, &self->mSoundPlace, 1);
        }
    }
    lbl_8057F96C = 0;
    lbl_8057FB78 = 0;
    self->x12dc_++;
    self->mDistance = RavenDistance(self, 0);
    self->mPlace = self->mControl.mPosition;
    self->mRotation = self->mControl.mRotation;
    RavenChooseAim(self);
    if (gNikitaState[0] == 1 && (gPads[2].mButtons & kPadTriangle)) {
        x = (s32)(self->mControl.mPosition.x - gNikitaPlace.x) / 3;
        z = (s32)(self->mControl.mPosition.z - gNikitaPlace.z) / 3;
        self->mSoundPlace.x = gNikitaPlace.x + x;
        self->mSoundPlace.y = gNikitaPlace.y;
        self->mSoundPlace.z = gNikitaPlace.z + z;
    } else {
        x = (s32)(self->mControl.mPosition.x - lbl_80580A90.x) / 4;
        z = (s32)(self->mControl.mPosition.z - lbl_80580A90.z) / 4;
        self->mSoundPlace.x = lbl_80580A90.x + x;
        self->mSoundPlace.y = lbl_80580A90.y;
        self->mSoundPlace.z = lbl_80580A90.z + z;
    }
    RavenDecide(self);
    self->mTime++;
    if (self->mDistance > 9000) {
        self->mFarTime++;
    }
    if (self->mHurtTime > 0) {
        s32 time;

        self->mHurtTime--;
        time = 90 - self->mHurtTime;
        if (gState->mDifficulty == 50 && time < 30) {
            RavenDrop(self, RandomUnsigned(8), 2);
        }
        self->mSeeLength = time * 15000 / 90;
        self->mSeeWidth = time * 0x400 / 90;
    }
    if (self->mHurtTime == 0) {
        self->mHurtTime = -1;
        self->mTarget.mHit &= ~1LL;
        self->mIsHurt = 0;
        self->mSeeLength = 15000;
        self->mSeeWidth = 0x400;
    }
    if (self->mStamina <= 0 && self->mDeath == 0) {
        self->mDeath = 1;
    } else if (self->mLife <= 0 && self->mDeath == 0) {
        RavenDrop(self, RandomUnsigned(8), 2);
        self->mDeath = 1;
    } else {
        RavenNothing(self);
    }
}

void RavenInitThinking(Raven* self) {
    self->x12b0_ = 0;
    self->mRouteStep = 0;
    self->mLookTime = 0;
    self->mStateTime = 0;
    self->mTime = 0;
    self->mActionTime = 0;
    self->mIsHurt = 0;
    self->mTurnStep = 0;
    self->mMotion = 9;
    RavenForgetTurns(self, kRavenBones);
    RavenPlayNow(self, 0);
    self->mTurn = kRavenGoesOn;
    self->mYaws[kRavenLessX] = 0xC00;
    self->mYaws[kRavenMoreX] = 0x400;
    self->mYaws[kRavenLessZ] = 0x800;
    self->mYaws[kRavenMoreZ] = 0;
    RavenNextWay(self);
    self->mNextWay = self->mWay;
    self->mControl.mRotation.x = 0;
    self->mControl.mRotation.y = self->mYaws[self->mWay];
    self->mControl.mRotation.z = 0;
    self->mControl.mTurn.x = 0;
    self->mControl.mTurn.y = self->mYaws[self->mWay];
    self->mControl.mTurn.z = 0;
    self->mPhaseBefore = kRavenPatrols;
    self->mWalkState = kRavenWalks;
    self->mWalkAction = 0;
    self->mPhase = kRavenPatrols;
    self->x13d4_ = 0;
    self->mSees = 0;
    self->mSawBefore = 0;
    self->mDeath = 0;
    self->x1480_ = 0;
    self->mMargin = 2800;
    self->mNikitaAimed = 0;
    self->mNikitaTime = 0;
    self->mMissileAimed = 0;
    self->mMissileTime = 0;
    self->mIsAiming = 0;
    self->mBarStep = 0;
    self->mGunTime = 0;
    RavenSetGun(self, kRavenGunStops);
    self->mStepTime = 0;
    self->mHurtTime = -1;
    self->mSpin = 0;
    self->mSpinSince = 0;
    self->x12dc_ = 1000;
    self->mIsAlert = 0;
    self->mFarTime = 0;
    self->x1534_ = 0;
    self->x153c_ = 0;
    self->x1540_ = 0;
    self->mSpeakAfter = RandomUnsigned(0x10) + 40;
    self->mSpokeAt = fn_7F0688B8();
    self->mSpinSince = fn_7F0688B8();
    self->mAge = 0;
    self->mRoute[0].x = 0;
    self->mRoute[0].z = 3;
    self->mRoute[1].x = 1;
    self->mRoute[1].z = 1;
    self->mRoute[2].x = 2;
    self->mRoute[2].z = 2;
    self->mRoute[3].x = 3;
    self->mRoute[3].z = 3;
    self->mRoute[4].x = 1;
    self->mRoute[4].z = 1;
    self->mRoute[5].x = 0;
    self->mRoute[5].z = 0;
    self->mRoute[6].x = 2;
    self->mRoute[6].z = 2;
    self->mRoute[7].x = 3;
    self->mRoute[7].z = 0;
    self->mRoute[8].x = 2;
    self->mRoute[8].z = 2;
    self->mRoute[9].x = 3;
    self->mRoute[9].z = 3;
    self->mRoute[10].x = 1;
    self->mRoute[10].z = 1;
    self->mRoute[11].x = 2;
    self->mRoute[11].z = 0;
    self->mRoute[12].x = 0;
    self->mRoute[12].z = 3;
    self->mRoute[13].x = 3;
    self->mRoute[13].z = 0;
    self->mRoute[14].x = 0;
    self->mRoute[14].z = 1;
    self->mRoute[15].x = 2;
    self->mRoute[15].z = 2;
    self->mRoute[16].x = 1;
    self->mRoute[16].z = 1;
    self->mRoute[17].x = 0;
    self->mRoute[17].z = 3;
    self->mRoute[18].x = 3;
    self->mRoute[18].z = 2;
    self->mRoute[19].x = 1;
    self->mRoute[19].z = 3;
    self->mRoute[20].x = 3;
    self->mRoute[20].z = 0;
    self->mState = kRavenWalks;
    self->mAction = 0;
    self->mSeeColor = 1;
    self->mSeeLength = 15000;
    self->mSeeWidth = 0x400;
    RavenNothing(self);
    self->mAims = 0;
    gState->x13e_ = 0;
}

/* What a hit costs him, by the bits of the weapon's kind (Target.mKind): put into the attack. 1: he is hurt by it. */
static s32 RavenDamage(Raven* self, Target* attack, RavenHit* hit, u64 kind) {
    s32 isHead = hit->mNumber == 12;
    s32 hurts = 1;
    s32 yaw = fn_7F17427C(&self->mControl.mPosition, &lbl_80580A90);
    s32 isFront = AngleBetween(self->mControl.mTurn.y, yaw) < 0x400;
    f32 stamina, life;

    if (kind & 0x34310000000ULL) {
        stamina = 0.06f;
        life = 0.0f;
    } else if (kind & 0x40018) {
        stamina = 0.0f;
        if (isHead) {
            life = 0.12f;
        } else if (isFront) {
            life = 0.03f;
        } else {
            life = 0.0f;
        }
    } else if (kind & 0x80002) {
        life = 0.0f;
        if (isHead) {
            stamina = 0.12f;
        } else if (isFront) {
            stamina = 0.03f;
        } else {
            stamina = 0.0f;
        }
    } else if (kind & 0x80) {
        life = 0.15f;
        stamina = 0.0f;
    } else if (kind & 0x20340) {
        life = 0.1f;
        stamina = 0.0f;
    } else if (kind & 0x800) {
        stamina = 0.1f;
        life = 0.0f;
    } else {
        hurts = 0;
    }
    if (hurts) {
        attack->mDamage->mForce = self->mMaxLife * life;
        attack->mDamage->x16_ = -(self->mMaxStamina * stamina);
    }
    return hurts;
}

static void RavenBleed(Raven* self, Target* target, s32 r5) {
    void* blood = fn_7F1E50F0(&target->mMatrix, &target->x80_, &target->mDamage->x00_, r5, 0);

    ActorLink(self, blood);
}

static void RavenHitBy(Target* attack, Target* target, RavenHit* hit) {
    Raven* self = hit->mRaven;
    s32 life;

    if ((attack->mFlags & 1) && self->mIsHurt == 0 && (attack->mKind & 0x408036300068BFEULL)) {
        RavenDamage(self, attack, hit, attack->mKind);
        if (attack->mKind & 0x30100000000ULL) {
        } else if (attack->mKind & 0x200000000ULL) {
        } else if (attack->mKind & 0x203E0) {
            RavenBleed(self, target, 0);
        } else if (attack->mKind & 0x800000004801CULL) {
            RavenBleed(self, target, 0);
        } else if (attack->mKind & 2) {
        } else if (attack->mKind & 0x4000000000ULL) {
        } else {
            RavenBleed(self, target, 0);
        }
        self->mIsAlert = 1;
        self->mSeeLength = 0;
        self->mSeeWidth = 0;
        self->mStateTime = 0;
        self->mHurtState = self->mState;
        self->mHurtAction = self->mAction;
        RavenForgetTurns(self, kRavenBones);
        self->mIsHurt = 1;
        if (gState->mDifficulty != 50) {
            self->mState = kRavenHurt;
        } else {
            RavenCry(self);
        }
        self->mTime = 0;
        self->x12b0_ = 0;
        self->mHurtTime = 90;
        self->mIsAlert = 1;
        life = TargetHurt(attack, target);
        if (gPlayStopWait != 0 && life <= 0) {
            life = 1;
        }
        if (life <= 0) {
            life = 0;
        }
        self->mLife = life;
        self->mStamina = target->mDamage->x16_;
        self->mAim = self->mControl.mPosition;
    }
}

void RavenHitFunc(Target* attack, Target* target, void* data) {
    RavenHit* hit = data;

    if (target->mHit & 1) {
        TargetForget(target);
        RavenHitBy(attack, target, hit);
    }
}

void RavenPackHitFunc(Target* attack, Target* target, void* data) {
    if (target->mHit & 1) {
        TargetForget(target);
    }
}

void RavenPartHitFunc(Target* attack, Target* target, void* data) {
    RavenHit* hit = data;
    Raven* self = hit->mRaven;

    if (target->mHit & 1) {
        TargetForget(target);
        if ((gSnakeStatus & 1) || (gSnakeStatus & 0x40000000000ULL)) {
            if (hit->mNumber != 12 && (attack->mKind & 2)) {
                fn_7F03FE14(&self->mBody, hit->mNumber, &target->x80_, attack->mDamage);
            }
            RavenHitBy(attack, target, hit);
        }
    }
}

static void RavenCry(Raven* self) {
    if (self->mLife > 0 && self->mStamina > 0 && !fn_80051BB0(self->mVoice, 0, 0)) {
        self->mVoice = RavenSay(0, 63, 0x709);
    }
}
