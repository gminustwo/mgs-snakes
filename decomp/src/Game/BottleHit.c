#include "Engine/Math.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Script.h"
#include "Game/Bottles.h"
#include "Game/Effects.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"

/* What a hit does to a bottle: the slice that was hit is gone, those above it fall or slide off, those below may tip over. */

#define kBlastKinds 0x32300020BE0LL         /* weapons that work by coming near */
#define kDirectKinds 0x800000004801ELL

enum { kSoundHit = 0x204, kNoiseHit = 9 };

#define IS_HIDDEN(slice) ((slice)->mPart->mFlags & kPartHidden)
#define SLICES(bottle) ((bottle)->mObject->mPartCount / 2)
#define STANDS(slice) ((slice)->mRotation.x / 8 == 0 && (slice)->mRotation.z / 8 == 0)
/* no more than "most" to either side once it is past 127 */
#define TURN_LIMIT(turn, most) ((turn) / 128 != 0 ? ((turn) > 0 ? (most) : -(most)) : (turn))
/* 0 to 23, but not evenly */
#define RANDOM_SPIN ((Random() & 16) + (Random() & 7))

void BottleUseMap(Bottles* self, Bottle* bottle) {
    Vec4 high = lbl_7F493220;
    Vec4 low = lbl_7F493220;
    BottleBarrier* barrier = self->mBarriers;
    Vec4 unused = lbl_7F493220;

    /* The room to both sides of the first barrier; nothing looks at it. */
    if (barrier != NULL) {
        switch ((s32)barrier->mMiddle.w) {
        case kBarrierBox:
        case kBarrierRamp:
            PSVEC4Add(&barrier->mMiddle, &barrier->mSize, &high);
            PSVEC4Subtract(&high, &bottle->mPosition, &high);
            PSVEC4Subtract(&barrier->mMiddle, &barrier->mSize, &low);
            PSVEC4Subtract(&low, &bottle->mPosition, &low);
            break;
        case kBarrierPlane:
            break;
        }
    }
    if (!(bottle->mColor & 0x1000000)) {
        gCurrentMap = self->mMap;
    }
}

static void SliceHit(Target* attack, Target* target, BottleSlice* slice, Vec4* way) {
    BottleSlice* below;
    Bottle* bottle = slice->mBottle;
    Vec4 from;
    BottleSlice* other;
    BottleSlice* any;
    Vec4 at;
    s32 count;
    Bottles* self = bottle->mOwner;
    s32 turn;

    MatrixApply(&slice->mTarget->mMatrix, &slice->mTarget->mOffset, &at);
    PSVEC4Add(&at, &slice->mTarget->mPosition, &at);
    SoundPlayAt(kSoundHit, &at, 1);
    NoiseMake(kNoiseHit, &at, self->mMap);
    if (self->mSpot.mValue & 0x10000001) {
        self->mSpot.mValue = 4;
    }
    self->mSpot.mPosition = at;
    if (bottle->mAct != BottleMoveSlices && bottle->mAct != BottleRests) {
        if (BottleUseModel(bottle, self->mMap, bottle->mBroken, 0x21) >= 0) {
            fn_7F33C404(&target->x80_, attack);
            BottleUseMap(self, bottle);
            fn_7F1EDD18(&at, way, 1);
        }
    }
    bottle->mAct = BottleMoveSlices;
    self->mCount &= ~kBottlesBit;
    SLICE_HIDE(slice);
    slice->mAct = NULL;
    BottlesThrowSplinters(self, &at, NULL, 12, bottle->mColor, 20.0f);
    self->mBrokenCount++;
    if (self->mBrokenCount > self->mCount / 4) {
        if (self->mQuarterScript != 0) {
            ScriptCall(self->mQuarterScript, NULL);
        }
    } else if (self->mBrokenCount > self->mCount * 3 / 4) {      /* never */
        if (self->mHalfScript != 0) {
            ScriptCall(self->mHalfScript, NULL);
        }
    }
    below = NULL;
    PSVEC4Subtract(&at, &bottle->mPosition, &from);
    any = bottle->mSlices;
    for (count = SLICES(bottle); --count >= 0; any++) {
        if (!IS_HIDDEN(any)) {
            other = slice - 1;
            if (slice != bottle->mSlices && !IS_HIDDEN(other)) {
                while (other != bottle->mSlices - 1 && !IS_HIDDEN(other)) {
                    other->mAct = SliceFollows;
                    other--;
                }
                below = ++other;
                if (STANDS(other)) {
                    other->mAct = SliceSlides;
                    if ((s32)(from.x / 20.0f) != 0) {
                        other->mSpeed.x = 0.05f * -way->z;
                        other->mSpeed.z = 0.05f * way->x;
                        other->mSpeed.x = 0.05f * -from.x;
                        other->mSpin.y = 2.0f * (from.x > 12.8f ? 12.8f : from.x);
                        turn = from.x * from.y / 64.0f;
                        other->mSpin.z = TURN_LIMIT(turn, 0x80);
                    } else {
                        other->mSpeed.x = 0.05f * way->x;
                        other->mSpeed.z = 0.05f * way->z;
                    }
                } else {
                    turn = RANDOM_SPIN;
                    other->mSpin.x = turn - 8;
                    other->mSpin.y = 0;
                    turn = RANDOM_SPIN;
                    other->mSpin.z = turn - 8;
                    other->mSpeed.x = other->mSpeed.z = kNone;
                    other->mSpeed.y = 30.0f;
                    other->mAct = SliceFalls;
                }
            }
            other = slice + 1;
            if (slice != &bottle->mSlices[SLICES(bottle) - 1] && !IS_HIDDEN(other)) {
                if (STANDS(other)) {
                    other->mSpeed.y = 10.0f;
                    turn = from.x / 64.0f;
                    other->mSpin.z = TURN_LIMIT(turn, 0x100);
                } else {
                    turn = RANDOM_SPIN;
                    other->mSpin.x = turn - 8;
                    other->mSpin.y = 0;
                    turn = RANDOM_SPIN;
                    other->mSpin.z = turn - 8;
                    other->mSpeed.y = 30.0f;
                }
                other->mSpeed.x = other->mSpeed.z = kNone;
                other->mAct = SliceFalls;
                from.y = other->mPosition.y;
                at.x = at.z = kNone;
                at.w = kNone;
                at.y = other->mPart->mModel->mMin.y - (below != NULL ? below->mPart->mModel->mMin.y : slice->mPart->mModel->mMin.y);
                MatrixApply(&other->mTarget->mMatrix, &at, &at);
                PSVEC4Add(&other->mPosition, &at, &other->mPosition);
                SlicePlace(other, self->mMap);
                other++;
                while (other != &bottle->mSlices[SLICES(bottle)] && !IS_HIDDEN(other)) {
                    other->mAct = SliceFollows;
                    other++;
                }
            }
            return;
        }
    }
    BottleEnd(bottle);
    bottle->mAct = BottleRests;
}

void BottleTargetHit(Target* attack, Target* target, void* data) {
    BottleSlice* slice = data;
    Vec4* way;

    if (target->mHit & 1) {
        TargetForget(target);
        if (attack->mKind & kBlastKinds) {
            if (slice->mBottle->mAct != NULL || !(target->mFlags & kTargetHasParts)) {
                return;
            }
            way = fn_7F33C2D4(&target->mPosition, attack);
            if (way == NULL) {
                return;
            }
        } else if (attack->mKind & kDirectKinds) {
            way = &attack->mDamage->x00_;
        } else {
            return;
        }
        SliceHit(attack, target, slice, way);
    }
}
