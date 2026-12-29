#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Game/HitEffects.h"
#include "Game/SprayTarget.h"

/* The part of a spray that hits (fn_7F2199B8 makes it for what comes out of a head, Game/HeadMarks.c): for some frames a box moves along
   with it. If the box did damage to somebody, that counts for the one the spray comes from as well. */

typedef struct SprayTarget {
    Actor mActor;                   /* 0x000 */
    Target mBack;                   /* 0x030  hits the owner, when the other one has hit */
    TargetDamage mBackDamage;       /* 0x0F0 */
    Target mTarget;                 /* 0x110 */
    TargetDamage mDamage;           /* 0x1D0 */
    Target* mOwner;                 /* 0x1F0 */
    Vec4* mSize;                    /* 0x1F4  others change these two */
    Vec4* mPlace;                   /* 0x1F8 */
    Matrix mMatrix;                 /* 0x1FC */
    s32 mKind;                      /* 0x23C  0: sparks where it hits (a guess), and nothing for the owner */
    s32 mTime;                      /* 0x240  left, with the time before it begins */
    s32 mFrames;                    /* 0x244  that it hits */
    u8 x248_[8];
} SprayTarget;
CHECK_SIZEOF(SprayTarget, 0x250);

/* weapons, guesses */
#define kHitsBack 0x800000004801ELL
#define kSparks 0x800000004801CLL

static s32 SprayTargetHitBack(SprayTarget* self) {
    Target* target = &self->mBack;

    TargetInit(target, kTargetAttacks | kTargetOnce, 0, 2, &lbl_7F493220, &lbl_7F493220);
    TargetSetKind(target, 0x10000000000000LL);
    TargetSetDamage(target, &self->mBackDamage, 0, 1, 0, 0, &lbl_7F493220);
    TargetAdd(target);
    TargetAimAt(target, self->mOwner);
    return 0;
}

/* 1: it was hit itself, by one of those weapons; whatever hit it is forgotten. */
static s32 SprayTargetWasHit(SprayTarget* self) {
    if (self->mTarget.mHit & 1) {
        if (self->mTarget.mKind & kHitsBack) {
            self->mTarget.mHit = 0;
            self->mTarget.mKind = 0;
            return self->mKind != 0;
        }
        self->mTarget.mHit = 0;
        self->mTarget.mKind = 0;
    }
    return 0;
}

/* A TargetFunc: sparks in front of what was hit, towards the camera. */
static void SprayTargetHits(Target* attack, Target* target, void* data) {
    SprayTarget* self = data;
    Matrix matrix;
    Vec4 toEye;
    Vec4 way;

    if (self->mKind == 0 && (target->mHit & 1) && (attack->mFlags & 1) && (attack->mKind & kSparks)) {
        PSVECSubtract(&gChannels[kChannelMain].mCamera.mRow[3], &target->x80_, &toEye);
        VecNormalize(&toEye, &toEye);
        PSVECSubtract(&target->x80_, &attack->mPosition, &way);
        fn_7F22F07C(&matrix, &way, &target->x80_);
        HitEffect(0, &matrix, &toEye);
    }
}

static void SprayTargetBegin(SprayTarget* self) {
    Target* target = &self->mTarget;

    TargetInit(target, 0x2000011, 0, 2, self->mSize, &lbl_7F493220);
    TargetSetKind(target, 0);
    TargetSetDamage(target, &self->mDamage, 1, 1, 1, 1, &lbl_7F493220);
    TargetAdd(target);
    TargetSetFunc(target, SprayTargetHits, self);
}

static void SprayTargetUpdate(SprayTarget* self) {
    if (self->mTime-- < self->mFrames) {
        if (self->mTime < 0) {
            ActorEnd(self);
        } else if (SprayTargetWasHit(self)) {
            ActorEnd(self);
            SprayTargetHitBack(self);
        } else {
            self->mPlace->w = 0.0f;
            self->mMatrix.mRow[3] = *self->mPlace;
            TargetSetMatrixPlace(&self->mTarget, &self->mMatrix, gTextureSet);
            TargetSetSize(&self->mTarget, self->mSize);
        }
    } else if (self->mTime == self->mFrames) {
        SprayTargetBegin(self);
    }
}

static void SprayTargetEnd(SprayTarget* self) {
    TargetEnd(&self->mTarget);
}

static s32 SprayTargetInit(SprayTarget* self, Target* owner, Vec4* place, Vec4* size, s32 wait, s32 frames, s32 kind) {
    self->mOwner = owner;
    self->mTime = wait + frames;
    self->mFrames = frames;
    self->mMatrix = kIdentity;
    self->mPlace = place;
    self->mSize = size;
    self->mKind = kind;
    ActorSetMessage(self, ActorDefaultMessage);
    return 0;
}

void* NewSprayTarget(Target* owner, Vec4* place, Vec4* size, s32 wait, s32 frames, s32 kind) {
    SprayTarget* self = ActorNew(6, 0x4000, sizeof(SprayTarget), 0x40);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SprayTargetUpdate, (ActorFunc)SprayTargetEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SprayTargetInit(self, owner, place, size, wait, frames, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
