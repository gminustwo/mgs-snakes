#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Light.h"
#include "Engine/Math.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/Object.h"
#include "Engine/Pad.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/BoxWatch.h"
#include "Game/Bullet.h"
#include "Game/BloodFall.h"
#include "Game/Camera.h"
#include "Game/CameraWork.h"
#include "Game/ChannelTextures.h"
#include "Game/Effects.h"
#include "Game/FeetOnGround.h"
#include "Game/FirstPersonArms.h"
#include "Game/GameTask.h"
#include "Game/Gear.h"
#include "Game/Ground.h"
#include "Game/HudFlags.h"
#include "Game/ItemPanels.h"
#include "Game/Items.h"
#include "Game/JeepSnake.h"
#include "Game/LifeBar.h"
#include "Game/MerylAlly.h"
#include "Game/MeshLag.h"
#include "Game/Nikita.h"
#include "Game/QuickChange.h"
#include "Game/ScopeShade.h"
#include "Game/ScriptEvents.h"
#include "Game/Snake.h"
#include "Game/SnakeActor.h"
#include "Game/SnakeBlur.h"
#include "Game/SnakeHands.h"
#include "Game/SnakeLook.h"
#include "Game/SnakeOrder.h"
#include "Game/SnakeReset.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/StatusSet.h"
#include "Game/TextWindow.h"
#include "Game/Walls.h"
#include "Game/WeaponUse.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"
#include "Sound/Voice.h"

/* Snake's actor: how it is made, its frame and its end. It comes after all that he does (Game/SnakeState.c to Game/SnakeLands.c), which was one file with
 * this one. */

enum { kChest = 11, kLeftFoot = 16, kRightFoot = 20, kSnakeBones = 21 };    /* parts of his body (guesses) */
enum { kHidden = 0x3000 };                          /* Object.mFlags: in both views */
enum { kRation = 1, kStealth = 8, kBox1 = 16, kBox2 = 22, kBox3 = 23, kSensor = 25 };        /* of gItemNames */

#define kSnakeName 0x9B1527
#define kSnakeModel 0x461DF8


static s32 RationLife(void);
static void fn_7F2B88A0(void);

/* Others reach these parts of him through pointers. */
#define SHARE_POINTERS(self) \
    { \
        SnakeActor* snake = lbl_80580B64; \
        lbl_8058077C = (self)->mView; \
        lbl_805808DC = (SnakeMotions*)&snake->mMotions; \
        lbl_805808D8 = (SnakeWork*)&snake->x420_; \
        lbl_805808D4 = &snake->mLimits; \
    }

static void SnakeUpdateLife(SnakeActor* self) {
    s32 before = gState->mLife;

    if (SnakeSharedHas(0x3010000000000LL) || GameStatus(0x78000000)) {
        if (lbl_8058093C < 0) {
            lbl_8058093C = 0;
        }
        if (lbl_80580940 < 0) {
            lbl_80580940 = 0;
        }
    }
    if (SnakeSharedHas(0x80000000000000LL)) {
        if (lbl_8058093C > 0) {
            lbl_8058093C = 0;
        }
        if (lbl_80580940 > 0) {
            lbl_80580940 = 0;
        }
    }
    if (!SnakeSharedHas(0x8000)) {
        self->mDamage.mLife += lbl_8058093C;
        if (lbl_80580940 != 0 && self->mDamage.mLife + lbl_80580940 > 0) {
            self->mDamage.mLife += lbl_80580940;
        }
        if (!fn_7F19C688() && !SnakeOwnHas(0x10000) && !SnakeSharedHas(0x80000000000000LL) && self->mDamage.mLife <= 0 && self->mItem == kRation
            && ItemCount(kRation) > 0) {
            self->mDamage.mLife = RationLife();
            ItemUse(kRation, 1);
            SoundPlay(0x20, 0x3F, 0xC);
            if (++gState->x15b8_[0] > 30000) {
                gState->x15b8_[0] = 30000;
            }
            SnakeSharedClear(0x1000000);
        }
    }
    if (lbl_8058093C < 0) {
        gState->x16e_ -= lbl_8058093C;
    }
    if (lbl_80580940 < 0) {
        gState->x16e_ -= lbl_80580940;
    }
    lbl_8058093C = 0;
    lbl_80580940 = 0;
    if (self->mDamage.mLife > gState->mMaxLife) {
        self->mDamage.mLife = gState->mMaxLife;
    }
    if (self->mDamage.mLife < 0) {
        self->mDamage.mLife = 0;
    }
    gState->mLife = self->mDamage.mLife;
    self->mLifeBar.mLife = gState->mLife;
    if (self->mDamage.mLife <= 0) {
        if (!(self->mTarget.mHit & 1) && !SnakeSharedHas(0x8000)) {
            if (SnakeWeaponFlags(self) & 0x40) {
                SnakePutWeaponAway(self);
            }
            if (SnakeItemFlags(self) & 0xC) {
                SnakePutItemAway(self);
            }
            SnakeEyesOff(self);
            SnakeLeanReset(self);
            fn_7F293FD0(self);
            self->mControl.mFlags &= ~0x110;
            SnakeLetGo(self);
            SnakeBeginUpperAct(self, NULL);
            SnakeArmsMotion(self, 0);
            TargetForget(&self->mTarget);
            self->mWeaponState = 3;
            if (gNikitaState[self->mView] == 1) {
                gNikitaState[self->mView] = 3;
            }
            SnakeSetUnhurt(self, 0);
            if (!SnakeSharedHas(0x1000)) {
                SnakeEndAct* end = lbl_80580AC8;
                SnakeAct act = SnakeDieAct;

                for (; end != NULL; end = end->mNext) {
                    if (end->mAsk == NULL || end->mAsk(self)) {
                        act = end->mAct;
                        break;
                    }
                }
                if (act == SnakeDieAct) {
                    SnakeSetMotionFile(self, self->xf80_);
                    SnakeSound(0x1A, &self->mControl.mPosition, 1);
                }
                SnakeBeginAct(self, act);
            } else {
                SnakeSound(0x1A, &self->mControl.mPosition, 1);
            }
        }
        SnakeSharedSet(0x8000);
        if (!PlayHasStopped()) {
            SoundCommandNow(0x1FFFF0C);
            ScriptEventCall(7);
            PlayOver(self);
        }
    }
    if (PlayHasStopped()) {
        fn_7F290FF0(self);
        if (!SnakeSharedHas(0x8000)) {
            if (SnakeWeaponFlags(self) & 0x40) {
                SnakePutWeaponAway(self);
                SnakeBeginAct(self, lbl_7F485D9C[self->xf40_]);
            }
            if (SnakeItemFlags(self) & 4) {
                SnakePutItemAway(self);
                SnakeBeginAct(self, lbl_7F485D9C[self->xf40_]);
            }
        }
    }
    if (before == gState->mLife && gState->mLife > gState->mMaxLife / 3 && lbl_805803E4 == 1 && !SnakeStatus(0, 0x8000000002000000LL)) {
        if (++self->xf84_ >= 500) {
            lbl_805803E0 = 3;
        }
    } else {
        fn_7F2BB28C();
    }
    if (HudFlagsGet(0x300)) {
        self->xf84_ = 0;
    }
}

/* What a ration gives. */
static s32 RationLife(void) {
    if (gState->mDifficulty == 10) {
        return gState->mMaxLife;
    }
    return gState->mMaxLife / 2;
}

/* Every act is told a time that goes up by 5 a frame, and how many frames it has gone on; those that exist look at the first one only. */
typedef void (*SnakeTimedAct)(SnakeActor* self, s32 time, s32 frames);

static void SnakeActs(SnakeActor* self) {
    SnakeAct act;

    if (GameStatus(0x40000000)) {
        SnakeSharedClear(0x400000000000LL);
    }
    fn_7F295468(self);
    self->xf50_ = 1;
    if (SnakeOwnHas(0x4000000000LL)) {
        if (self->mDamage.mLife > 0) {
            Object* object = self->mBody.mObject;

            fn_7F1E50F0(&object->mParts[kChest].mMatrix, &object->mParts[kChest].mMatrix.mRow[3], &lbl_80580B64->mHitWay, 0, 0);
        } else {
            Vec4 way = {10.0f, 0.0f, 0.0f, 0.0f};

            if (!SnakeSharedHas(1)) {
                Object* object;

                TransformSet(&self->mBody.mObject->mMatrix);
                TransformDirections(&way, &way, 1);
                object = self->mBody.mObject;
                fn_7F1E50F0(&object->mParts[kChest].mMatrix, &object->mParts[kChest].mMatrix.mRow[3], &way, 1, 0);
            }
        }
    }
    self->mWeaponState = 0;
    self->x9e0_ = 0;
    self->mBody.mMotion->mStepLayer = 0;
    lbl_80580A14 = 0;
    SnakeAskTriggers(self);
    fn_7F29A888(self);
    fn_7F292FF0(self);
    fn_7F293A8C(self);
    gWeaponsBarred = 0;
    gItemsBarred = 0;
    gWeaponFlagsBarred = 0;
    gItemFlagsBarred = 0;
    SnakeOwnClear(0x2000FFFFFFFFFFLL);
    SnakeOwnClear2(0x1380);
    if (SnakeSharedHas(2)) {
        SnakeOwnSet(0x2000);
    }
    SnakeInJeep();
    SnakeStatusClear(0x77018CB46020800LL, 0x8000000000044D21LL);
    if (SnakeStatus(0, 0x8000000000000004LL)) {
        fn_7F07AA5C(0x6000000, 0);
        SnakeStatusClear(0, 0x8000000000000004LL);
    }
    if (SnakeStatus(0, 0x8000000000000008LL)) {
        SnakeOwnSet(0x2000000);
        SnakeStatusClear(0, 0x8000000000000008LL);
    }
    fn_7F290FF0(self);
    lbl_80580A8C = 0;
    lbl_80580A90 = self->mControl.mPosition;
    lbl_80580A90.y = self->mControl.x38_[1] + lbl_7F485D64[self->xf40_];
    fn_7F296240(self);
    fn_7F296DD4(self);
    self->mWallMaterial = -1;
    self->xb68_ = WallMaterial(self->xf48_);
    self->xf68_ = 0;
    self->xfe8_ = 0;
    lbl_805809B8 = self->mBody.mObject;
    lbl_805809B4 = self;
    if (SnakeSharedHas(0x20000000000LL) || !GameStatus(0x40000000) && (gPads[self->mView].mFlags & (kPadOffInPause | kPadOffByScript | kPadOff))) {
        if ((gState->mFlags & 0x8000) && SnakeSharedHas(1) && !(SnakeWeaponFlags(self) & 0x40) && !(SnakeItemFlags(self) & 4)) {
            SnakeEyesOff(self);
            self->mLook.x = self->mSlope;
        }
        self->mPad = &lbl_805808F8;
    } else {
        self->mPad = &gPads[self->mView];
    }
    if (self->mPad->mPressed != 0) {
        SnakeSharedClear(0x400000000LL);
        if (self->mPad->mPressed & kPadR1) {
            SnakeOwnSet(0x8000000000000LL);
        }
    }
    fn_7F29C47C(self);
    SnakeSharedClear(0x4000000044000LL);
    fn_7F2940F8(self);
    {
        s32 time = self->mActTime;

        self->mActTime += 5;
        self->xa4c_ = self->xa50_;
        ((SnakeTimedAct)self->mAct)(self, time, self->xa50_++);
    }
    SnakeOwnClear(0x80000000000LL);
    if (SnakeOwnHas(0x200000000000LL) && FirstPersonPitch[0].x == self->mLook.x && self->mControl.mTurn.y == self->mControl.mRotation.y) {
        SnakeOwnClear(0x200000000000LL);
    }
    fn_7F2965CC(self);
    SnakeChangeWeapon(self);
    SnakeChangeItem(self);
    SnakeOwnClear2(0x32);
    act = self->mUpperAct;
    if (act != NULL) {
        s32 time = self->xa5c_;

        self->xa5c_ += 5;
        self->xa60_ = self->xa64_;
        ((SnakeTimedAct)act)(self, time, self->xa64_++);
    }
    fn_7F298A9C(self);
    SnakeQuickReload(self);
    self->mControl.x40_ = EaseBy4(self->mControl.x40_, self->xf44_);
    /* the frame of the first person: a message tells what it does */
    if (SnakeSharedHas(2) || fn_7F03C214(gSnakeControl, 0x9D83F9)) {
        if (SnakeOwnHas2(0x100)) {
            NewScopeShade(1, 0);
        } else {
            NewScopeShade(0, 0);
            if (gState->x15b0_ == 1) {
                Message message;
                s32 word;

                message.mTo = 0xA54FB7;
                message.mWordCount = 1;
                message.mWords = &word;
                message.mWords[0] = GameStatus(0x8000000) ? 3 : 2;
                MessageSend(&message);
            }
        }
    } else if (SnakeOwnHas2(0x80)) {
        NewScopeShade(0, 0);
    } else {
        NewScopeShade(1, 0);
        if (gState->x15b0_ == 1) {
            Message message;
            s32 word;

            message.mTo = 0xA54FB7;
            message.mWordCount = 1;
            message.mWords = &word;
            message.mWords[0] = 3;
            MessageSend(&message);
        }
    }
    if (SnakeSharedHas(0x1000000)) {
        if (gState->mLife >= gState->mMaxLife / 3) {
            SnakeSharedClear(0x1000000);
        } else {
            if (++self->xf76_ >= 20) {
                if (!SnakeSharedHas(0x200000000000LL) && !JeepSnakeIsThere()) {
                    s32 place = SnakeStatus(0x20008000000002LL, 0) ? -1 : self->mControl.mPlace;
                    Vec4 at = self->mControl.mPosition;

                    fn_7F1E33AC(&at, 2000, 0, place);
                }
                self->xf76_ = 0;
            }
            self->x2c6_ |= 0x10;
            if (self->mItem == kStealth) {
                fn_7F07AA5C(0, 0x8000000000040000LL);
            }
        }
    } else if (lbl_80580778 != 0 && --lbl_80580778 == 1) {
        lbl_80580778 = 0;
        self->x2c6_ |= 0x10;
    } else {
        self->x2c6_ &= ~0x10;
    }
    fn_7F2950F4(self);
    fn_7F2950F0(self);
    SnakeMoveTarget(self);
    if (self->xf4e_ > 0) {
        self->xf4e_--;
    }
    if (self->xf4e_ <= 0 && !SnakeSharedHas(0x3640) && self->xf40_ != 2 && !SnakeOwnHas(0x1000000)) {
        TargetSetPlace(&self->mTouched, &self->mControl.mPosition, gCurrentMap);
        TargetAdd(&self->mTouched);
    }
    RadarSetCenter(&lbl_80580A90);
    if (SnakeSharedHas(1)) {
        fn_7F041A9C(&self->mMark, self->mLook.y, 0x300, 6000.0f, 0);
    } else {
        fn_7F041A9C(&self->mMark, self->mControl.mRotation.y, 0x300, 6000.0f, 0);
    }
    lbl_80580B20 = self->mControl.mPlace;
    lbl_80580AA8 = self->mControl.mMapBit;
    gSnakePosition = self->mControl.mPosition;
    gState->mPlace[0] = self->mControl.mPosition.x;
    gState->mPlace[1] = self->mControl.mPosition.y;
    gState->mPlace[2] = self->mControl.mPosition.z;
    gState->mFacing = self->mControl.mRotation.y & 0xFFF;
    gState->x11a_ = self->mLowMotion;
    gState->x126_ = SnakeSharedHas(2) ? 3 : self->xf40_;
    lbl_7F4860C4[0] = lbl_7F4860C4[1] = 0;
    lbl_7F4860CC[0] = lbl_7F4860CC[1] = 0;
    lbl_7F4860D4 = lbl_7F4860D8 = -1;
    lbl_7F4860DC = -1.0f;
    ChannelSetMaps(0, lbl_80580AA8);
    if (self->mItem == kSensor) {
        GameStatusSet(0x1000);
    } else {
        GameStatusClear(0x1000);
    }
    if (SnakeSharedHas(0x20)) {
        fn_7F290C50(16);
        fn_7F290C50(12);
    }
    SnakeSharedClear(0x400000000000LL);
    SnakeStatusClear(0, 0x8000000000020000LL);
    lbl_805809BC = 0.0f;
    fn_7F2B88A0();
    if ((self->mBody.mObject->mFlags & kHidden) || (self->mControl.mGroundKinds[0] & 0x8000) || self->mBody.mHeight < 300.0f
        || SnakeSharedHas(0x4000000000000000LL) || SnakeOwnHas(0x40000000000LL)) {
        self->xf50_ = 0;
    }
}

static void fn_7F2B88A0(void) {
    if (!SnakeStatus(0x800000000000000LL, 0) && SnakeStatus(0, 0x8000000000800000LL)) {
        gState->x130_++;
    }
    SnakeStatusClear(0, 0x8000000000000080LL);          /* another bit than the one above: a mistake of the game (a guess) */
}

#define IS_IN(name) fn_7F03C214(&self->mControl, name)

static void SnakeUpdate(SnakeActor* self) {
    f32 height;

    if (SnakeSharedHas(0x10000000)) {
        return;
    }
    if (SnakeOwnHas(0x400000000000000LL)) {
        self->mBody.mObject->mFlags &= ~0x1000;
        SnakeOwnClear(0x400000000000000LL);
    }
    /* the first person's view is over: what was hidden is seen again */
    if (SnakeOwnHas2(4)) {
        self->mBody.mObject->mFlags |= 0x1000;
        self->x9c0_ = lbl_80580B5C;
        SnakeOwnClear2(4);
    }
    if (SnakeOwnHas2(0x40)) {
        ObjectHideInView(self->mBody.mObject, 0);
        SnakeOwnClear2(0x40);
    }
    if (SnakeOwnHas2(8)) {
        self->xac4_ &= ~1;
        SnakeOwnClear2(8);
    }
    lbl_80580AA4 = self->mView;
    SHARE_POINTERS(self)
    SnakeUpdateLife(self);
    SnakeSharedHas(0x8000);
    fn_7F29A564(self);
    height = self->mBody.mHeight;
    if (!SnakeOwnHas(0x800000000000LL) && !(self->mBody.mMotion->mLayers[0].mFlags & 2)) {
        VibrationControlUpdate(&self->mVibration);
    }
    if (SnakeOwnHas(0x20000000000000LL) && self->mHighMotion >= 0) {
        self->mBody.mMotion->mStepLayer = 1;
    }
    fn_7F04291C(&self->mBody);
    if (SnakeOwnHas(0x10000000000LL)) {
        s32 layer = self->mBody.mMotion->mStepLayer;

        self->mBody.mHeight = self->mBody.mMotion->mHeight = self->mBody.mMotion->x44_ = self->mBody.mMotion->mLayers[layer].x3c_[3];
        self->mBody.mMotion->x50_ = self->mBody.mMotion->x4c_ = self->mBody.mMotion->mLayers[layer].x44_[3];
        SnakeOwnClear(0x10000000000LL);
    }
    if (!SnakeOwnHas(0x80000)) {
        self->mControl.mHeight = self->mBody.mHeight;
    }
    if (SnakeOwnHas(0x2000000000LL)) {
        self->mControl.x38_[0] = self->mHeight;
    } else {
        self->mControl.x38_[0] = EaseBy4(self->mControl.x38_[0], self->mHeight);
    }
    self->mControl.x38_[1] += self->xaf8_;
    self->mControl.mHeight += self->xafc_;
    self->xaf8_ = self->xafc_ = 0.0f;
    if (SnakeOwnHas(0x100000)) {
        self->mControl.mHeight = fn_7F295038(self);
        self->mControl.x38_[1] = self->mControl.mPosition.y - self->mControl.mHeight;
    }
    if ((self->mControl.mFlags & 2) && !SnakeOwnHas(0x40000)) {
        self->mControl.mStep.y = self->mBody.mHeight - height;
    }
    fn_7F29385C(self);
    if (SnakeOwnHas(0x80)) {
        self->mBody.mMotion->mHeight = self->mControl.mHeight;
        self->mBody.mMotion->x50_ = self->mControl.mHeight;
        if (!(lbl_80580B64->x434_ & 0x100)) {
            SnakeSetMotionFile(self, self->xf80_);
        }
    }
    if (!(self->mBody.mMotion->mLayers[0].mFlags & 2) && !SnakeOwnHas(0x10000000000000LL)) {
        self->x4e0_.x += self->mBody.mMotion->mSecondStep.x - self->mBody.mMotion->mStep.x;
        self->x4e0_.z += self->mBody.mMotion->mSecondStep.z - self->mBody.mMotion->mStep.z;
        self->x4e0_.y = self->mBody.mMotion->x50_ - self->mBody.mMotion->mHeight;
    }
    self->x500_ = self->mControl.mPosition;
    MatrixGetPlace(&self->mBody.mObject->mMatrix, &self->x510_);
    self->x520_ = self->mControl.mRotation;

    /* where the map's boxes look for him: not behind a wall */
    if (!SnakeSharedHas(0x2000) && !(self->mControl.mFlags & 2) && !(self->mControl.mOnGround & 1)) {
        self->mControl.mBoxOffset = NULL;
    }
    if (SnakeSharedHas(1) && !SnakeOwnHas2(0x1000)) {
        self->mControl.mBoxOffset = NULL;
    }
    if (self->mControl.mBoxOffset == NULL || self->mControl.mPassage != NULL) {
        SnakeOwnSet2(0x400);
    } else {
        SnakeOwnClear2(0x400);
    }
    if (!SnakeOwnHas2(0x400) && !SnakeSharedHas(0x200000002000LL)) {
        Vec4 at;

        PSVEC4Add(&self->mControl.mPosition, &self->x4e0_, &at);
        at.y = self->mControl.mPosition.y;
        if (fn_7F10B744(self->mControl.mMap, &self->mControl.mPosition, &at, 12, 0x10, 0)) {
            f32 length;

            fn_7F10B7A4(&at);
            length = VecLength(&at);
            if (length > 1.0f) {
                VecSetLength(&at, &self->x4d0_, 0.0f, length - 1.0f);
            }
            self->x4d0_.y = self->x4e0_.y;
            self->mControl.mBoxOffset = &self->x4d0_;
        }
    }
    fn_7F023170(&self->mControl);
    self->mControl.mBoxOffset = &self->x4e0_;
    self->xf48_ = self->mControl.mGroundKinds[0];
    MotionSetSounds(self->mBody.mMotion, gCurrentMap, self->mStepSounds, self->xb68_, self->mWallMaterial);
    if (SnakeOwnHas(0x80)) {
        self->mControl.mFlags &= ~3;
        if (!(lbl_80580B64->x434_ & 8)) {
            self->mControl.mFlags &= ~0x10;
        }
        if (lbl_80580B64->x42c_ >= 0) {
            self->mControl.mTurn.y = self->mControl.mRotation.y = lbl_80580B64->x42c_;
            lbl_80580B64->x42c_ = -1;
        }
        SnakeSharedClear(0x2000);
        lbl_80580B64->x434_ = 0;
    }
    if (SnakeOwnHas(0x4000000000000LL)) {
        SnakeOwnClear(0x4000000000000LL);
        self->mControl.mFlags &= ~0x503;
    }
    if (lbl_80580790 == 0) {
        lbl_80580790 = 1;
    }
    if (self->xf40_ != 2 && !SnakeOwnHas(0x20) && self->xf40_ != 1 && (self->mControl.mOnGround & 1)) {
        if (SnakeSharedHas(HAS_WINTER_SUIT)) {
            FeetOnGroundA(&self->mControl, &self->mBody);
        } else {
            FeetOnGroundB(&self->mControl, &self->mBody);
        }
    }

    /* he takes his pose with his eyes moved to the side, and all of it back again */
    if (SnakeOwnHas2(0x8000)) {
        Matrix matrix;

        TransformGet2(&matrix);
        PSVEC4Add(&matrix.mRow[3], &lbl_805808E8, &matrix.mRow[3]);
        TransformSet(&matrix);
    }
    if (JeepSnakeIsThere()) {
        TransformSet(JeepSnakeMatrix());
    }
    fn_7F0429C4(&self->mBody);
    if (SnakeOwnHas2(0x8000)) {
        s32 i;
        ObjectPart* part;

        PSVEC4Subtract(&self->mBody.mObject->mMatrix.mRow[3], &lbl_805808E8, &self->mBody.mObject->mMatrix.mRow[3]);
        part = self->mBody.mObject->mParts;
        for (i = 0; i < kSnakeBones; i++, part++) {
            PSVEC4Subtract(&part->mMatrix.mRow[3], &lbl_805808E8, &part->mMatrix.mRow[3]);
        }
        SnakeOwnClear2(0x8000);
    }
    if (SnakeOwnHas(0x20000000000LL)) {
        if (self->x4b8_ <= 0 && (self->mBody.mMotion->mLayers[1].mFlags & 4) || self->x4b8_ > 0 && SnakeHighFrame(self) >= self->x4b8_) {
            SnakeSetHighMotion(self, -1, 6, 0x1FFE);
            SnakeArmsMotion(self, 0);
        }
    }
    if (self->mBody.mShadow != NULL) {
        LightsAt(&self->mControl.mPosition, &self->mLight, (LightSources*)&self->mBody.mShadow->x5c_[4]);
    }
    LightsAt(&self->mControl.mPosition, &self->mLight, &self->mBody.mObject->mLights);
    if (self->mControl.mOnGround & 1) {
        self->mControl.mStep.y = 0.0f;
    }
    if (!SnakeOwnHas(0x200000)) {
        self->mControl.mStep.y -= 96.0f;
    }
    fn_7F2924AC(self);
    SnakeActs(self);
    FirstPersonView(self);
    fn_7F2949E0(self);
    fn_7F296E58(self);
    if (self->mControl.mOnGround & 1) {
        lbl_80580AA0 = self->mControl.mGround;
    }

    /* while the first person's view is held he is seen from outside, for one frame */
    if ((GameStatus(0x40) || SnakeOwnHas2(0x200)) && (self->mBody.mObject->mFlags & 0x1000)) {
        SnakeOwnSet2(4);
        self->mBody.mObject->mFlags &= ~0x1000;
        self->x9c0_ = SnakeActorPtr;
        if (self->mBody.mObject->mParts[0].mFlags & 0x1000) {
            SnakeOwnSet2(0x40);
            ObjectShowInView(self->mBody.mObject, 0);
            if (self->mItem == 6 && (gState->x138_ & 0x40)) {
                fn_7F28FE10(0, self->mBody.mObject, -1);
            }
        }
        if (!(self->xac4_ & 1)) {
            SnakeOwnSet2(8);
            self->xac4_ |= 1;
        }
        gPauseStays = 2;
    }
    if (lbl_80580770 != lbl_80580774) {
        if (lbl_80580770 != 0) {
            self->mBody.mObject->mFlags |= kHidden;
        } else {
            self->mBody.mObject->mFlags &= ~kHidden;
        }
        lbl_80580774 = lbl_80580770;
    }
    if (JeepSnakeIsThere()) {
        self->mBody.mObject->mFlags |= kHidden;
    }
    if (SnakeOwnHas(0x200000000000000LL) && !(self->mBody.mObject->mFlags & 0x1000)) {
        SnakeOwnSet(0x400000000000000LL);
        self->mBody.mObject->mFlags |= 0x1000;
        if (!(self->xac4_ & 1)) {
            SnakeOwnSet2(8);
            self->xac4_ |= 1;
        }
        fn_7F07AA5C(0x40000000, 0);
    }

    /* how long he has been in the snow */
    if (self->x30_ < 3) {
        if (gState->x15b0_ == 2 && !IS_IN(0x1D52BA) && !IS_IN(0xD08B26) && !IS_IN(0xAC7226) && !IS_IN(0xF9AC5A)
            || gState->x15b0_ == 10 || gState->x15b0_ == 11
            || gState->x15b0_ == 19 && IS_IN(0x2AC29E)
            || gState->x15b0_ == 23 && !IS_IN(0x356624)
            || gState->x15b0_ == 24 && !IS_IN(0x356624)
            || gState->x15b0_ == 25
            || gState->x15b0_ == 26 && !IS_IN(0x217E7C)
            || gState->x15b0_ == 29 && !IS_IN(0x1B468C)
            || gState->x15b0_ == 30 && !IS_IN(0x93C28E) && !IS_IN(0x93C28F) && !IS_IN(0x9259AC) && !IS_IN(0x9259AD) && !IS_IN(0x9259AE)
                   && !IS_IN(0x81A28E) && !IS_IN(0x81A28F) && !IS_IN(0x3EEBF9)) {
            self->x32_++;
            if (self->x32_ >= 600) {
                self->x30_++;
                self->x32_ = 0;
            }
        }
    }
    if (lbl_80580924 > 0) {
        lbl_80580924--;
    }
}

static void SnakeEnd(SnakeActor* self) {
    gState->x126_ = SnakeSharedHas(2) ? 3 : self->xf40_;
    if (self->mWeaponActor != NULL) {
        ActorEndNowIfAlive(self->mWeaponActor);
    }
    if (self->mItemActor != NULL) {
        ActorEndNowIfAlive(self->mItemActor);
    }
    if (self->mLags != NULL) {
        MeshLagsFree(self->mLags);
    }
    if (self->mGear != NULL) {
        ActorEndIfAlive(self->mGear);
    }
    fn_7F27E1C0(&self->mLifeBar);
    fn_7F27E1C0(&self->mGripBar);
    RadarRemove(&self->mMark);
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    TargetEnd(&self->mTarget);
    fn_7F0259FC(self->mEyeCameras[0]);
    fn_7F0259FC(self->mEyeCameras[1]);
    fn_7F0259FC(self->mEyeCameras[2]);
    SnakeActorPtr = NULL;
    gSnakeControl = NULL;
    lbl_80580B44 = NULL;
    lbl_80580AF8[self->mView] = NULL;
    lbl_80580B58 = NULL;
    lbl_80580B54 = NULL;
    lbl_80580B64 = NULL;
    lbl_80580928 = 0;
    SnakeKeepStatus();
}

static s32 SnakeInitControl(SnakeActor* self, u32 name) {
    Control* control = &self->mControl;
    s32 flags;

    if (fn_7F022FB4(control, kSnakeName, 0, 0) < 0) {
        return -1;
    }
    control->mBoxOffset = &self->x4e0_;
    control->mName = name;
    control->mGround = 0.0f;
    control->mAbove = 32000.0f;
    control->mPosition = lbl_7F493220;
    control->mStep = lbl_7F493220;
    control->mRotation = gNoAngles;
    control->mTurn = gNoAngles;
    fn_7F023E5C(control, &self->mBody);
    fn_7F023F7C(control, 1000, 474, 500);
    fn_7F023FEC(control);
    fn_7F024060(control, 0x1005);
    BoxWatchInit((BoxWatch*)&control[1], name, &control->mPosition, &control->mRotation);
    ((BoxWatch*)&control[1])->mFlags |= 0x2000;
    fn_7F024050(control);
    fn_7F023FCC(control);
    control->x9c_ |= 0x10;
    control->xb4_ |= 0x4010;
    control->mFlags |= 4;
    gSnakeControl = control;
    flags = ScriptNumber('f', 0) & 0x30;
    if (!(flags & 0x20) && (name != kSnakeName || (flags & 0x10))) {
        SnakeSharedSet(HAS_WINTER_SUIT);
        lbl_7F485758[2] = 0x173;
        lbl_7F485758[6] = 0x173;
        lbl_7F485758[13] = 7;
        lbl_7F485758[14] = 8;
        lbl_7F485758[15] = 9;
        lbl_7F485758[16] = 0x79;
        lbl_7F485758[51] = 0x4D;
        lbl_7F485758[52] = 0x4E;
    } else {
        lbl_7F485758[2] = 0x167;
        lbl_7F485758[6] = 0x168;
        lbl_7F485758[13] = 0xE4;
        lbl_7F485758[14] = 0xE5;
        lbl_7F485758[15] = 0xE6;
        lbl_7F485758[16] = 0xE7;
        lbl_7F485758[51] = 0x4B;
        lbl_7F485758[52] = 0x4C;
    }
    return 0;
}

/* What hangs on his belt. */
static const Angles kGearAngles1 = {0xFB8, 0xCE, 0, 0};
static const Vec4 kGearPlace1 = {85.008f, 12.148f, 113.273f, 0.0f};
static const Angles kGearAngles2 = {0xFB7, 0x1E0, 0xFF4, 0};
static const Vec4 kGearPlace2 = {126.997f, 12.358f, 93.487f, 0.0f};
static const Angles kGearAngles3 = {0xFB7, 0x350, 0xFFE, 0};
static const Vec4 kGearPlace3 = {155.055f, 11.625f, 54.393f, 0.0f};
static const Angles kGearAngles4 = {0xF5A, 0x6B8, 0xFEE, 0};
static const Vec4 kGearPlace4 = {135.223f, 11.049f, -86.542f, 0.0f};
static const Angles kGearAngles5 = {0xF5A, 0x6B8, 0xFEE, 0};
static const Vec4 kGearPlace5 = {95.767f, 12.131f, -108.23f, 0.0f};
static const Angles kGearAngles6 = {0xF5A, 0x6B8, 0xFEE, 0};
static const Vec4 kGearPlace6 = {56.216f, 13.216f, -129.97f, 0.0f};
static const Angles kGearAngles7 = {0, 0xE91, 0, 0};
static const Vec4 kGearPlace7 = {-104.42f, 18.989f, 100.506f, 0.0f};
static const GearMore kGear[7] = {
    {0x6F2A44, &kGearAngles1, 0, &kGearPlace1, 3},
    {0x6F2A44, &kGearAngles2, 0, &kGearPlace2, 3},
    {0x6F2A44, &kGearAngles3, 0, &kGearPlace3, 3},
    {0x6F2A44, &kGearAngles4, 0, &kGearPlace4, 3},
    {0x6F2A44, &kGearAngles5, 0, &kGearPlace5, 3},
    {0x6F2A44, &kGearAngles6, 0, &kGearPlace6, 3},
    {0x862BDD, &kGearAngles7, 0, &kGearPlace7, 3}
};

/* Not every figure of his has it: not two of the models, and not with GameState.x06_ (the tuxedo, a guess). */
s32 SnakeGear(SnakeActor* self, s32 name) {
    self->mGear = NULL;
    if (name == NameHash("MainPlayer") && ResourceGet(ResourceId(0x6F2A44, 'k')) != NULL && ResourceGet(ResourceId(0x862BDD, 'k')) != NULL) {
        u32 model = self->mBody.mObject->mModel->mResource;

        if (model != 0x69B995 && model != 0x1B5B80 && gState->x06_ == 0) {
            self->mGear = fn_7F2F8060(&self->mBody, NULL, 0, NULL, 0, kGear, 7);
        }
    }
    return 0;
}

static MeshLags* NewSnakeLags(Object* object, LagFile* file, s32 first, s32 flags, s32 delay);

static s32 SnakeInitBody(SnakeActor* self, s32 name) {
    Body* body = &self->mBody;
    s32 modelName;
    LagFile* lags;
    s32 shadow;
    Model* model;
    Object* object;

    if (ScriptFind('m') == NULL) {
        fn_7F04272C(body, kSnakeModel, lbl_80580928 | 0x1000122);
        modelName = kSnakeModel;
    } else {
        modelName = ScriptNextNumber();
        fn_7F04272C(body, modelName, lbl_80580928 | 0x1000122);
    }
    if (body->mObject == NULL) {
        return -1;
    }
    fn_7F042B20(body, &self->mLight);
    if (ScriptFind('a') == NULL) {
        self->xf80_ = kSnakeModel;
        fn_7F042C2C(body, 2, kSnakeModel, 0x20001);
    } else {
        self->xf80_ = ScriptNextNumber();
        fn_7F042C2C(body, 2, self->xf80_, 0x20001);
    }
    self->xfb4_ = self->xf80_;
    fn_7F042B6C(body, &self->mControl.mStep);
    SnakeActorPtr = body;
    VibrationControlInit(self, &self->mVibration, self->xf80_);
    VibrationControlSetMotion(&self->mVibration, self->mBody.mMotion);
    lags = ResourceGet(ResourceId(modelName, 'c'));
    if (lags != NULL) {
        if (SnakeSharedHas(HAS_WINTER_SUIT)) {
            self->mLags = NewSnakeLags(self->mBody.mObject, lags, 17, 3, 4);
        } else {
            self->mLags = NewSnakeLags(self->mBody.mObject, lags, 13, 3, 4);
        }
    }
    self->xf68_ = 0;
    ActorLink(self, fn_7F2BB3F4(&self->mBody, 0x1FE770, &self->xfe8_));
    SnakeGear(self, name);
    switch (modelName) {
    case 0xA5346D:
        shadow = 0x3D2B83;
        break;
    case 0x69B995:
    case 0x1B5B80:
        shadow = 0x7B4FAC;
        break;
    default:
        shadow = 0x55AB65;
        break;
    }
    model = ResourceGet(ResourceId(shadow, 'k'));
    if (model == NULL) {
        model = ResourceGet(ResourceId(shadow, 'k'));
        if (model == NULL) {
            return 0;
        }
    }
    object = self->mShadow = ObjectNew(model, 0x20, 0);
    ObjectSetShadow(self->mBody.mObject, object);
    if (self->mBody.mObject->mShadow == NULL) {
        ObjectFree(object);
        self->mShadow = NULL;
    }
    return 0;
}

static MeshLags* NewSnakeLags(Object* object, LagFile* file, s32 first, s32 flags, s32 delay) {
    return NewMeshLags(object, file, first, 4, flags, delay);
}

/* Where he is, how he stands there and what he has in his hands. */
static void SnakeInitPose(SnakeActor* self) {
    s32 numbers[3];
    f32 ground;
    s32 pose;
    s32 flags;

    if (ScriptFind('p') != NULL) {
        ScriptInts(ScriptMore(), numbers);
        ThreeIntsToFloats(numbers, &self->mControl.mPosition.x);
    }
    self->x500_ = self->mControl.mPosition;
    self->x510_ = self->mControl.mPosition;
    self->x4e0_ = lbl_7F493220;
    fn_7F023EA8(&self->mControl);
    lbl_80580B20 = self->mControl.mPlace;
    if (ScriptFind('d') != NULL) {
        ScriptInts(ScriptMore(), numbers);
        self->mControl.mRotation.x = self->mControl.mTurn.x = numbers[0];
        self->mControl.mRotation.y = self->mControl.mTurn.y = numbers[1];
        self->mControl.mRotation.z = self->mControl.mTurn.z = numbers[2];
    }
    self->x520_ = self->mControl.mRotation;
    if (ScriptFind('l') != NULL) {
        ground = ScriptNextNumber();
    } else if (fn_7F106A30(self->mControl.mMap, &self->mControl.mPosition, 3, 0x4010)) {
        ground = fn_7F106FDC();
    } else {
        ground = 0.0f;
    }
    SnakeOwnSet2(0x800);
    self->xf40_ = -1;
    pose = ScriptNumber('s', gState->x126_);
    SnakeSetPose(self, pose == 3 ? 2 : pose);
    fn_7F023FB4(&self->mControl, lbl_7F485D54[pose], ground);
    self->mHeight = lbl_7F485D54[pose];
    lbl_80580B54 = lbl_80580B58 = NULL;
    self->x9c0_ = &self->mBody;
    SnakeTakeWeapon(self, 0);
    SnakeSetWeaponMotions(self->mWeapon);
    self->x9d8_ = &self->mBody;
    SnakeTakeItem(self, &lbl_7F4852D8[gState->mItem], 0);
    SnakeOwnClear2(0x800);
    if (gState->mItem == kBox1 || gState->mItem == kBox2 || gState->mItem == kBox3) {
        SnakeBeginAct(self, BoxSitAct);
        fn_7F042C94(&self->mBody, 0, lbl_80580B64->x410_[53], 0, 0xFFFFF, 0);
        self->mLowMotion = lbl_80580B64->x410_[53];
        self->mHighMotion = -1;
    } else {
        fn_7F042C94(&self->mBody, 0, SnakePoseMotion(pose), 0, 0xFFFFF, 0);
        self->mLowMotion = SnakePoseMotion(pose);
        self->mHighMotion = -1;
    }
    if (ScriptFind('i') != NULL) {
        self->mStepSounds = ScriptNextNumber();
    } else {
        self->mStepSounds = 0;
    }
    if (ScriptFind('o') != NULL) {
        lbl_80580B64->mMotionFile = ScriptNextNumber();
    } else {
        lbl_80580B64->mMotionFile = -1;
    }
    SnakeForgetScript();
    if (!(SnakeWeaponFlags(self) & 0x20) && !(SnakeItemFlags(self) & 0x20)) {
        SnakeBeginAct(self, lbl_7F485D9C[pose]);
        if (pose == 3) {
            SnakeForcedEyesOn(self);
        }
    }
    SnakeBeginUpperAct(self, NULL);
    gState->x126_ = SnakeSharedHas(2) ? 3 : self->xf40_;
    flags = 0;
    if (ScriptFind('f') != NULL) {
        flags = ScriptNextNumber();
    }
    if (flags & 1) {
        fn_7F1F6378(&self->mBody, &self->mControl);
    }
    if (!(flags & 2)) {
        Object* object = self->mBody.mObject;

        ActorLink(self, NewShadow(&object->mParts[kLeftFoot].mMatrix, &object->mParts[kRightFoot].mMatrix, &self->mControl, &self->mLight,
                                  &self->xf50_));
        self->xf50_ = 1;
    }
    self->xfac_ = fn_7F28FC30(self, ScriptFind('T') == NULL ? 3000 : ScriptNextNumber());
    ActorLink(self, self->xfac_);
    if (ScriptFind('h') != NULL) {
        lbl_805808E4 = ScriptNextNumber();
        lbl_805808E0 = ScriptNextNumber();
    } else {
        lbl_805808E4 = 4500.0f;
        lbl_805808E0 = 0x300;
    }
}

static void SnakeInitTargets(SnakeActor* self, s32 name) {
    Target* target = &self->mTarget;
    Vec4 size;
    Matrix matrix;

    lbl_80580B44 = target;
    size.y = size.x = size.z = 100.0f;
    TargetInit(target, 0x2000000 | kTargetTurned | 0x10, 0, 1, &size, &lbl_7F493220);
    TargetSetName(target, name);
    TargetSetDamage(target, &self->mDamage, 1, gState->mLife, 0, 0, &lbl_7F493220);
    TargetSetFunc(target, fn_7F29BB10, self);
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    TransformGet2(&matrix);
    TargetSetMatrix(target, &matrix, gCurrentMap);
    TargetAdd(target);
    target = &self->mTouched;
    size.x = size.z = 160.0f;
    size.y = 400.0f;
    TargetInit(target, kTargetOnce | kTargetAttacks | 0x80 | kTargetTouches, 0, 2, &size, &lbl_7F493220);
    TargetSetKind(target, 0x4000000000LL);
    TargetSetFunc(target, fn_7F29B7FC, self);
}

static void SnakeInitRadar(SnakeActor* self) {
    RadarAdd(&self->mMark, &lbl_80580A90, 1, -1);
}

static void SnakeInitCameras(SnakeActor* self) {
    gCameraFollowed[0] = self->mControl.mPosition;
}

static void SnakeBlend(CameraView* view, Camera* now, Camera* to) {
    if (now->mPriority == 2) {
        BlendBy4(view, now, to);
    } else {
        BlendToEye(view, now, to);
    }
}

static void SnakeNewEyes(SnakeActor* self) {
    s32 name = 0x72EF36;
    Camera* camera;

    name += lbl_80580AA4;
    camera = CameraNew(name, lbl_80580AA4, 2, 0x80);
    self->mEyeCameras[0] = camera;
    CameraSetKind(camera, 4, 0x300);
    CameraSetAngles(camera, &self->mControl.mRotation);
    CameraSetDistance(camera, 1000);
    CameraSetZoom(camera, 2.0f);
    if (SnakeStatus(0, 0x8000000000000002LL)) {
        CameraSetBlend(camera, 0, 6, 0, 0);
    } else {
        CameraSetBlend(camera, 5, 6, 0, 0);
    }
    lbl_80580AF8[lbl_80580AA4] = camera;
}

static void SnakeNewCorner(SnakeActor* self) {
    Camera* camera = CameraNew(0xB5BFA1, lbl_80580AA4, 4, 0);

    self->mEyeCameras[1] = camera;
    CameraSetKind(camera, 1, 0x402);
    CameraSetZoom(camera, 2.0f);
    CameraSetBlend(camera, 2, 8, 0, 0);
}

static void SnakeNewEyes2(SnakeActor* self) {
    Camera* camera = CameraNew(0xDBE3CD, lbl_80580AA4, 2, 0x20);

    self->mEyeCameras[2] = camera;
    CameraSetKind(camera, 4, 0x200);
    CameraSetAngles(camera, &self->mControl.mRotation);
    CameraSetDistance(camera, 1000);
    CameraSetZoom(camera, 2.0f);
    if (SnakeStatus(0, 0x8000000000000002LL)) {
        CameraSetBlend(camera, 0, 6, 0, 0);
    } else {
        CameraSetBlend(camera, 5, 6, 0, 0);
    }
    camera->mBlendIn = SnakeBlend;
}

/* The first person's arms: the model that has to be loaded for them and that they are if the script names no other, a third number that isn't used,
 * their motions. */
static s32 sArms[3][3] = {
    {0x543505, 0x543505, 0x292AA0},                 /* with the winter suit */
    {0x541E85, 0xCAD689, 0xFC6A9F},
    {0xDC7D3A, 0xCAD689, 0xFC6A9F}
};

static void SnakeInitArms(SnakeActor* self) {
    s32 numbers[3];
    s32* arms;
    s32 model;

    if (ScriptFind('p') != NULL) {
        ScriptInts(ScriptMore(), numbers);
        ThreeIntsToFloats(numbers, &self->mControl.mPosition.x);
    }
    if (ScriptFind('d') != NULL) {
        ScriptInts(ScriptMore(), numbers);
        self->mControl.mRotation.x = self->mControl.mTurn.x = numbers[0];
        self->mControl.mRotation.y = self->mControl.mTurn.y = numbers[1];
        self->mControl.mRotation.z = self->mControl.mTurn.z = numbers[2];
    }
    self->xac4_ = 1;
    if (SnakeSharedHas(HAS_WINTER_SUIT)) {
        arms = sArms[0];
    } else if (SnakeStatus(0, 0x8000000000000002LL)) {
        arms = sArms[2];
    } else {
        arms = sArms[1];
    }
    model = ScriptNumber('R', arms[0]);
    if (ResourceGet(ResourceId(arms[0], 'k')) != NULL) {
        self->mArms = fn_7F28ED58(&self->mControl, &self->mBody, model, model, arms[2], &self->xac0_, &self->xac1_, &self->xac2_, &self->xac4_,
                                  self->mView);
        ActorLink(self, self->mArms);
    }
}

/* most: how long he can hang by his hands, 5400 if he can't now. The better he is at it the brighter the bar. */
void fn_7F2BAAD8(LifeBar* life, LifeBar* grip, s32* most, u8 hangs) {
    char name[32];
    s8 r1, g1, b1, r2, g2, b2;

    fn_7F27E314(life, "LIFE", 16, 160, 4, gState->mLife, gState->mMaxLife, 0, 30, 0);
    fn_7F27E4C4(life, 0);
    fn_7F27E0C8(life);
    fn_7F27E638(life);
    *most = 5400;
    if (hangs) {
        if (gState->mGripCount < 100) {
            *most = gState->mGripMost[0];
            strcpy(name, "GRIP Lv1");
            r1 = 13;
            g1 = 78;
            b1 = 167;
            r2 = 14;
            g2 = 154;
            b2 = 175;
        } else if (gState->mGripCount < 200) {
            *most = gState->mGripMost[1];
            strcpy(name, "GRIP Lv2");
            r1 = 191;
            g1 = 102;
            b1 = 0;
            r2 = 220;
            g2 = 227;
            b2 = 100;
        } else {
            *most = gState->mGripMost[2];
            strcpy(name, "GRIP Lv3");
            r1 = 90;
            g1 = 90;
            b1 = 92;
            r2 = 150;
            g2 = 150;
            b2 = 152;
        }
    } else {
        if (gState->mGripCount2 < 100) {
            *most = gState->mGripMost2[0];
            strcpy(name, "GRIP Lv1");
            r1 = 13;
            g1 = 78;
            b1 = 167;
            r2 = 14;
            g2 = 154;
            b2 = 175;
        } else if (gState->mGripCount2 < 200) {
            *most = gState->mGripMost2[1];
            strcpy(name, "GRIP Lv2");
            r1 = 191;
            g1 = 102;
            b1 = 0;
            r2 = 220;
            g2 = 227;
            b2 = 100;
        } else {
            *most = gState->mGripMost2[2];
            strcpy(name, "GRIP Lv3");
            r1 = 90;
            g1 = 90;
            b1 = 92;
            r2 = 150;
            g2 = 150;
            b2 = 152;
        }
    }
    fn_7F27E314(grip, name, 16, 196, 3, *most, *most, 0, 30, 2);
    fn_7F27E404(grip, 0, 0, 0, r1, g1, b1, r2, g2, b2, 255, 0, 0);
    fn_7F27E0C8(grip);
}

static void SnakeInitPad(void) {
    MemClear(&lbl_805808F8, sizeof(Pad));
    lbl_805808F8.mDirection = -1;
}

static s32 SnakeInit(SnakeActor* self, s32 name) {
    lbl_80580B64 = self;
    if (gState->mLife == 0) {
        gState->mLife = 1;
    }
    self->mView = 0;
    lbl_80580AA4 = 0;
    SHARE_POINTERS(self)
    self->mPad = gPads;
    self->mLowMotion = 0;
    self->mStatus = 0;
    self->xf44_ = 474;
    if (SnakeInitControl(self, name) < 0) {
        return -1;
    }
    if (SnakeInitBody(self, name) < 0) {
        return -1;
    }
    SnakeNewEyes(self);
    SnakeNewCorner(self);
    SnakeNewEyes2(self);
    SnakeInitArms(self);
    ActorLink(self, NewEyeSwitch(self->mEyeCameras[0], self->mEyeCameras[2], 0));
    SnakeInitPose(self);
    SnakeInitTargets(self, name);
    SnakeInitRadar(self);
    SnakeInitCameras(self);
    fn_7F2BAAD8(&self->mLifeBar, &self->mGripBar, &lbl_80580B64->x4ac_, SnakeSharedHas(HAS_WINTER_SUIT) ? 1 : 0);
    SnakeInitPad();
    SnakeTakeStatus();
    lbl_80580AA8 = gCurrentMap;
    self->x9c0_ = &self->mBody;
    self->x9c4_ = 6;
    lbl_80580B24 = gSnakePosition = self->mControl.mPosition;
    self->mName = name;
    lbl_80580B64->x488_ = -1;
    self->mHitFunc = NULL;
    self->mWallMaterial = -1;
    self->xb68_ = -1;
    ActorLink(self, NewScopeShade(0, 0));
    NewScopeShade(1, 0);
    if (SnakeSharedHas(3)) {
        SnakeOwnSet2(0x2000);
        CameraSetBlend(self->mEyeCameras[0], 0, 6, 0, 0);
        CameraSetBlend(self->mEyeCameras[2], 0, 6, 0, 0);
    }
    self->x30_ = 0;
    self->x31_ = 0;
    self->x32_ = 0;
    lbl_80580778 = 0;
    fn_7F293A54();
    lbl_80580780 = 0;
    lbl_80580784 = 0;
    lbl_80580924 = 0;
    return 0;
}

void* NewSnake(s32 name, s32 where) {
    SnakeActor* self = ActorNew(5, 0x2000, sizeof(SnakeActor), 8);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SnakeUpdate, (ActorFunc)SnakeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SnakeInit(self, name) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    NewItemPanels();
    if (fn_7F256880() == NULL) {
        return NULL;
    }
    ActorLink(self, fn_7F2C742C(&self->mBody, 0x8512B3));
    return self;
}

Vec4* SnakePlace(void) {
    Vec4* place = NULL;

    if (lbl_80580B64 != NULL && lbl_80580B64->mBody.mObject != NULL) {
        place = &lbl_80580B64->mBody.mObject->mMatrix.mRow[3];
    }
    return place;
}

/* While he sits in the jeep. */
void SnakeInJeep(void) {
    if (JeepSnakeIsThere()) {
        if (fn_7F0B8AAC()) {
            SnakeOwnSet(2);
        }
        SnakeOwnSet(0xC00000307A4A030LL);
        lbl_80580B64->mPad->mPressed &= ~(kPadCircle | kPadCross);
        lbl_80580B64->mPad->mButtons &= ~(kPadCircle | kPadCross);
    }
}

void fn_7F2BB23C(s32 on) {
    if (on) {
        fn_7F07AA5C(0, 0x8000000002000000LL);
    } else {
        SnakeStatusClear(0, 0x8000000002000000LL);
    }
}

void fn_7F2BB28C(void) {
    if (lbl_80580B64 != NULL) {
        lbl_80580B64->xf84_ = 0;
        if (!HudFlagsGet(0x300)) {
            lbl_805803E0 = 2;
        }
    }
}
