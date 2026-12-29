#include "Game/GuardShield.h"
#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/ObjectDraw.h"
#include "Engine/ObjectFlags.h"
#include "Engine/Resource.h"
#include "Engine/Transform.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Items.h"
#include "Game/ShieldMarks.h"
#include "Game/SoundPlace.h"
#include "Game/Splinters.h"
#include "Game/Status.h"
#include "Game/StormSquad.h"

enum { kStages = 3, kHoldingPart = 10 };

typedef struct GuardShield {
    Actor mActor;                   /* 0x000 */
    Body* mHolder;                  /* 0x030 */
    Body mShield;                   /* 0x034  its first three parts: whole, cracked, more cracked */
    Body mLamp;                     /* 0x060 */
    Model* mLampWhole;              /* 0x08C */
    Model* mLampBroken;             /* 0x090 */
    Lighting mLighting;             /* 0x094  the holder's */
    u8 x114_[0xC];
    Target mTarget;                 /* 0x120 */
    TargetDamage mDamage;           /* 0x1E0 */
    Target mLampTarget;             /* 0x200 */
    TargetDamage mLampDamage;       /* 0x2C0 */
    Target mAttack;                 /* 0x2E0  hits the holder when it breaks */
    TargetDamage mAttackDamage;     /* 0x3A0 */
    Angles mSwing;                  /* 0x3C0  how a hit has turned it */
    WatcherWork* mWork;             /* 0x3C8  the holder's */
    s32* mState;                    /* 0x3CC  kShield... */
    s32 mStage;                     /* 0x3D0  which part is seen */
    s32 mLampIsOn;                  /* 0x3D4  for the lamp's light */
    s32 mLampWorks;                 /* 0x3D8 */
    s32 mKind;                      /* 0x3DC */
    s8 mHits;                       /* 0x3E0  since the last crack */
    s8 mSwingTime;                  /* 0x3E1  counts down */
    s8 mIsStained;                  /* 0x3E2 */
    s8 mShake;                      /* 0x3E3  counts down, and how much it shakes */
    u8 x3e4_[0xC];
} GuardShield;
CHECK_SIZEOF(GuardShield, 0x3F0);
CHECK_OFFSETOF(GuardShield, mSwing, 0x3C0);

#define HOLDING_MATRIX(self) (&(self)->mHolder->mObject->mParts[kHoldingPart].mMatrix)

static void ShieldAttackHolder(GuardShield* self) {
    TargetInit(&self->mAttack, kTargetAttacks, 0, 2, &lbl_7F493220, &lbl_7F493220);
    TargetSetKind(&self->mAttack, 0);
    TargetSetDamage(&self->mAttack, &self->mAttackDamage, 0, 255, 0, 0, &lbl_7F493220);
    TargetAdd(&self->mAttack);
    TargetAimAt(&self->mAttack, &self->mWork->mActs->mTarget);
}

static void ShieldHide(GuardShield* self) {
    ShieldMarksClear(&self->mShield, 1);
    self->mShield.mObject->mFlags |= 0x3000;
    if (self->mKind == kShieldWithLamp) {
        self->mLamp.mObject->mFlags |= 0x3000;
    }
    self->mTarget.mFlags |= kTargetOff;
    self->mLampTarget.mFlags |= kTargetOff;
    self->mLampIsOn = 0;
}

static void ShieldBreakUp(GuardShield* self) {
    *self->mState = kShieldBreaks;
    self->mLampIsOn = 0;
    self->mLampWorks = 0;
    self->mLampWorks = 0;
    self->mWork->mFace.xb8_ = 0;
    SoundPlayAt(0x1C9, &self->mWork->mControl->mPosition, 1);
    ShieldMarksClear(&self->mShield, 0);
    ShieldHide(self);
}

static void ShieldRenew(GuardShield* self) {
    s32 i;

    ShieldMarksClear(&self->mShield, 1);
    self->mShield.mFlags &= ~0x3000;
    self->mShield.mObject->mFlags &= ~0x3000;
    if (self->mKind == kShieldWithLamp) {
        self->mLampWorks = 1;
        self->mLamp.mObject->mFlags &= ~0x3000;
        for (i = 0; i < self->mLamp.mObject->mPartCount; i++) {
            ObjectSetPart(self->mLamp.mObject, self->mLampWhole, i, i);
        }
    }
    self->mTarget.mFlags &= ~kTargetOff;
    self->mLampTarget.mFlags &= ~kTargetOff;
    self->mShield.mObject->mParts[0].mFlags &= ~0x3000;
    self->mShield.mObject->mParts[1].mFlags |= 0x3000;
    self->mShield.mObject->mParts[2].mFlags |= 0x3000;
    self->mStage = 0;
    self->mHits = 0;
    self->mIsStained = 0;
    self->mSwing.x = 0;
    self->mSwing.y = 0;
    self->mSwing.z = 0;
    self->mShake = 0;
    TransformSet(HOLDING_MATRIX(self));
    TransformToObject(self->mShield.mObject);
    if (self->mKind == kShieldWithLamp) {
        TransformToObject(self->mLamp.mObject);
    }
    if (gState->mDifficulty < 20) {
        self->mDamage.mLife = 3;
    } else {
        self->mDamage.mLife = 9;
    }
}

static void ShieldPutAway(GuardShield* self) {
    ShieldHide(self);
}

/* A shot's mark and sparks */
static void ShieldShowHit(GuardShield* self) {
    Vec4* at = &self->mTarget.x80_;
    Matrix matrix;
    Angles turn = {0, 0, 0x400, 0};

    TransformSet(HOLDING_MATRIX(self));
    TransformTurn(&turn);
    TransformGet2(&matrix);
    matrix.mRow[3].x = at->x;
    matrix.mRow[3].y = at->y;
    matrix.mRow[3].z = at->z;
    ActorLink(self, fn_7F1E0984(&matrix));
    ShieldHit(&self->mShield, at);
}

/* Something that isn't a bullet shakes it: turned any way, less and less. */
static void ShieldShake(GuardShield* self) {
    s32 angle = Random() & 0xFFF;
    s32 y = 0.9f * (self->mShake * fn_7F174330(angle));
    s32 z = 0.9f * (self->mShake * fn_7F17438C(angle));

    self->mSwing.x = 0;
    self->mSwing.y = y;
    self->mSwing.z = z;
    self->mSwingTime = 90;
}

/* Turned by a hit, the more the farther that was from its middle. */
static void ShieldSwing(GuardShield* self) {
    Matrix matrix;
    Vec4 at;
    Vec4 way;

    TransformSet(HOLDING_MATRIX(self));
    matrix = *HOLDING_MATRIX(self);
    way.x = self->mTarget.x80_.x - matrix.mRow[3].x;
    way.y = self->mTarget.x80_.y - matrix.mRow[3].y;
    way.z = self->mTarget.x80_.z - matrix.mRow[3].z;
    TransformDirections(&way, &at, 1);
    self->mSwing.x = 0;
    self->mSwing.y = -1.6f * at.z;
    self->mSwing.z = 0.9f * at.y;
    self->mSwing.x += (u32)Random() % 50 - 25;
    self->mSwing.y += (u32)Random() % 50 - 25;
    self->mSwing.z += (u32)Random() % 50 - 25;
    self->mSwingTime = 60;
}

static void ShieldSwingBack(GuardShield* self) {
    if (self->mSwingTime > 0) {
        self->mSwingTime--;
        TransformTurn(&self->mSwing);
        self->mSwing.x *= 7;
        self->mSwing.y *= 7;
        self->mSwing.z *= 7;
        self->mSwing.x >>= 3;
        self->mSwing.y >>= 3;
        self->mSwing.z >>= 3;
    } else {
        self->mSwing.x = 0;
        self->mSwing.y = 0;
        self->mSwing.z = 0;
    }
}

/* Blood once for each time that Snake has the status 0x200 near it. */
static void ShieldWatchSnake(GuardShield* self) {
    if (!self->mIsStained) {
        if (gSnakeStatus & 0x200) {
            self->mIsStained = 1;
            if (!(self->mWork->mActs->mFlags & 0x100000000000LL) && self->mWork->mSnakeDistance < 2000) {
                ShieldStainAll(&self->mShield);
            }
        }
    } else if (!(gSnakeStatus & 0x200)) {
        self->mIsStained = 0;
    }
}

static void GuardShieldUpdate(GuardShield* self) {
    if (*self->mState == kShieldPutAway) {
        ShieldPutAway(self);
        *self->mState = kShieldGone;
        return;
    }
    if (*self->mState == kShieldBreaks) {
        ShieldAttackHolder(self);
        ShieldBreakUp(self);
        *self->mState = kShieldGone;
        return;
    }
    if (*self->mState == kShieldGone) {
        ShieldHide(self);
        return;
    }
    if (*self->mState == kShieldNew) {
        ShieldRenew(self);
        *self->mState = kShieldHeld;
        return;
    }
    if (self->mHits > 3) {
        self->mShield.mObject->mParts[self->mStage].mFlags |= 0x3000;
        self->mHits = 0;
        self->mStage++;
        if (self->mStage >= kStages) {
            self->mStage = kStages - 1;
        }
        self->mShield.mObject->mParts[self->mStage].mFlags &= ~0x3000;
    }
    ShieldWatchSnake(self);
    TransformSet(HOLDING_MATRIX(self));
    if (self->mHolder->mObject->mFlags & 0x3000) {
        self->mShield.mObject->mFlags |= 0x3000;
        self->mShield.mFlags |= 0x3000;
        if (self->mKind == kShieldWithLamp) {
            if (self->mLampIsOn == 1) {
                self->mLampIsOn = 0;
            }
            self->mLamp.mObject->mFlags |= 0x3000;
        }
    } else {
        self->mShield.mObject->mFlags &= ~0x3000;
        self->mShield.mFlags &= ~0x3000;
        if (self->mKind == kShieldWithLamp && self->mLampWorks == 1) {
            if (self->mLampIsOn == 0) {
                self->mLampIsOn = 1;
            }
            self->mLamp.mObject->mFlags &= ~0x3000;
        }
    }
    if ((self->mWork->mActs->mFlags & 0x71000C0004004LL) || (self->mHolder->mObject->mFlags & 0x3000)) {
        self->mTarget.mFlags |= kTargetOff;
        self->mLampTarget.mFlags |= kTargetOff;
    } else {
        self->mTarget.mFlags &= ~kTargetOff;
        if (self->mLampWorks == 1) {
            self->mLampTarget.mFlags &= ~kTargetOff;
        }
    }
    if (self->mShake > 0) {
        if (self->mShake % 3 == 0) {
            ShieldShake(self);
        }
        self->mShake--;
    }
    ShieldSwingBack(self);
    self->mLighting.mPlaces = self->mHolder->mObject->mLight->mPlaces;
    self->mLighting.mColorRows = self->mHolder->mObject->mLight->mColorRows;
    self->mShield.mTextureSet = self->mHolder->mTextureSet;
    ObjectUseTextures(self->mShield.mObject, self->mHolder->mTextureSet);
    if (self->mKind == kShieldWithLamp) {
        ObjectUseTextures(self->mLamp.mObject, self->mHolder->mTextureSet);
    }
    TransformToObject(self->mShield.mObject);
    TargetSetMatrix(&self->mTarget, &self->mShield.mObject->mMatrix, self->mWork->mControl->mMapBit);
    if (self->mKind == kShieldWithLamp) {
        TransformToObject(self->mLamp.mObject);
        TargetSetMatrix(&self->mLampTarget, &self->mShield.mObject->mMatrix, self->mWork->mControl->mMapBit);
    }
}

static void GuardShieldEnd(GuardShield* self) {
    fn_7F042AAC(&self->mShield);
    TargetEnd(&self->mTarget);
    if (self->mKind == kShieldWithLamp) {
        fn_7F042AAC(&self->mLamp);
        TargetEnd(&self->mLampTarget);
    }
}

static void ShieldBreakLamp(GuardShield* self) {
    s32 i;

    ObjectDropLists(self->mLamp.mObject, 1);
    for (i = 0; i < self->mLamp.mObject->mPartCount; i++) {
        ObjectSetPart(self->mLamp.mObject, self->mLampBroken, i, i);
    }
    self->mLamp.mObject->mModel = self->mLampBroken;
    self->mLampIsOn = 0;
    self->mLampWorks = 0;
    self->mLampTarget.mFlags |= kTargetOff;
}

enum { kWeaponPierces = 0x80000 };  /* gWeaponFlags (a guess) */

#define kBullets 0x800000004801CLL  /* kinds that mark it, each worth a life */
#define kBlasts 0x3002000           /* kinds that break it at once */
#define kShakes 0x203E0             /* kinds that shake it */

static void GuardShieldHit(Target* attack, Target* target, void* data) {
    GuardShield* self = data;

    if ((target->mHit & 1) && (attack->mFlags & 1)) {
        if (attack->mDamage != NULL) {
            target->mDamage->x00_ = attack->mDamage->x00_;
        }
        if (((target->mKind & 0x200000000LL) && (gWeaponFlags[SnakeStance()] & kWeaponPierces) && !(gSnakeStatus & 0x10000000000000LL)) ||
            (target->mKind & kBlasts)) {
            target->mDamage->mLife = -1;
            if (target->mDamage->mLife <= 0) {
                *self->mState = kShieldBreaks;
            }
        }
        if (target->mKind & kBullets) {
            ShieldShowHit(self);
            ShieldSwing(self);
            if (self->mStage < kStages - 1) {
                self->mHits++;
            }
            target->mDamage->mLife--;
            if (target->mDamage->mLife <= 0) {
                *self->mState = kShieldBreaks;
            }
        } else if (target->mKind & 2) {
            ShieldSwing(self);
        } else if (target->mKind & kShakes) {
            self->mShake = 90;
        }
    }
    target->mKind = 0;
}

static void ShieldLampHit(Target* attack, Target* target, void* data) {
    GuardShield* self = data;

    if ((target->mHit & 1) && (attack->mFlags & 1)) {
        if (attack->mDamage != NULL) {
            target->mDamage->x00_ = attack->mDamage->x00_;
        }
        if (target->mKind & kBullets) {
            ShieldBreakLamp(self);
            self->mTarget.x80_ = self->mLampTarget.x80_;
            ShieldSwing(self);
            SoundPlayAt(0x1CB, &self->mLampTarget.x80_, 0);
        }
    }
    target->mKind = 0;
}

static void GuardShieldInitTargets(GuardShield* self) {
    Vec4 size = {90.0f, 400.0f, 250.0f, 0.0f};
    Vec4 lampSize = {60.0f, 60.0f, 62.0f, 0.0f};
    Vec4 lampAt = {54.0f, -100.0f, 203.0f, 0.0f};
    s32 map = self->mWork->mControl->mMapBit;

    TargetInit(&self->mTarget, 0x2000000 | kTargetTurned | 0x11, map, 2, &size, &lbl_7F493220);
    TargetSetFunc(&self->mTarget, GuardShieldHit, self);
    TargetSetKind(&self->mTarget, 0);
    if (gState->mDifficulty < 20) {
        TargetSetDamage(&self->mTarget, &self->mDamage, 1, 3, 0, 0, &lbl_7F493220);
    } else {
        TargetSetDamage(&self->mTarget, &self->mDamage, 1, 9, 0, 0, &lbl_7F493220);
    }
    TargetAdd(&self->mTarget);
    if (self->mKind == kShieldWithLamp) {
        TargetInit(&self->mLampTarget, 0x2000000 | kTargetTurned | 0x11, map, 2, &lampSize, &lampAt);
        TargetSetFunc(&self->mLampTarget, ShieldLampHit, self);
        TargetSetKind(&self->mLampTarget, 0);
        if (gState->mDifficulty < 20) {
            TargetSetDamage(&self->mLampTarget, &self->mLampDamage, 1, 3, 0, 0, &lbl_7F493220);
        } else {
            TargetSetDamage(&self->mLampTarget, &self->mLampDamage, 1, 9, 0, 0, &lbl_7F493220);
        }
        TargetAdd(&self->mLampTarget);
    }
}

static s32 GuardShieldInit(GuardShield* self, Body* holder, WatcherWork* work, void** shield) {
    s32 name;
    StormMember* storm = work->mStorm;

    self->mHolder = holder;
    self->mState = &work->mFace.x20_;
    self->mKind = storm->x38_;
    *self->mState = kShieldGone;
    self->mWork = work;
    *shield = &self->mShield;
    name = NameHash("shl_acr");
    fn_7F04272C(&self->mShield, name, 0x12);
    if (self->mShield.mObject == NULL) {
        return -1;
    }
    ObjectAddFlags(self->mShield.mObject, 0x400000, 0x1000);
    if (self->mKind == kShieldWithLamp) {
        s32 lampName = NameHash("shl_lit1");

        fn_7F04272C(&self->mLamp, lampName, 0x12);
        ObjectSetLighting(self->mLamp.mObject, &self->mLighting);
        self->mLampIsOn = 1;
        ActorLink(self, fn_7F207F3C(&self->mLamp.mObject->mMatrix, &self->mLampIsOn, 2, &self->mHolder->mTextureSet));
        TransformToObject(self->mLamp.mObject);
        self->mLampWhole = ResourceGet(ResourceId(NameHash("shl_lit1"), 'k'));
        self->mLampBroken = ResourceGet(ResourceId(NameHash("shl_lit2"), 'k'));
        self->mLampWorks = 1;
    } else {
        self->mLampWorks = 0;
    }
    ObjectSetLighting(self->mShield.mObject, &self->mLighting);
    self->mShield.mObject->mParts[1].mFlags |= 0x3000;
    self->mShield.mObject->mParts[2].mFlags |= 0x3000;
    self->mStage = 0;
    self->mHits = 0;
    self->mIsStained = 0;
    self->mSwing.x = 0;
    self->mSwing.y = 0;
    self->mSwing.z = 0;
    self->mShake = 0;
    TransformSet(HOLDING_MATRIX(self));
    TransformToObject(self->mShield.mObject);
    GuardShieldInitTargets(self);
    *self->mState = kShieldHeld;
    NewShieldMarks();
    return 0;
}

void* NewGuardShield(Body* holder, WatcherWork* work, void** shield) {
    GuardShield* self = ActorNew(6, 0x4000, sizeof(GuardShield), 0x40);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GuardShieldUpdate, (ActorFunc)GuardShieldEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GuardShieldInit(self, holder, work, shield) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
