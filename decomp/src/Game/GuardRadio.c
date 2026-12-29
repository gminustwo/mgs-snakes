#include "Engine/Actor.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Effects.h"
#include "Game/RadioBurst.h"
#include "Game/Target.h"

/* A guard's radio: a model ("rad") on his hip, in one hand or the other, as its owner's flags say. It can be hit; by some weapons it bursts. */

enum {                              /* the owner's flags; the names are guesses. Below 0: the radio goes */
    kRadioShown = 1,
    kRadioInOtherHand = 2,
    kRadioInHand = 4,
    kRadioBroken = 0x10000          /* set here */
};

enum { kPartHip = 0, kPartRadioHangs = 2, kPartHand = 6, kPartOtherHand = 10 };

typedef struct GuardRadio {
    Actor mActor;                   /* 0x000 */
    Body mBody;                     /* 0x030 */
    Body* mWearer;                  /* 0x05C */
    s32* mFlags;                    /* 0x060  its owner's */
    u8 x64_[0xC];
    Target mBlast;                  /* 0x070  what bursts hits others */
    TargetDamage mBlastDamage;      /* 0x130 */
    Target mTarget;                 /* 0x150 */
    TargetDamage mDamage;           /* 0x210 */
    Target* mWhole;                 /* 0x230  the wearer's target, this one is a part of it; or NULL */
    s32 x234_;
    s32 x238_;
} GuardRadio;
CHECK_SIZEOF(GuardRadio, 0x240);
CHECK_OFFSETOF(GuardRadio, mTarget, 0x150);


static Vec4 sInOtherHand1 = {4.982f, -109.697f, 35.42f, 0.0f};
static Vec4 sInOtherHand2 = {-25.2f, -107.33f, 36.937f, 0.0f};
static Angles sInOtherHandTurn = {993, 193, -1085, 0};
static Vec4 sInHand2 = {14.433f, -110.539f, 28.304f, 0.0f};
static Angles sInHandTurn = {993, -193, 1010, 0};
static Vec4 sInHand1 = {-9.405f, -102.265f, 30.384f, 0.0f};
static Vec4 sOnHip2 = {-125.891f, -85.111f, -146.109f, 0.0f};
static Angles sOnHip2Turn = {3915, 3885, 2048, 0};
static Vec4 sOnHip1 = {-19.629f, -116.361f, -149.202f, 0.0f};
static Angles sOnHip1Turn = {-150, -50, 2048, 0};
static Vec4 sBlastSize = {500.0f, 500.0f, 500.0f, 0.0f};

static s32 GuardRadioBlast(GuardRadio* self) {
    Target* blast = &self->mBlast;

    TargetInit(blast, kTargetOnce | kTargetAttacks, 0, 2, &sBlastSize, &lbl_7F493220);
    TargetSetKind(blast, 0x2000000000000LL);
    TargetSetMatrixPlace(blast, &self->mBody.mObject->mMatrix, gCurrentMap);
    TargetSetDamage(blast, &self->mBlastDamage, 0, 1, 0, 0, &lbl_7F493220);
    TargetAdd(blast);
    return 0;
}

static void GuardRadioTakeHits(GuardRadio* self) {
    if (self->mTarget.mHit & 1) {
        if (self->mTarget.mKind & 0x800000004801ELL) {
            *self->mFlags |= kRadioBroken;
            GuardRadioBlast(self);
            NewRadioBurst(&self->mBody.mObject->mMatrix, self->mTarget.mDamage);
        }
        self->mTarget.mHit = 0;
        self->mTarget.mKind = 0;
    }
}

/* The current matrix is where it is; 0: it isn't to be seen. */
static s32 GuardRadioPlace(GuardRadio* self) {
    if ((self->mWearer->mObject->mFlags & 0x3000) || !(*self->mFlags & kRadioShown)) {
        self->mBody.mObject->mFlags |= 0x3000;
        self->mTarget.mFlags |= kTargetOff;
        return 0;
    }
    self->mBody.mObject->mFlags &= ~0x3000;
    if (*self->mFlags & kRadioInOtherHand) {
        TransformSet(&self->mWearer->mObject->mParts[kPartOtherHand].mMatrix);
        switch ((s32)self->mWearer->mObject->mModel->mResource) {
        case 0x1030A2:
        case 0x23E574:
            TransformMove(&sInOtherHand1);
            TransformTurnYXZ(&sInOtherHandTurn);
            break;
        case 0x26E012:
        default:
            TransformMove(&sInOtherHand2);
            TransformTurnYXZ(&sInOtherHandTurn);
            break;
        }
        self->mTarget.mOffset.y = -40.0f;
    } else if (*self->mFlags & kRadioInHand) {
        TransformSet(&self->mWearer->mObject->mParts[kPartHand].mMatrix);
        switch ((s32)self->mWearer->mObject->mModel->mResource) {
        case 0x1030A2:
        case 0x23E574:
            TransformMove(&sInHand1);
            TransformTurnYXZ(&sInHandTurn);
            break;
        case 0x26E012:
        default:
            TransformMove(&sInHand2);
            TransformTurnYXZ(&sInHandTurn);
            break;
        }
        self->mTarget.mOffset.y = -40.0f;
    } else {
        TransformSet(&self->mWearer->mObject->mParts[kPartHip].mMatrix);
        switch ((s32)self->mWearer->mObject->mModel->mResource) {
        case 0x1030A2:
        case 0x23E574:
            TransformMove(&sOnHip1);
            TransformTurnYXZ(&sOnHip1Turn);
            break;
        case 0x26E012:
        default:
            TransformMove(&sOnHip2);
            TransformTurnYXZ(&sOnHip2Turn);
            break;
        }
        self->mTarget.mOffset.y = -40.0f;
    }
    if (*self->mFlags & kRadioBroken) {
        self->mTarget.mFlags |= kTargetOff;
    } else {
        self->mTarget.mFlags &= ~kTargetOff;
    }
    return 1;
}

static void GuardRadioUpdate(GuardRadio* self) {
    if (*self->mFlags < 0) {
        ActorEnd(self);
        return;
    }
    fn_7F173C6C(&self->mBody, self->mWearer->mTextureSet);
    GuardRadioTakeHits(self);
    if (GuardRadioPlace(self)) {
        TransformToObject(self->mBody.mObject);
        TargetSetMatrix(&self->mTarget, &self->mBody.mObject->mMatrix, gCurrentMap);
    }
}

static void GuardRadioEnd(GuardRadio* self) {
    fn_7F042AAC(&self->mBody);
    if (!ActorIsEndedByOthers(self) && self->mWhole != NULL) {
        TargetRemoveParts(self->mWhole, &self->mTarget);
    }
    TargetEnd(&self->mTarget);
}

/* Only an attack that does damage counts. */
static void GuardRadioHit(Target* attack, Target* target, void* data) {
    if ((target->mHit & 1) && (attack->mFlags & 1)) {
        target->mDamage->x00_ = lbl_7F493220;
        TargetHurt(attack, target);
    }
}

static s32 GuardRadioInit(GuardRadio* self, Body* wearer, s32 name, s32* flags, Target* whole) {
    Vec4 size, offset;
    Target* target;

    self->mWearer = wearer;
    self->mFlags = flags;
    fn_7F04272C(&self->mBody, name, 0x12);
    if (*self->mFlags != 0) {
        TransformSet(&self->mWearer->mObject->mParts[kPartOtherHand].mMatrix);
        TransformToObject(self->mBody.mObject);
    } else {
        TransformSet(&self->mWearer->mObject->mParts[kPartRadioHangs].mMatrix);
        TransformToObject(self->mBody.mObject);
    }
    ObjectSetLighting(self->mBody.mObject, wearer->mObject->mLight);
    target = &self->mTarget;
    size.x = 40.0f;
    size.y = 92.0f;
    size.z = 17.0f;
    offset.x = 0.0f;
    offset.y = -40.0f;
    offset.z = 0.0f;
    TargetInit(target, 0x2004011, 1, 2, &size, &offset);
    TargetSetKind(target, 0);
    TargetSetDamage(target, &self->mDamage, 1, 1, 1, 1, &lbl_7F493220);
    TargetAdd(target);
    TargetSetFunc(target, GuardRadioHit, self);
    if (wearer->mObject->mFlags & 0x4000080) {
        ActorLink(self, fn_7F2D02B8(self->mBody.mObject, 0));
    }
    self->mWhole = whole;
    if (self->mWhole != NULL) {
        TargetAddParts(whole, target, 1, 0);
    }
    self->x234_ = 0;
    self->x238_ = 0;
    return 0;
}

/* r6: the wearer's target or 0; Game/Effects.h and its callers have it as a number. */
void* fn_7F176630(Body* wearer, s32 name, s32* flags, s32 r6) {
    GuardRadio* self = ActorNew(6, 0x4000, sizeof(GuardRadio), 0x40);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GuardRadioUpdate, (ActorFunc)GuardRadioEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GuardRadioInit(self, wearer, name, flags, (Target*)r6) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
