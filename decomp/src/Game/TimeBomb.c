#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/Effects.h"
#include "Game/Grenade.h"
#include "Game/Ground.h"
#include "Game/HudFlags.h"
#include "Game/Items.h"
#include "Game/MerylAlly.h"
#include "Game/SnakeActor.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Target.h"
#include "Game/TimeBomb.h"
#include "Game/Walls.h"
#include "Game/WeaponUse.h"
#include "Sdk/MTX.h"

/* The time bomb among Snake's items: it ticks as long as he has it, and he can take it out and throw it like a grenade (Game/HeldGrenade.c). */

enum { kItemTimeBomb = 27 };
enum { kFuse = 5 * 60, kPause = 30 };       /* frames */

/* what the function that moves Snake returns */
enum { kThrowNow = 1, kThrowOver = 2 };

typedef struct TimeBomb {
    Actor mActor;                   /* 0x000 */
    Body mBody;                     /* 0x030  as the others see it */
    Body mOwnBody;                  /* 0x05C  as the first person does */
    s32 mView;                      /* 0x088  that shows him */
    s32 mHidden;                    /* 0x08C  the bit of Object.mFlags for it */
    s32 mIsLeaving;                 /* 0x090  it is thrown in this frame */
    s32 mFuse;                      /* 0x094  frames until it goes off once it is thrown */
    s32 mWait;                      /* 0x098  kPause after that; nothing reads it */
    s32 (*mThrow)(SnakeActor* snake, s32 frame);        /* 0x09C  Snake's part, NULL: he isn't throwing it */
    s32 mFrame;                     /* 0x0A0  of that */
    s32 mWeapon;                    /* 0x0A4  what he held before */
    u8 xa8_[8];
    Target mTarget;                 /* 0x0B0  when it goes off in his pocket */
    TargetDamage mDamage;           /* 0x170 */
    s32 mIsBusy;                    /* 0x190 */
    s32 mIsThrown;                  /* 0x194 */
    s32 mCount;                     /* 0x198  what was left on it, for when nothing comes of the throw */
    u8 x19c_[4];
} TimeBomb;
CHECK_OFFSETOF(TimeBomb, mTarget, 0xB0);
CHECK_SIZEOF(TimeBomb, 0x1A0);

s32 fn_7F2B0C28(SnakeActor* snake, s32 frame);

static Vec4 sThrow = {0.0f, 48.0f, 70.0f, 0.0f};
static f32 sStrengthZ = 1.0f;
static f32 sStrengthY = 0.13f;
static Vec4 sBombAt = {17.5f, -115.9f, -1.2f, 0.0f};

static TimeBomb* sTimeBomb;         /* 805803C8 */

#define HIDE(object)    (object)->mFlags |= 3 * kObjectNotIn

/* Snake uses the item: he takes it out. */
void TimeBombUse(void) {
    TimeBomb* self = sTimeBomb;

    gGameStatus |= 0x20000000;
    self->mIsBusy = 1;
    self->mCount = ItemCount(kItemTimeBomb);
    self->mThrow = fn_7F2B0C28;
    self->mFrame = 0;
    self->mFuse = kFuse;
    ItemUse(kItemTimeBomb, ItemCount(kItemTimeBomb));
    self->mWeapon = gState->mWeapon;
    gState->mWeapon = 0;
    SoundPlay(0x20, 0x3F, 0x22);
    HudFlagsSet(0x20000);
}

static void TimeBombUpdate(TimeBomb* self) {
    Matrix matrix;
    Vec4 place;
    Vec4 way;
    Vec4 from;
    Angles angles;
    Matrix* hand;

    if (gState->mItem == kItemTimeBomb) {
        if (gState->mWeapon != 0) {
            HIDE(self->mBody.mObject);
            HIDE(self->mOwnBody.mObject);
        } else if (SnakeActorPtr->mObject->mFlags & self->mHidden) {
            self->mBody.mObject->mFlags |= kObjectNotIn;
            self->mBody.mObject->mFlags &= ~(kObjectNotIn << 1);
            self->mOwnBody.mObject->mFlags |= kObjectNotIn;
        } else {
            self->mBody.mObject->mFlags &= ~kObjectNotIn;
            self->mBody.mObject->mFlags &= ~(kObjectNotIn << 1);
            self->mOwnBody.mObject->mFlags |= kObjectNotIn;
        }
    } else {
        HIDE(self->mBody.mObject);
        HIDE(self->mOwnBody.mObject);
    }
    if (SnakeActorPtr->mObject->mFlags & self->mHidden) {
        hand = self->mOwnBody.mObject->mParent;
        angles = lbl_80580AF8[lbl_80580AA4]->mAngles;
    } else {
        hand = self->mBody.mObject->mParent;
        angles = lbl_80580B64->mControl.mRotation;
    }
    if (gState->x15b0_ == 12 || gState->x15b0_ == 25 || ((gSnakeStatus & 0x1000) && lbl_80580B64->mActName != 0x7B73C4)
            || (gSnakeStatus2 & 0x8000000000000020ULL)) {
        return;
    }
    if (self->mThrow != NULL) {
        s32 what = self->mThrow(lbl_80580B64, self->mFrame);

        if (what == kThrowNow) {
            self->mIsLeaving = 1;
        } else if (what == kThrowOver) {
            gGameStatus &= ~0x20000000;
            gState->mWeapon = self->mWeapon;
            self->mThrow = NULL;
            ActorEnd(self);
        }
        self->mFrame++;
    } else {
        if (gFrames % 60 == 0 && !(gGameStatus & 0xF8000000)) {
            ItemUse(kItemTimeBomb, 1);
        }
        if (ItemCount(kItemTimeBomb) == 0 && self->mIsThrown == 0) {
            Target* target;
            Vec4 box;
            Vec4 push;

            gState->x15dc_ = 8;
            target = &self->mTarget;
            box.x = box.y = box.z = 500.0f;
            push.x = push.y = push.z = push.w = 0.0f;
            TargetInit(target, 0x1000000, gTextureSet, 1, &box, &lbl_7F493220);
            TargetSetKind(target, 0x0B00000000000008ULL);
            TargetSetDamage(target, &self->mDamage, 1, 0xFF, 0, 0xFF, &push);
            TargetSetPlace(target, &gSnakeControl->mPosition, gCurrentMap | gTextureSet);
            TargetAdd(target);
            fn_7F205744((Vec4*)&SnakeActorPtr->mObject->mMatrix.mRow[3], 3);
            SoundPlayScaled(0x88A, (Vec4*)&SnakeActorPtr->mObject->mMatrix.mRow[3], 1, 1.4f);
            ActorEnd(self);
        }
    }
    if (self->mIsBusy == 1 && self->mThrow != NULL && SnakeActorPtr->mMotion->mLayers[1].mNumber == -1) {
        gGameStatus &= ~0x20000000;
        SnakeSharedClear(0x6000800);
        SnakeOwnClear(0x4000100);
        SnakeOwnClear2(0x10);
        HudFlagsClear(0x20000);
        gState->mWeapon = self->mWeapon;
        self->mThrow = NULL;
        if (self->mIsThrown == 0) {
            ItemAdd(kItemTimeBomb, self->mCount);
        }
        self->mIsBusy = 0;
        self->mCount = 0;
    }
    if (self->mIsLeaving != 0) {
        s32 strength = 0;

        way = sThrow;
        if (SnakeStatus(0x20, 0)) {
            way.z *= 2.0f + 0.8f * strength;
            way.y *= 0.4f + 0.05f * strength;
        } else {
            way.z *= 1.0f + sStrengthZ * strength;
            way.y *= 1.0f + sStrengthY * strength;
        }
        if (SnakeStatus(0x40000000000ULL, 0)) {
            way.z *= -1.0f;
        }
        TransformSet(hand);
        TransformMove(&sBombAt);
        TransformGet2(&matrix);
        MatrixGetPlace(&matrix, &place);
        if (SnakeActorPtr->mObject->mFlags & kObjectNotIn) {
            from = lbl_80580AF8[0]->mEye;
        } else {
            MatrixGetPlace(&SnakeActorPtr->mObject->mParts[11].mMatrix, &from);
        }
        if (fn_7F10B744(lbl_80580B64->mControl.mMap, &from, &place, 0xF, 0x84, 0x84)) {
            Vec4 toWall;
            f32 length;

            fn_7F10B7A4(&toWall);
            length = VecLength(&toWall);
            if (length > 10.0f) {
                VecSetLength(&toWall, &toWall, 0.0f, length - 10.0f);
            }
            PSVEC4Add(&from, &toWall, &place);
        }
        TransformMake(&place, &angles);
        TransformGet2(&matrix);
        if (!GameStatus(0x40000000)) {
            PSVEC4Scale(&way, &way, 1.0f + 0.03f * (gFrames % 6 - 4));
        }
        self->mIsThrown = 1;
        fn_7F23E814(&matrix, &way, 3, 17, 0x19932, self->mFuse);
        if (++gState->x168_ > 30000) {
            gState->x168_ = 30000;
        }
        self->mWait = kPause;
        self->mFuse = kFuse;
        self->mIsLeaving = 0;
        HIDE(self->mBody.mObject);
        HIDE(self->mOwnBody.mObject);
    }
}

static void TimeBombEnd(TimeBomb* self) {
    fn_7F042AAC(&self->mBody);
    fn_7F042AAC(&self->mOwnBody);
    sTimeBomb = NULL;
}

static s32 TimeBombInit(TimeBomb* self) {
    fn_7F04272C(&self->mBody, 0x19932, 0x12);
    if (self->mBody.mObject == NULL) {
        return -1;
    }
    fn_7F042B74(&self->mBody, SnakeActorPtr, 6);
    fn_7F04272C(&self->mOwnBody, 0x19932, 0x12);
    if (self->mOwnBody.mObject == NULL) {
        return -1;
    }
    fn_7F042B74(&self->mOwnBody, SnakeActorPtr, 6);
    if (SnakeActorPtr->mObject->mFlags & kObjectNotIn) {
        fn_7F07AA5C(0x40000000, 0);
    }
    HIDE(self->mOwnBody.mObject);
    self->mView = lbl_80580AA4;
    self->mHidden = kObjectNotIn << self->mView;
    self->mThrow = NULL;
    self->mIsBusy = 0;
    self->mIsThrown = 0;
    self->mCount = 0;
    return 0;
}

/* 0xD848FF in gAllActors */
void* NewTimeBomb(s32 r3, s32 r4) {
    TimeBomb* self = ActorNew(5, 0x2000, sizeof(TimeBomb), 0x20);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)TimeBombUpdate, (ActorFunc)TimeBombEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (TimeBombInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    sTimeBomb = self;
    return self;
}
