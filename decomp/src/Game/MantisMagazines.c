#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/Vector.h"
#include "Game/Control.h"
#include "Game/MantisThing.h"
#include "Game/PutMagazine.h"
#include "Game/Status.h"
#include "Game/SoundPlace.h"

/* The first eleven magazines of the room fly at Snake: each one shakes in the air for a while, shoots forward, comes back turning, and
 * shoots forward again, three times (an attack of Psycho Mantis's, along with NewMantisThrow's). */

enum { kThrown = 11 };

enum {                                      /* MantisMagazines.mPhases */
    kPhaseShakes = 0,
    kPhaseShoots = 1,
    kPhaseTurns = 2,
    kPhaseDone = 3
};

/* The first part of a Magazine as this file uses it. */
typedef struct MagazineFlight {
    Vec4 mPlace;                            /* 0x00 */
    Vec4 mStep;                             /* 0x10 */
    s16 x20_, x22_;
    s16 mYaw;                               /* 0x24  the magazine's own code has a turn's speed here */
    s16 x26_;
} MagazineFlight;
CHECK_SIZEOF(MagazineFlight, 0x28);

typedef struct MantisMagazines {
    ActorListEnd mActor;                    /* 0x000 */
    Magazine* mMagazines[kThrown];          /* 0x020 */
    MagazineFlight mStarts[kThrown];        /* 0x04C  where they are put back */
    s32 mPhases[kThrown];                   /* 0x204 */
    s32 mTimes[kThrown];                    /* 0x230  frames in the phase */
    u8 x25c_[0x108];
    s32 mTime;                              /* 0x364 */
    s32 mKind;                              /* 0x368  0: they end on one side of the room, 2: on the other */
    u8 x36c_[4];
    Target mTargets[kThrown];               /* 0x370  attacks */
    u8 xbb0_[0x20];
    TargetDamage mDamage;                   /* 0xBD0 */
} MantisMagazines;
CHECK_OFFSETOF(MantisMagazines, mTargets, 0x370);
CHECK_SIZEOF(MantisMagazines, 0xBF0);

typedef s32 (*PhaseFunc)(MantisMagazines* self, Magazine* magazine, s32 time, s32 index);   /* 1: the phase is over */

s32 lbl_805816D0;                           /* 1 while there is one; less than 0 ends it */

static s32 sHurts = 1;
static Vec4 sMiddle = {0.0f, 0.0f, 0.0f, 0.0f};
static Vec4 sSize = {100.0f, 250.0f, 250.0f, 0.0f};

static s32 MagazineStep(PutMagazines* owner, Matrix* matrix, MagazineFlight* flight, Magazine* magazine, f32 fall) {
    MatrixTurnXY(matrix, &kIdentity, flight->mYaw, 0);
    flight->mStep.y -= fall;
    PSVEC4Add(&flight->mPlace, &flight->mStep, &flight->mPlace);
    MatrixMoveBy(matrix, &flight->mPlace);
    TargetSetMatrix(&magazine->mTargets[0], &magazine->mObject->mParts[0].mMatrix, owner->mMap);
    TargetSetMatrix(&magazine->mTargets[1], &magazine->mObject->mParts[1].mMatrix, owner->mMap);
    return 0;
}

static s32 MantisMagazinesInitTarget(MantisMagazines* self, Magazine* magazine, s32 index) {
    Target* target = &self->mTargets[index];

    TargetInit(target, 0x1004001, magazine->mOwner->mMap, 1, &sSize, &sMiddle);
    TargetSetDamage(target, &self->mDamage, 1, 0, 0, sHurts, &lbl_7F493220);
    TargetSetKind(target, 0x203E0);
    return 0;
}

static void MagazineAttack(MantisMagazines* self, Magazine* magazine, s32 time, s32 index) {
    Vec4 way;
    Target* target;

    if (gSnakeStatus & 0x10000000000LL) {
        return;
    }
    PSVEC4Subtract(&magazine->mSheet.mPlace, &gSnakePosition, &way);
    if (VecLength(&way) > 1000.0f) {
        return;
    }
    target = &self->mTargets[index];
    TargetSetPlace(target, &magazine->mSheet.mPlace, gCurrentMap);
    target->mDamage->x00_.x = magazine->mSheet.mSpeed.x / 4.0f;
    target->mDamage->x00_.y = magazine->mSheet.mSpeed.y / 4.0f;
    target->mDamage->x00_.z = magazine->mSheet.mSpeed.z / 4.0f;
    if (target->mFlags & 1) {
        SoundPlaySpaced(0x6DB, &magazine->mSheet.mPlace, 1, 15);
        TargetAdd(target);
    }
}

static s32 PhaseNone(MantisMagazines* self, Magazine* magazine, s32 time, s32 index) {
    return 0;
}

static s32 PhaseShake(MantisMagazines* self, Magazine* magazine, s32 time, s32 index) {
    magazine->mSheet.mPlace = self->mStarts[index].mPlace;
    if (time == 0) {
        SoundPlaySpaced(0x6C3, &magazine->mSheet.mPlace, 1, 15);
    }
    if (time == 0x60) {
        magazine->mSheet.mSpeed = lbl_7F493220;
        return 1;
    }
    magazine->mSheet.mSpeed.x = RandomSigned(16);
    magazine->mSheet.mSpeed.y = RandomSigned(16);
    magazine->mSheet.mSpeed.z = RandomSigned(16);
    MagazineStep(lbl_80581600, &magazine->mObject->mMatrix, (MagazineFlight*)magazine, magazine, 0.0f);
    return 0;
}

static s32 PhaseShoot(MantisMagazines* self, Magazine* magazine, s32 time, s32 index) {
    if (time == 0) {
        SoundPlayAt(0x6CA, &magazine->mSheet.mPlace, 1);
        magazine->mSheet.mSpeed.z = 128.0f;
    }
    if (time == 0x40) {
        magazine->mSheet.mSpeed = lbl_7F493220;
        return 1;
    }
    MagazineStep(lbl_80581600, &magazine->mObject->mMatrix, (MagazineFlight*)magazine, magazine, 0.0f);
    return 0;
}

static s32 PhaseTurn(MantisMagazines* self, Magazine* magazine, s32 time, s32 index) {
    MagazineFlight* flight = (MagazineFlight*)magazine;

    if (time == 0) {
        flight->mStep.z = -128.0f;
    }
    flight->mYaw += 0x100;
    if (time == 0x40) {
        *flight = self->mStarts[index];
        SoundPlaySpaced(0x6C3, &flight->mPlace, 1, 15);
        MagazineStep(lbl_80581600, &magazine->mObject->mMatrix, flight, magazine, 0.0f);
        return 1;
    }
    MagazineStep(lbl_80581600, &magazine->mObject->mMatrix, flight, magazine, 0.0f);
    return 0;
}

static void MantisMagazinesUpdate(MantisMagazines* self) {
    s32 i;
    s32 sum;
    s32 time;
    s32 phase;
    Magazine* magazine;
    PhaseFunc func;

    if (lbl_805816D0 < 0) {
        ActorEnd(self);
        return;
    }
    sum = 0;
    for (i = 0; i < kThrown; i++) {
        time = self->mTimes[i];
        phase = self->mPhases[i];
        magazine = self->mMagazines[i];
        if ((self->mKind == 0 && magazine->mSheet.mPlace.x < -4150.0f) || (self->mKind == 2 && magazine->mSheet.mPlace.x > 4150.0f) ||
            magazine->mIsCounted) {
            phase = kPhaseDone;
        } else {
            self->mTimes[i]++;
            switch (phase) {
            case kPhaseShakes:
                func = PhaseShake;
                MagazineAttack(self, magazine, time, i);
                break;
            case kPhaseShoots:
                func = PhaseShoot;
                MagazineAttack(self, magazine, time, i);
                break;
            case kPhaseTurns:
                func = PhaseTurn;
                MagazineAttack(self, magazine, time, i);
                break;
            default:
                func = PhaseNone;
                break;
            }
            if (func(self, magazine, time, i)) {
                self->mPhases[i]++;
                self->mTimes[i] = 0;
            }
        }
        sum += phase;
        if (sum == kThrown * kPhaseDone) {
            ActorEnd(self);
        }
    }
    self->mTime++;
}

static void MantisMagazinesEnd(MantisMagazines* self) {
    s32 i;

    if (lbl_80581600 != NULL) {
        for (i = 0; i < kThrown; i++) {
            Magazine* magazine = self->mMagazines[i];

            if (magazine->mObject != NULL) {
                *(MagazineFlight*)magazine = self->mStarts[i];
                MagazineStep(lbl_80581600, &magazine->mObject->mMatrix, (MagazineFlight*)magazine, magazine, 0.0f);
            }
        }
    }
    lbl_805816D0 = 0;
}

static s32 MantisMagazinesInit(MantisMagazines* self) {
    s32 i;
    Magazine* magazine;

    if (lbl_80581600 == NULL) {
        return -1;
    }
    magazine = lbl_80581600->mMagazines;
    for (i = 0; i < kThrown; i++) {
        if (magazine == NULL) {
            return -1;
        }
        self->mMagazines[i] = magazine;
        self->mStarts[i] = *(MagazineFlight*)magazine;
        self->mPhases[i] = kPhaseShakes;
        self->mTimes[i] = 0;
        MantisMagazinesInitTarget(self, magazine, i);
        magazine++;
    }
    self->mTime = 0;
    lbl_805816D0 = 1;
    return 0;
}

void* NewMantisMagazines(s32 kind) {
    MantisMagazines* self;

    if (lbl_805816D0 > 0) {
        return NULL;
    }
    self = ActorNew(8, 0x2000, sizeof(MantisMagazines), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)MantisMagazinesUpdate, (ActorFunc)MantisMagazinesEnd);
        if (MantisMagazinesInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mKind = kind;
    }
    return self;
}
