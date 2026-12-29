#include "Game/Guard.h"

#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Refraction.h"
#include "Engine/Resource.h"
#include "Game/BodyTie.h"
#include "Game/CarriedGun.h"
#include "Game/Effects.h"
#include "Game/FigureTargets.h"
#include "Game/Gear.h"
#include "Game/Ground.h"
#include "Game/Items.h"
#include "Game/MeshLag.h"
#include "Game/RainSpray.h"
#include "Game/Status.h"
#include "Game/TagNames.h"
#include "Game/Watcher.h"
#include "Game/WeaponAction.h"

/* The part of a guard that all kinds of them have: his boxes, body, gun and clothes, and what his flags (GuardActs.mFlags) do to them every
   frame. What he does is in Game/GuardActs.c and what follows it. */

/* names of models */
enum {
    kModelSnow = 0x26E012,
    kModelHazmat = 0x112BEC,
    kModelGenome = 0x656E74,
    kModel_23E574 = 0x23E574,       /* the only one with a kind of stars for x114_ & 1 */
    kModel_DC0276 = 0xDC0276,       /* has a shadow of its own, as kModelSnow */
    kGun_191D3 = 0x191D3,
    kGun_1DA73 = 0x1DA73,
    kGun_1C750 = 0x1C750,
    kGun_6174AD = 0x6174AD          /* the genome soldiers' */
};

enum { kMotions = 382 };

/* GuardWork.mAimFlags */
enum {
    kAimWide = 0x20000,          /* sLimitsWide */
    kAimLow = 0x40000,         /* sLimitsLow */
    kAimHead = 0x8000,              /* the head only (a guess) */
    kAimSlow = 0x2000,
    kAimToYaw = 0x800,
    kAimWaist = 0x4000,
    kAimAny = 0x1AF00
};


/* right, left, up, down */
static s16 sLimitsWide[4] = {0x7FF, 0x7FF, 0x7FF, 0x7FF};
static s16 sLimitsUsual[4] = {0x400, 0x400, 0x300, 0x300};
static s16 sLimitsLow[4] = {0x400, 0x400, 0x300, 0x180};
Vec4 lbl_7F479B28[8] = {{400.0f, 1000.0f, 400.0f, 0.0f}, {700.0f, 650.0f, 700.0f, 0.0f}, {1100.0f, 300.0f, 1100.0f, 0.0f},
                        {250.0f, 1000.0f, 250.0f, 0.0f}, {250.0f, 600.0f, 250.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f},
                        {50.0f, 500.0f, 50.0f, 0.0f},    {700.0f, 550.0f, 700.0f, 0.0f}};
static s16* sLimit;
static s32 sMotions[kMotions];

static void GuardSetParts(GuardWork* work, Control* control, GuardActs* acts);
static void GuardShake(GuardWork* work);

s32 fn_7F0E6D08(GuardWork* work, Control* control, Body* body, GuardActs* acts) {
    GuardHits* hits = &acts->mHits;
    Target* target = &hits->mTarget;
    Target* targets1;
    Target* targets2;
    Target* targets3;
    Target* target4;
    TargetDamage* damage1;
    TargetDamage* damage2;
    TargetDamage* damage3;
    TargetDamage* damage4;
    Target* touch;
    s32 i;
    Vec4 size;
    Vec4 offset;

    targets1 = hits->mTargets1;
    damage1 = hits->mDamage1;
    targets2 = hits->mTargets2;
    damage2 = hits->mDamage2;
    targets3 = hits->mTargets3;
    damage3 = hits->mDamage3;
    target4 = hits->mTargets4;
    damage4 = hits->mDamage4;
    size = lbl_7F479B28[0];
    TargetInit(target, 0x2000010, 1, 2, &size, &lbl_7F493220);
    TargetSetKind(target, 0);
    TargetSetDamage(target, &hits->mDamage, 1, 5, 3, 3, &lbl_7F493220);
    if (work->x110_ & 0x40000) {
        target->mFlags &= ~2;
    } else {
        TargetSetTouch(target, &hits->mTouch, (s32)control, (s32)body);
    }
    TargetAdd(target);
    for (i = 0; i < 3; i++) {
        switch (i) {
        case 0:
            size.x = 15.0f;
            size.y = 50.0f;
            size.z = 15.0f;
            offset.x = -120.0f;
            offset.y = -15.0f;
            offset.z = -100.0f;
            break;
        case 1:
            size.x = 50.0f;
            size.y = 40.0f;
            size.z = 60.0f;
            offset.x = 0.0f;
            offset.y = 190.0f;
            offset.z = 80.0f;
            break;
        case 2:
            size.x = 50.0f;
            size.y = 40.0f;
            size.z = 50.0f;
            offset.x = 0.0f;
            offset.y = 80.0f;
            offset.z = -80.0f;
            break;
        }
        TargetInit(targets1, 0x2004011, 1, 2, &size, &offset);
        TargetSetKind(targets1, 0);
        TargetSetDamage(targets1, damage1, 1, 5, 3, 3, &lbl_7F493220);
        TargetSetFunc(targets1, fn_7F0EF90C, hits);
        targets1->mFlags |= kTargetOff;
        targets1++;
        damage1++;
    }
    TargetAddParts(target, hits->mTargets1, 3, 0);
    for (i = 0; i < 3; i++) {
        switch (i) {
        case 0:
            size.x = size.z = 96.0f;
            size.y = 130.0f;
            offset.x = offset.z = 0.0f;
            offset.y = 30.0f;
            break;
        case 1:
            size.x = 50.0f;
            size.z = 165.0f;
            size.y = 65.0f;
            offset.x = 100.0f;
            offset.z = 0.0f;
            offset.y = 100.0f;
            break;
        case 2:
            size.x = 100.0f;
            size.z = 150.0f;
            size.y = 65.0f;
            offset.x = offset.z = 0.0f;
            offset.y = -150.0f;
            break;
        }
        TargetInit(targets2, 0x2004011, 1, 2, &size, &offset);
        TargetSetKind(targets2, 0);
        TargetSetDamage(targets2, damage2, 1, 5, 3, 3, &lbl_7F493220);
        TargetSetFunc(targets2, fn_7F0EF90C, hits);
        targets2++;
        damage2++;
    }
    TargetAddParts(target, hits->mTargets2, 3, 1);
    for (i = 0; i < 8; i++) {
        switch (i) {
        case 0:
        case 1:
        case 2:
        case 3:
            size.x = size.z = 75.0f;
            size.y = 150.0f;
            offset.x = offset.z = 0.0f;
            offset.y = -130.0f;
            break;
        case 4:
        case 6:
            size.x = 85.0f;
            size.z = 120.0f;
            size.y = 200.0f;
            offset.x = offset.z = -10.0f;
            offset.y = -200.0f;
            break;
        case 5:
        case 7:
            size.x = 85.0f;
            size.z = 120.0f;
            size.y = 250.0f;
            offset.x = offset.z = -20.0f;
            offset.y = -250.0f;
            break;
        }
        TargetInit(targets3, 0x2004011, 1, 2, &size, &offset);
        TargetSetKind(targets3, 0);
        TargetSetDamage(targets3, damage3, 1, 5, 3, 3, &lbl_7F493220);
        TargetSetFunc(targets3, fn_7F0EF90C, hits);
        targets3++;
        damage3++;
    }
    TargetAddParts(target, hits->mTargets3, 8, 2);
    for (i = 0; i < 1; i++) {
        size.z = size.x = 200.0f;
        size.y = 300.0f;
        offset.y = offset.x = offset.z = 0.0f;
        TargetInit(target4, 0x2004011, 1, 2, &size, &offset);
        TargetSetKind(target4, 0);
        TargetSetDamage(target4, damage4, 1, 5, 3, 3, &lbl_7F493220);
        TargetSetFunc(target4, fn_7F0EF90C, hits);
        target4++;
        damage4++;
    }
    TargetAddParts(target, hits->mTargets4, 1, 3);
    size = lbl_7F479B28[6];
    touch = &hits->mTouchBox;
    TargetInit(touch, 0x2000080, 1, 2, &size, &lbl_7F493220);
    TargetSetKind(touch, 0);
    TargetSetFunc(touch, fn_7F0EF9E8, hits);
    TargetAdd(touch);
    AimTargetSet(&work->mAim, &body->mObject->mParts[2].mMatrix, body, &control->mMap, control, 2);
    AimTargetSetTarget(&work->mAim, target);
    AimTargetAdd(&work->mAim);
    return 0;
}

s32 fn_7F0E7424(GuardWork* work, Control* control, GuardActs* acts) {
    s32 i;

    if (gState->mDifficulty < 20) {
        fn_7F0E98B0(&acts->mHits, 0, 0, 0, 0);
    } else {
        fn_7F0E98B0(&acts->mHits, 0, 5, 0, 0);
    }
    GuardSetParts(work, control, acts);
    fn_7F023FB4(control, 750.0f, 100.0f + control->mPosition.y);
    fn_7F023EA8(control);
    fn_7F1025F8(control->mMap, &control->mPosition, -1);
    for (i = 0; i < 4; i++) {
    }
    work->mVoice = work->xf0_;
    return 0;
}

static void GuardSetParts(GuardWork* work, Control* control, GuardActs* acts) {
    work->mControl = control;
    work->mActs = acts;
    work->xf4_ = 0;
}

void fn_7F0E7514(GuardWork* work, Body* body, s32 model, Control* control, Lighting* lighting) {
    s32 stars;
    void* file;

    work->mLighting = lighting;
    work->mModel = model;
    fn_7F04272C(body, model, 0x1000122);
    switch (model) {
    case kModel_23E574:
    case kModelSnow:
    case kModelGenome:
        BodyNothing(body, model, 0x10);
        break;
    }
    fn_7F042B20(body, lighting);
    work->mMotions = 0x1A8B3;
    fn_7F042C2C(body, 3, 0x1A8B3, 0x20000);
    fn_7F042B6C(body, &control->mStep);
    fn_7F042C94(body, 0, 0, 0, 0xFFFFF, 0);
    fn_7F042C94(body, 1, 0, 0, 0, 0);
    fn_7F042C94(body, 2, 0, 0, 0, 0);
    fn_7F023E5C(control, body);
    if (work->x114_ & 1) {
        ActorLink(work->mActor, fn_7F2D02B8(body->mObject, 0));
        work->x110_ |= 0x10;
        work->x110_ |= 0x1000;
    }
    if (!(work->x110_ & 0x10)) {
        ActorLink(work->mActor, work->x30_ = NewShadow(&body->mObject->mParts[16].mMatrix, &body->mObject->mParts[20].mMatrix, control, lighting,
                                                         &work->mIsShown));
    }
    if (work->x114_ & 2) {
        work->x110_ |= 0x400;
        work->x110_ |= 0x1000;
    }
    work->mFace.mStars = 0;
    if (!(work->x110_ & 0x400)) {
        work->mFace.mStars = 1;
        switch (model) {
        case kModel_23E574:
            if (work->x114_ & 1) {
                stars = 11;
            } else {
                stars = 4;
            }
            break;
        case kModelSnow:
        case kModel_DC0276:
            stars = 2;
            break;
        case kModelHazmat:
        case kModelGenome:
            stars = 6;
            break;
        }
        ActorLink(work->mActor, fn_7F3828F4(body, &work->mFace.mStars, stars));
    }
    work->mFace.x10_[0] = work->mFace.x10_[1] = 0;
    work->x12c_ = 0;
    work->x130_ = NULL;
    file = NULL;
    switch ((s32)body->mObject->mModel->mResource) {
    case kModelSnow:
        file = ResourceGet(ResourceId(0xA9E38, 'k'));
        break;
    case kModel_DC0276:
        file = ResourceGet(ResourceId(0x3CF8C9, 'k'));
        break;
    }
    if (file != NULL) {
        work->mShadow = ObjectNew(file, 0x20, 0);
        ObjectSetShadow(body->mObject, work->mShadow);
    } else {
        work->mShadow = NULL;
    }
}

void fn_7F0E785C(GuardWork* work, Body* body, Body* gun, s32 model, s32 r7) {
    work->mGunModel = model;
    work->mGun = gun;
    work->mFace.x4_ = 1;
    work->mFace.mLoads = 0;
    work->mFace.x24_ = &work->xf4_;
    work->mGunFlags |= 1;
    work->mGunFlags |= 4;
    if (work->x110_ & 0x200) {
        work->mGunFlags |= 0x40;
    }
    ActorLink(work->mActor, NewCarriedGun(body, gun, model, &work->mGunFlags, &work->mGunAction, 0));
    work->mGunFlags &= ~4;
    work->mGunFlags &= ~0x40;
    switch (work->mModel) {
    case kModelSnow:
    case kModel_DC0276:
        fn_7F13089C(work->mActor, body, gun, work->mLighting, work->mModel);
        break;
    default:
        fn_7F13062C(work->mActor, body, gun, work->mLighting);
        break;
    }
    switch (model) {
    case 0x190AB:
        break;
    case kGun_191D3:
        ActorLink(work->mActor, fn_7F207F3C(&gun->mObject->mMatrix, &work->mLight, 1, &work->mControl->mMap));
        if (!(work->x114_ & 1)) {
            ActorLink(work->mActor, fn_7F275D10(&work->mFace.x4_, body, gun, 0));
        }
        break;
    case kGun_1DA73:
        ActorLink(work->mActor, fn_7F207F3C(&gun->mObject->mMatrix, &work->mLight, 7, &work->mControl->mMap));
        ActorLink(work->mActor, fn_7F275D10(&work->mFace.x4_, body, gun, 11));
        break;
    case kGun_1C750:
        ActorLink(work->mActor, fn_7F275D10(&work->mFace.x4_, body, gun, 3));
        break;
    case kGun_6174AD:
        ActorLink(work->mActor, fn_7F207F3C(&gun->mObject->mMatrix, &work->mLight, 6, &work->mControl->mMap));
        ActorLink(work->mActor, fn_7F275D10(&work->mFace.x4_, body, gun, 1));
        break;
    case 0xEB0B98:
        break;
    }
    if (work->x110_ & 2) {
        work->mLight = 1;
    } else {
        work->mLight = 0;
    }
    work->mFace.mHolster = 0;
    if (work->x110_ & 0xA0) {
        ActorLink(work->mActor, NewHolster(body, 0x2C367E, 0x2C367D, &work->mFace.mHolster));
        work->mFace.mHolster = work->x110_ & 0x20 ? 1 : 2;
    }
    if (work->x110_ & 4) {
        ActorLink(work->mActor, fn_7F206130(body->mObject));
    }
    if (work->x110_ & 8) {
        ActorLink(work->mActor, fn_7F206A3C(body->mObject, work->mControl, work->mModel));
        work->mFace.mDust = 1;
        ActorLink(work->mActor, fn_7F1F642C(body, work->mControl, &work->mFace.mDust));
    }
    switch (work->mModel) {
    case kModelSnow:
        work->mGear = ArcticGear(work->mActor, body);
        break;
    case kModelHazmat:
    case kModelGenome:
        work->mGear = HazmatGear(work->mActor, body);
        break;
    case kModel_23E574:
        work->mGear = fn_7F130FA0(work->mActor, body);
        break;
    }
    work->xf8_ = fn_7F132E24(model);
}

void fn_7F0E7C68(GuardWork* work, Body* body, Body* magazine, s32 r6) {
    work->x3c_ = r6;
    work->mMagazine = magazine;
    if (magazine == NULL) {
        work->mFace.mLoads = 0;
    } else {
        work->mFace.mLoads = 1;
        WeaponActionInit(&work->mFace.mAction, magazine, body, 6, 0x2F, r6);
        ObjectAttach(body->mObject, magazine->mObject);
    }
}

void fn_7F0E7CDC(GuardWork* work, GuardActs* acts, Control* control, Body* body, s32 life, s32 faint, s32 r9, s32* motions) {
    s32 i;

    fn_7F0E9A50(acts, control, body);
    acts->xf88_ = &work->x110_;
    acts->xf8c_ = work->x104_;
    acts->mFiles = &work->mFiles;
    acts->mFace = &work->mFace;
    acts->mLighting = work->mLighting;
    fn_7F0E98DC(&acts->mHits, life, faint, r9);
    if (motions == NULL) {
        for (i = 0; i < kMotions; i++) {
            sMotions[i] = i;
        }
        fn_7F0E9B6C(acts, 0, sMotions);
    } else {
        fn_7F0E9B6C(acts, 0, motions);
    }
    GuardSetFunc(acts, fn_7F0EE09C);
    acts->mNumbers[0] = 0;
    fn_7F042C94(acts->mBody, 0, acts->mMotionList[0], 0, 0xFFFFFF, 0);
    if (!(work->x110_ & 0x200) && !(work->x114_ & 0x20)) {
        acts->mScars = fn_7F2D8CF0(body->mObject, work->mModel);
    }
    acts->mShake = fn_7F2D2410(control, body);
    acts->x1108_ = 0;
    if (!(work->x110_ & 0x2000)) {
        ActorLink(work->mActor, acts->mMarks = fn_7F22DD68(&body->mObject->mParts[12], &acts->mTarget, control));
    }
}

static void GuardTurnWaist(GuardWork* work) {
    GuardActs* acts = work->mActs;
    Vec4 to;
    Vec4 from;

    to = acts->mAimAt;
    if (acts->mFlags & 0x8000000) {
        to.y += 200.0f;
    }
    MatrixReadPlace(&acts->mBody->mObject->mParts[11].mMatrix, &from);
    if (work->mAimFlags & kAimWide) {
        AimEase(&from, work->mControl->mRotation.y, &to, &acts->mAimTurn);
    } else {
        AimEaseLimited(&from, work->mControl->mRotation.y, &to, &acts->mAimTurn);
    }
    BodyTurnWaist(acts->mBody, &acts->mAimTurn, work->mControl->mRotation.y, 0xF);
}

static void GuardAimAtSnake(GuardWork* work) {
    GuardActs* acts = work->mActs;

    if (gSnakeStatus & 1) {
        acts->mAimAt = lbl_80580A90;
    } else {
        MatrixReadPlace(&SnakeActorPtr->mObject->mParts[gSnakeStatus & 0x20 ? 0 : 12].mMatrix, &acts->mAimAt);
    }
}

static void GuardTurnTo(GuardWork* work) {
    GuardActs* acts = work->mActs;
    Vec4 to;
    Vec4 from;
    s32 bones;
    s32 step = 0;

    if (work->mAimFlags & kAimAny) {
        to.x = acts->mAimAt.x;
        to.y = acts->mAimAt.y;
        to.z = acts->mAimAt.z;
        from.y = acts->mBody->mObject->mParts[11].mMatrix.mRow[3].y;
        from.x = work->mControl->mPosition.x;
        from.z = work->mControl->mPosition.z;
        if (!(work->mAimFlags & 0x8600)) {
            to.y = from.y;
        }
        if (work->mAimFlags & kAimSlow) {
            step = 10;
        }
        if (work->mAimFlags & kAimWide) {
            sLimit = sLimitsWide;
        } else if (work->mAimFlags & kAimLow) {
            sLimit = sLimitsLow;
        } else {
            sLimit = sLimitsUsual;
        }
        if (work->mAimFlags & kAimToYaw) {
            AimEaseToYaw(&from, work->mControl->mRotation.y, acts->mYawBefore, acts->mAimYaw, &acts->mAimTurn, 2, step, sLimit);
        } else {
            AimEaseTo(&from, work->mControl->mRotation.y, acts->mYawBefore, &to, &acts->mAimTurn, 2, step, sLimit);
        }
        bones = 1;
        if (work->mAimFlags & 0x400) {
            bones |= 0xE;
        } else if (work->mAimFlags & kAimHead) {
            BodyTurnBone(acts->mBody, &acts->mAimTurn, 3);
            return;
        } else if (work->mAimFlags & 0x10000) {
            bones |= 0x20;
        } else {
            bones |= 0x26;
        }
        BodyTurnUpper(acts->mBody, &acts->mAimTurn, work->mControl->mRotation.y, bones, 2);
        work->mActs->xf74_ = bones;
    } else {
        Angles* turn = &acts->mAimTurn;

        if (turn->x != 0 || acts->mAimTurn.y != 0) {
            EaseAnglesBy4(turn, &gNoAngles, 2);
            BodyTurnUpper(acts->mBody, &acts->mAimTurn, work->mControl->mRotation.y, work->mActs->xf74_, 2);
        } else {
            acts->xf74_ = 0;
        }
    }
}

void fn_7F0E8234(GuardWork* work) {
    GuardActs* acts = work->mActs;

    if (!(acts->mControl->mFlags & 2)) {
        if (!(acts->mFlagsBefore & 0x100040000000ULL)) {
            if (acts->mControl->mOnGround & 1) {
                acts->mControl->mStep.y = 0.0f;
            }
            acts->mControl->mStep.y -= 16.0f;
        } else {
            acts->mControl->mStep.y = 0.0f;
        }
    } else {
        acts->mControl->mStep.y = acts->mBody->mHeight - acts->mHeightBefore;
    }
}

void fn_7F0E82D0(GuardWork* work) {
    GuardActs* acts = work->mActs;
    Body* body = acts->mBody;
    s32 hurt;

    acts->mTarget.mFlags = 0x2040213;
    if (work->x110_ & 0x40000) {
        acts->mTarget.mFlags &= ~2;
    }
    body->mMotion->mTurnedBones = 0;
    body->mFlags = 0;
    work->mAim.mFlags &= ~1;
    if (--acts->xf0a_ < 0) {
        acts->xf0a_ = 0;
    }
    hurt = 0;
    hurt += acts->xf12_[1] * 3000;
    hurt += acts->xf12_[2];
    hurt += acts->xf12_[3] * 2;
    acts->xf06_ -= hurt;
    if (acts->xf06_ < 0) {
        acts->xf06_ = -1;
    }
    if (gState->mDifficulty < 20) {
        hurt = 0;
        hurt += acts->xf12_[5] * 3000;
        hurt += acts->xf12_[6] * 3000;
        hurt += acts->xf12_[7] * 3000;
    } else if (gState->mDifficulty < 30) {
        hurt = 0;
        hurt += acts->xf12_[5] * 3000;
        hurt += acts->xf12_[6] * 3;
        hurt += acts->xf12_[7] * 6;
    } else {
        hurt = 0;
        hurt += acts->xf12_[5] * 3000;
        hurt += acts->xf12_[6] * 2;
        hurt += acts->xf12_[7] * 4;
    }
    acts->mWake -= hurt;
    if (acts->mWake < 0) {
        acts->mWake = -1;
    }
}

void fn_7F0E8418(GuardWork* work) {
    GuardActs* acts = work->mActs;
    s32 turn;
    u64 flags;

    if (acts->mFlags & 0x100000000000ULL) {
        return;
    }
    work->mAim.mFlags &= ~8;
    if (acts->mFlags & 0x4000) {
        acts->mTarget.mFlags = 0x2040113;
        if (work->x110_ & 0x40000) {
            acts->mTarget.mFlags &= ~2;
        }
        if (acts->xfda_ == 2) {
            fn_7F0E9B2C(acts, 2);
            GameStatus(0x80000000);
            if (acts->mSleepTime < 3600 && acts->xfdc_ != 1) {
                acts->mFace->mMarks = 0x80000800;
                acts->xfdc_ = 1;
                fn_7F22DA88(acts->mMarks, acts->mFace->mMarks);
            } else if (acts->mSleepTime >= 3600 && acts->mSleepTime < 7200 && acts->xfdc_ != 2) {
                acts->mFace->mMarks = 0x80000801;
                acts->xfdc_ = 2;
                fn_7F22DA88(acts->mMarks, acts->mFace->mMarks);
            } else if (acts->mSleepTime >= 7200 && acts->mSleepTime < 10800 && acts->xfdc_ != 3) {
                acts->mFace->mMarks = 0x80000802;
                acts->xfdc_ = 3;
                fn_7F22DA88(acts->mMarks, acts->mFace->mMarks);
            } else if (acts->mSleepTime >= 10800 && acts->xfdc_ != 4) {
                acts->mFace->mMarks = 0x80000803;
                acts->xfdc_ = 4;
                fn_7F22DA88(acts->mMarks, acts->mFace->mMarks);
            }
        }
    }
    acts->mTarget.mSide = acts->mFlags & 0x80000000000ULL ? 1 : 2;
    if (acts->mFlags & 0x1000080000004ULL) {
        acts->mBody->mObject->mFlags &= ~0x1000000;
        work->mFace.mDust = 0;
        fn_7F129620(&work->mControl->mPosition);
    } else {
        if (work->x110_ & 0x4000) {
            if (work->x110_ & 0x80000000) {
                acts->mBody->mObject->mFlags |= 0x1000000;
            } else {
                acts->mBody->mObject->mFlags &= ~0x1000000;
            }
        } else {
            acts->mBody->mObject->mFlags |= 0x1000000;
        }
        work->mFace.mDust = 1;
    }
    if (acts->mFlags & 0x400000) {
        acts->mControl->mFlags |= 2;
    } else {
        acts->mControl->mFlags &= ~2;
    }
    if (acts->mFlags & 0x800000) {
        acts->mControl->mFlags |= 1;
    } else {
        acts->mControl->mFlags &= ~1;
    }
    flags = acts->mFlags;
    if (work->mAimFlags & kAimWaist) {
        GuardTurnWaist(work);
    } else if (flags & 0x100) {
        GuardAimAtSnake(work);
        GuardTurnWaist(work);
    } else {
        GuardTurnTo(work);
    }
    if (acts->mJerk > 0) {
        fn_7F0EB99C(acts);
    }
    if (acts->mFlags & 0x400) {
        work->mAim.mFlags |= kAimTargetNotNearest;
    }
    if (acts->mFlags & 0x800) {
        fn_7F0B1F08(&acts->mTarget, kTargetOff);
    }
    if (acts->mFlags & 0x1200000000804ULL) {
        acts->mTouchBox.mFlags |= kTargetOff;
    } else {
        acts->mTouchBox.mFlags &= ~kTargetOff;
    }
    if (acts->mFlags & 0x1000000000ULL) {
        work->x12c_ = 1;
    } else {
        work->x12c_ = 0;
    }
    if (work->mFace.mLoads) {
        acts->mFlags |= 0x80000;
    }
    if (acts->xf0c_ & 1) {
        acts->mFlags |= 0x80000;
    }
    if (acts->mFlags & 0x80000) {
        work->mGunFlags |= 4;
    } else {
        work->mGunFlags &= ~4;
    }
    if (acts->mFlags & 0x50000000) {
        acts->mBody->mObject->mFlags |= 0x3000;
        fn_7F173808(acts->mBody->mShadow, 0x300);
        work->mGun->mObject->mFlags |= 0x3000;
        work->mIsShown = 0;
        work->mLight = 0;
    } else {
        acts->mBody->mObject->mFlags &= ~0x3000;
        fn_7F1737F0(acts->mBody->mShadow, 0x300);
        work->mGun->mObject->mFlags &= ~0x3000;
        work->mIsShown = acts->mFlags & 0x4000 ? 0 : 1;
        if (work->x110_ & 2) {
            if (acts->mFlags & 0x80000) {
                work->mLight = 0;
            } else if (acts->mFlags & 0x200000) {
                work->mLight = 0;
            } else if (acts->mFlags & 0x10000000000ULL) {
                work->mLight = 2;
            } else {
                work->mLight = 1;
            }
        } else if (work->mAimFlags & 0x20) {
            work->mLight = 1;
        } else {
            work->mLight = 0;
        }
    }
    turn = acts->mBody->mMotion->x5c_;
    if (turn != 0) {
        acts->mControl->mRotation.y += turn;
        acts->mControl->mRotation.y &= 0xFFF;
        acts->mControl->mTurn.y = acts->mControl->mRotation.y;
        if (turn > 0x400 || turn < -0x400) {
            acts->mControl->mRotation.x = acts->mControl->mTurn.x = -acts->mControl->mTurn.x;
        }
        acts->mBody->mMotion->x5c_ = 0;
    }
    if (acts->mFlags & 0x20000000000000ULL) {
        acts->mControl->x40_ = 100;
    } else if (acts->mFlags & 0x40000000000000ULL) {
        acts->mControl->x40_ = 200;
    } else if (acts->mFlags & 0x800000000000000ULL) {
        acts->mControl->x40_ = 250;
    } else {
        acts->mControl->x40_ = 400;
    }
    if (acts->mTouchFlags & 0x400ULL) {
        fn_7F02407C(acts->mControl, 195.0f);
    }
    if (work->x114_ & 1) {
        if (SnakeItemInUse() == 13) {
            RefractionRemove(acts->mBody->mObject);
        } else {
            GXColor color = {10, 15, 10, 255};

            RefractionAdd(acts->mBody->mObject, color, 2);
        }
    }
}

void fn_7F0E8C5C(GuardWork* work) {
    GuardActs* acts = work->mActs;

    if (acts->mFlags & 0x100000000000ULL || work->x110_ & 1) {
        work->mControl->mMessageCount = MessagesFor(work->mControl->mName, &work->mControl->mMessages);
        return;
    }
    acts->mHeightBefore = acts->mBody->mHeight;
    fn_7F04291C(acts->mBody);
    work->mControl->mHeight = acts->mBody->mHeight;
    fn_7F0EA838(acts);
    fn_7F023170(work->mControl);
    fn_7F0429C4(work->mActs->mBody);
    GuardShake(work);
    if (work->mActs->mBody->mShadow != NULL) {
        LightsAt(&work->mControl->mPosition, work->mLighting, (LightSources*)&work->mActs->mBody->mShadow->x5c_[4]);
    } else {
        LightsAt(&work->mControl->mPosition, work->mLighting, &work->mActs->mBody->mObject->mLights);
    }
    if (work->x130_ != NULL) {
        MeshLagsUpdate(work->x130_, work->x12c_);
    }
    if (work->mFace.mLoads) {
        work->mMagazine->mObject->mFlags &= ~0x3000;
        acts->mFace->mAction.mFlags &= ~0x800;
        WeaponActionUpdate(&work->mFace.mAction);
        fn_7F173C6C(work->mMagazine, work->mActs->mBody->mTextureSet);
    } else if (work->x3c_) {
        work->mMagazine->mObject->mFlags |= 0x3000;
    }
    MotionSetSounds(work->mActs->mBody->mMotion, gCurrentMap, work->xcc_ % 4 + 1, (work->mControl->mGroundKinds[0] & 0xF0000000) >> 28, 0);
}

void fn_7F0E8E28(GuardWork* work) {
    work->xec_ = 0;
    if (work->x110_ & 1) {
        return;
    }
    if (work->mActs->mFlags & 0x100000000000ULL) {
        return;
    }
}

void fn_7F0E8E64(GuardWork* work) {
    GuardActs* acts = work->mActs;
    GuardHits* hits = &acts->mHits;
    Body* body = acts->mBody;
    Control* control = acts->mControl;

    work->x10c_ = 0;
    if (work->x110_ & 1) {
        return;
    }
    if (work->mActs->mFlags & 0x100000000000ULL) {
        return;
    }
    gCurrentMap = control->mMapBit;
    TargetSetPlace(&hits->mTarget, &control->mPosition, gCurrentMap);
    TargetSetPlace(&hits->mTouchBox, &control->mPosition, gCurrentMap);
    TargetSetMatrix(&hits->mTargets1[0], &body->mObject->mParts[0].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets1[1], &body->mObject->mParts[12].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets1[2], &body->mObject->mParts[12].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets2[0], &body->mObject->mParts[12].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets2[1], &body->mObject->mParts[2].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets2[2], &body->mObject->mParts[0].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets3[0], &body->mObject->mParts[4].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets3[1], &body->mObject->mParts[5].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets3[2], &body->mObject->mParts[8].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets3[3], &body->mObject->mParts[9].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets3[4], &body->mObject->mParts[13].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets3[5], &body->mObject->mParts[14].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets3[6], &body->mObject->mParts[17].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets3[7], &body->mObject->mParts[18].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets4[0], &body->mObject->mParts[2].mMatrix, gCurrentMap);
    acts->mYawBefore = acts->mControl->mRotation.y;
}

static void GuardShake(GuardWork* work) {
    GuardActs* acts = work->mActs;

    if (acts->mFlags & 0x8000) {
        fn_7F2D2900(acts->mShake, 0);
    } else if (acts->mFlags & 0x20000) {
        fn_7F2D2900(acts->mShake, 1);
    } else if (acts->mFlags & 0x10000) {
        fn_7F2D2900(acts->mShake, 2);
    } else {
        fn_7F2D2900(acts->mShake, -1);
    }
    if (acts->mFlags & 0x4000000) {
        if (acts->mHitPart == 2 || acts->mHitPart == 12 || acts->mHitPart == 0 || acts->mHitPart == 1) {
            fn_7F2D2D64(acts->mShake, -1);
        } else {
            fn_7F2D2D64(acts->mShake, acts->mHitPart);
        }
    }
    fn_7F2D1DE0(acts->mShake);
}

void fn_7F0E91E0(GuardWork* work) {
    if (work->xe4_ != NULL) {
        TagNameEnd(work->xe4_);
    }
    if (work->x130_ != NULL) {
        MeshLagsFree(work->x130_);
    }
    if (work->mMagazine != NULL) {
        ObjectDetach(work->mActs->mBody->mObject, work->mMagazine->mObject);
        fn_7F042AAC(work->mMagazine);
    }
    fn_7F2D23E8(work->mActs->mShake);
    if (!ActorIsEndedByLevel(work->mActor) && work->mActs->mScars != NULL) {
        ActorEndNow(work->mActs->mScars);
    }
    fn_7F2F6F10(work->mActs->mBody);
    AimTargetRemove(&work->mAim);
    fn_7F023E10(work->mControl);
    fn_7F042AAC(work->mActs->mBody);
    TargetEnd(&work->mActs->mTarget);
    TargetEnd(&work->mActs->mTouchBox);
    if (work->mHair != NULL) {
        BodyTieFree(work->mHair);
        work->mHair = NULL;
    }
}

void fn_7F0E92D8(GuardWork* work, Control* control, s32 name) {
    fn_7F022FB4(control, name, 0, 0);
    control->x38_[0] = 750.0f;
    control->mHeight = 1049.0f;
    fn_7F023F7C(control, 1200, 450, 500);
    fn_7F023FEC(control);
    fn_7F024034(control);
    fn_7F023FDC(control);
    fn_7F023FCC(control);
    control->x9c_ |= 0x20;
    control->mFlags |= 4;
    control->xb4_ |= 0x2000000;
    fn_7F024060(control, 4);
    work->mControl = control;
}

void fn_7F0E93A0(GuardWork* work, s32 motions, s32 r5) {
    work->mMotions = motions;
    work->x48_ = r5;
}

/* Which of GuardHits.xf1a_ counts for a part: order is its group's, see fn_7F0E6D08. */
static s32 GuardGroupOf(s32 order, s32 number) {
    if (order == 1) {
        return number != 0;
    }
    return order == 2 ? 2 : 1;
}

/* GuardHits.xef8_ says what it was; 0: nothing */
static s32 GuardFindHit(GuardWork* work) {
    Target* whole = &work->mActs->mTarget;
    TargetParts* parts;
    Target* target;
    s32 order, count, left, group;

    for (order = 1; order < 4; order++) {
        parts = TargetPartsFind(whole, order);
        if (parts != NULL && !(parts->mFlags & kTargetOff)) {
            count = parts->mCount;
            target = parts->mTargets;
            left = count;
            while (--left >= 0) {
                if (target->mHit & 1) {
                    group = GuardGroupOf(order, count - 1 - left);
                    if (target->mKind & 0x800000004801CULL && work->mActs->xf1a_[group] > 0) {
                        return 0;
                    }
                    if (target->mKind & 0x2080000000002ULL) {
                        return 0;
                    }
                    if (target->mKind & 0x203E0) {
                        work->mActs->xef8_ = 4;
                    } else {
                        work->mActs->xef8_ = 1;
                    }
                    return 1;
                }
                target++;
            }
        }
    }
    if (whole->mHit & 1) {
        if (whole->mKind & 0x2080000000002ULL) {
            return 0;
        }
        if (whole->mKind & 0x800000004801CULL && work->mActs->xf1a_[1] > 0) {
            return 0;
        }
        if (whole->mKind & 0x10000000000000ULL) {
            work->mActs->xef8_ = 7;
        } else if (whole->mKind & 0x480000000000000ULL) {
            work->mActs->xef8_ = 9;
        } else {
            work->mActs->xef8_ = 1;
        }
        return 1;
    }
    if (work->mActs->mFlags & 0x800000000000ULL) {
        work->mActs->xef8_ = 4;
        return 1;
    }
    if (work->mActs->mTouch.mOther != NULL) {
        if (work->mActs->mTouch.xc_ & 0x1000) {
            work->mActs->xef8_ = 6;
            return 1;
        }
        if (work->mActs->mTouch.xc_ & 0x8000) {
            work->mActs->xef8_ = 5;
            return 1;
        }
    }
    if (work->mActs->mFlags & 0x400000000ULL) {
        work->mActs->xef8_ = 3;
        return 1;
    }
    if (work->mActs->mFlags & 0x400000000000ULL) {
        work->mActs->xef8_ = 8;
        return 1;
    }
    if (work->mActs->mTouchFlags & 0x100ULL) {
        work->mActs->xef8_ = 10;
        return 1;
    }
    if (work->mActs->mTouchBox.mHit & 0x80) {
        work->mActs->xef8_ = 1;
        return 1;
    }
    return 0;
}

static s32 GuardFindNothing(GuardWork* work) {
    return 0;
}

s32 fn_7F0E9788(GuardWork* work) {
    if (GuardFindHit(work)) {
        return 1;
    }
    return GuardFindNothing(work) != 0;
}

static void GuardPose(GuardWork* work) {
    fn_7F04291C(work->mActs->mBody);
    work->mControl->mHeight = work->mActs->mBody->mHeight;
    fn_7F023170(work->mControl);
    fn_7F0429C4(work->mActs->mBody);
    if (work->mActs->mBody->mShadow != NULL) {
        LightsAt(&work->mControl->mPosition, work->mLighting, (LightSources*)&work->mActs->mBody->mShadow->x5c_[4]);
    } else {
        LightsAt(&work->mControl->mPosition, work->mLighting, &work->mActs->mBody->mObject->mLights);
    }
}

void fn_7F0E986C(GuardWork* work) {
    GuardPose(work);
    GunPlace(work->mActs->mBody, work->mGun, work->mGunFlags, work->mGunModel);
}

void fn_7F0E98B0(GuardHits* hits, s8 a, s8 b, s8 c, s8 d) {
    hits->xf1a_[0] = a;
    hits->xf1e_[0] = a;
    hits->xf1a_[1] = b;
    hits->xf1e_[1] = b;
    hits->xf1a_[2] = c;
    hits->xf1e_[2] = c;
    hits->xf1a_[3] = d;
    hits->xf1e_[3] = d;
}
