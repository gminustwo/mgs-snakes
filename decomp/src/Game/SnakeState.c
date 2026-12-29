#include "Engine/NameHash.h"
#include "Engine/Object.h"
#include "Engine/Vector.h"
#include "Game/Control.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/MerylAlly.h"
#include "Game/Snake.h"
#include "Game/SnakeOrder.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/WeaponUse.h"
#include "Game/Wolf.h"

/* Small helpers of all that Snake does: his flags, the motions he begins, what he does next. */

#define ALL_BONES 0xFFFFF


void fn_7F28FE10(s32 shows, Object* object, s32 view) {
    s32 hidden = 0x3000;
    u32 i;

    if (view >= 0) {
        hidden = 0x1000 << view;
    }
    if (!shows) {
        object->mParts[11].mFlags |= hidden;
        object->mParts[12].mFlags |= hidden;
        for (i = 0; i < object->mModel->mTurnCount; i++) {
            if (object->mParts[i].mParent == 11 || object->mParts[i].mParent == 12) {
                object->mParts[i].mFlags |= hidden;
            }
        }
    } else {
        object->mParts[11].mFlags &= ~hidden;
        object->mParts[12].mFlags &= ~hidden;
        for (i = 0; i < object->mModel->mTurnCount; i++) {
            if (object->mParts[i].mParent == 11 || object->mParts[i].mParent == 12) {
                object->mParts[i].mFlags &= ~hidden;
            }
        }
    }
}

s32 SnakeSound(s32 sound, const Vec4* at, s32 kind) {
    if (SnakeStatus(0x83, 0) != 0) {
        return SoundStartAt(sound, NULL, kind, 0x2F, 0);
    }
    return SoundStartAt(sound, at, kind, 0x2F, 0);
}

void fn_7F28FF84(void (*fn)(void)) {
    if (lbl_80580B64 != NULL) {
        lbl_80580B64->xffc_ = fn;
    }
}

void fn_7F28FFA0(s32 (*fn)(void)) {
    if (lbl_80580B64 != NULL) {
        lbl_80580B64->x1000_ = fn;
    }
}

void ThreeIntsToFloats(const s32* from, f32* to) {
    s32 i;

    for (i = 0; i < 3; i++) {
        *to++ = *from++;
    }
}

void SnakeSharedSet(u64 bits) {
    fn_7F07AA5C(bits, 0);
}

void SnakeSharedClear(u64 bits) {
    SnakeStatusClear(bits, 0);
}

u64 SnakeSharedHas(u64 bits) {
    return SnakeStatus(bits, 0);
}

void SnakeOwnSet(u64 bits) {
    lbl_80580B64->mStatus |= bits;
}

void SnakeOwnClear(u64 bits) {
    lbl_80580B64->mStatus &= ~bits;
}

void SnakeOwnSet2(u64 bits) {
    lbl_80580B64->mStatus2 |= bits;
}

void SnakeOwnClear2(u64 bits) {
    lbl_80580B64->mStatus2 &= ~bits;
}

u64 SnakeOwnHas(u64 bits) {
    return lbl_80580B64->mStatus & bits;
}

u64 SnakeOwnHas2(u64 bits) {
    return lbl_80580B64->mStatus2 & bits;
}

void fn_7F29015C(SnakeActor* self, s32 xf42) {
    self->xf42_ = xf42;
}

void SnakeSetMotion(SnakeActor* self, s32 motion, s32 start, s32 frames) {
    if (SnakeOwnHas(0x40000000000000LL) != 0) {
        self->mLowMotion = -1;
        SnakeOwnClear(0x40000000000000LL);
    }
    if (self->mLowMotion != motion) {
        fn_7F042C94(&self->mBody, 0, motion, start * 5, ALL_BONES, frames * 5);
        if (frames == 0) {
            self->mBody.mMotion->x24_ = 0;
        }
        self->mLowMotion = motion;
        self->mBody.mMotion->mFlags &= ~kMotionMirrorHigh;
        if (self->mHighMotion == -1) {
            self->mBody.mMotion->mFlags &= ~kMotionMirrorLow;
        }
        if (self->mBody.mMotion->x5c_ != 0) {
            self->mControl.mTurn.y += self->mBody.mMotion->x5c_;
            self->mControl.mRotation.y = self->mControl.mTurn.y;
        }
        self->x4e0_ = lbl_7F493220;
        fn_7F110BF4(self->mBody.mMotion, 5.0f);
        if (SnakeOwnHas(0x800000000000LL) == 0) {
            VibrationControlStart(&self->mVibration, motion, 0);
        }
        if (SnakeOwnHas(0x2000000000000LL) != 0) {
            SnakeOwnClear(0x2000000000000LL);
            SnakeOwnSet(0x10000000000LL);
        }
    }
}

void SnakeSetHighMotion(SnakeActor* self, s32 motion, s32 frames, s32 bones) {
    if (self->mHighMotion == -1 && motion == -1) {
        return;
    }
    self->mHighMotion = motion;
    fn_7F042C94(&self->mBody, 1, motion, 0, bones, frames * 5);
    self->mBody.mMotion->mFlags &= ~kMotionMirrorLow;
    if (motion >= 0) {
        self->mBody.mMotion->x20_ = 2;
    } else {
        if (SnakeOwnHas(0x20000000000000LL) != 0) {
            SnakeOwnClear(0x20000000000000LL);
            if (bones & 1) {
                self->mBody.mMotion->x44_ = self->mBody.mMotion->mHeight;
            }
        }
        self->mBody.mMotion->x20_ = 0;
        self->mBody.mMotion->mStepLayer = 0;
    }
    SnakeOwnClear(0x20000000000LL);
    if (motion >= 0 && bones & 1) {
        self->x4e0_ = lbl_7F493220;
    }
}

void SnakeChangeHighMotion(SnakeActor* self, s32 motion, s32 frames, s32 bones) {
    if (self->mHighMotion != motion) {
        SnakeSetHighMotion(self, motion, frames, bones);
    }
}

void SnakeSetHighMotionAt(SnakeActor* self, s32 motion, s32 start, s32 frames, u64 bones, f32 part) {
    if (self->mHighMotion == -1 && motion == -1) {
        return;
    }
    self->mHighMotion = motion;
    if (start < 0) {
        fn_7F042C94(&self->mBody, 1, motion, 0, bones, frames * 5);
        start = self->mBody.mMotion->mLayers[1].mLength * part;
    } else {
        start *= 5;
    }
    fn_7F042C94(&self->mBody, 1, motion, start, bones, frames * 5);
    self->mBody.mMotion->mFlags &= ~kMotionMirrorLow;
    if (motion >= 0) {
        self->mBody.mMotion->x20_ = 2;
    } else {
        if (SnakeOwnHas(0x20000000000000LL) != 0) {
            SnakeOwnClear(0x20000000000000LL);
            if ((bones & 1) != 0) {
                self->mBody.mMotion->x44_ = self->mBody.mMotion->mHeight;
            }
        }
        self->mBody.mMotion->x20_ = 0;
        self->mBody.mMotion->mStepLayer = 0;
    }
    SnakeOwnClear(0x20000000000LL);
    if (motion >= 0 && (bones & 1) != 0) {
        self->x4e0_ = lbl_7F493220;
    }
}

void SnakeSetMotionAt(SnakeActor* self, s32 motion, s32 frames, f32 part) {
    if (self->mLowMotion != motion) {
        fn_7F042C94(&self->mBody, 0, motion, 0, ALL_BONES, frames * 5);
        if (self->mBody.mMotion->x5c_ != 0) {
            self->mControl.mTurn.y += self->mBody.mMotion->x5c_;
            self->mControl.mRotation.y = self->mControl.mTurn.y;
        }
        fn_7F042C94(&self->mBody, 0, motion, self->mBody.mMotion->mLayers->mLength * part, ALL_BONES, frames * 5);
        if (frames == 0) {
            self->mBody.mMotion->x24_ = 0;
        }
        self->mLowMotion = motion;
        self->mBody.mMotion->mFlags &= ~kMotionMirrorHigh;
        self->x4e0_ = lbl_7F493220;
        fn_7F110BF4(self->mBody.mMotion, 5.0f);
        if (SnakeOwnHas(0x800000000000LL) == 0) {
            VibrationControlStart(&self->mVibration, motion, 0);
        }
    }
}

void SnakeSetLayer(SnakeActor* self, s32 motion, s32 layer, s32 frames, s32 bones, f32 speed) {
    fn_7F042C94(&self->mBody, layer, motion, 0, bones, frames * 5);
    self->mBody.mMotion->mStepLayer = layer;
    self->mBody.mMotion->mLayers[layer].mBones = bones;
    self->mBody.mMotion->mLayers[layer].mSpeed = 5.0f;
}

void SnakeArmsMotion(SnakeActor* self, s32 number) {
    if (self->xf40_ == 2) {
        number += 6;
    }
    if (self->xac0_ != number) {
        self->xac0_ = number;
        self->xac2_ = 0;
        self->xac1_ = 6;
    }
}

void SnakeArmsMotionFrom(SnakeActor* self, s32 number, s32 start, s32 frames) {
    if (self->xac0_ != number || self->xac4_ & 4) {
        self->xac0_ = number;
        self->xac2_ = start;
        self->xac1_ = frames;
    }
}

void SnakeArmsMotionAt(SnakeActor* self, s32 number, s32 frames, f32 part) {
    s32 start;

    if (self->xac0_ != number || self->xac4_ & 4) {
        fn_7F042C94(lbl_80580B5C, 0, number, 0, ALL_BONES, frames * 5);
        start = lbl_80580B5C->mMotion->mLayers->mLength * part;
        self->xac0_ = number;
        self->xac2_ = start;
        self->xac1_ = frames;
    }
}

void SnakeBeginAct(SnakeActor* self, SnakeAct first) {
    SnakeAct act = first;
    if (SnakeOwnHas(0x80000000000000LL) != 0) {
        if (lbl_80580AB0[0] != NULL && act == lbl_7F485D9C[0]) {
            act = lbl_80580AB0[0];
            lbl_80580AB0[0] = NULL;
        } else if (lbl_80580AB0[1] != NULL && act == lbl_7F485D9C[1]) {
            act = lbl_80580AB0[1];
            lbl_80580AB0[1] = NULL;
        } else if (lbl_80580AB0[2] != NULL && act == lbl_7F485D9C[2]) {
            act = lbl_80580AB0[2];
            lbl_80580AB0[2] = NULL;
        }
    }
    self->xa50_ = 0;
    self->mActTime = 0;
    self->mAct = act;
    self->mActName = 0;
    if (SnakeSharedHas(0x21) == 0) {
        self->mSlope = 0;
        self->mLook.x = 0;
    }
    self->mControl.mTurn.z = 0;
    self->xf9c_ = 0;
    self->xa74_ = 0;
    self->xa70_ = 0;
    if (self->xf43_ <= 0) {
        self->xf43_ = 4;
    }
    if (self->mUpperAct == NULL) {
        SnakeArmsMotion(self, 0);
    }
}

void SnakeBeginUpperAct(SnakeActor* self, SnakeAct act) {
    self->xa64_ = 0;
    self->xa5c_ = 0;
    self->mUpperAct = act;
    self->xa7c_ = 0;
    self->xa78_ = 0;
    if (act == NULL) {
        if (self->mHighMotion >= 0 && SnakeOwnHas(0x20000000000LL) == 0) {
            SnakeSetHighMotion(self, -1, 6, self->mBody.mMotion->mLayers[1].mBones);
        }
        SnakeSharedClear(0x800);
        self->xf43_ = 4;
    }
}

void SnakeBeginActNamed(SnakeActor* self, SnakeAct act, const char* name) {
    SnakeBeginAct(self, act);
    self->mActName = NameHash(name);
}

void SnakeNameAct(SnakeActor* self, const char* name) {
    self->mActName = NameHash(name);
}

s32 SnakeActIsNamed(SnakeActor* self, const char* name) {
    return NameHash(name) == self->mActName;
}

void SnakeStopTurning(SnakeActor* self) {
    self->mControl.mTurn.y = self->mControl.mRotation.y;
}

void fn_7F290BE4(const Matrix* matrix, Vec4* to) {
    MatrixGetPlace(matrix, to);
}

void SnakeCornerReset(SnakeActor* self) {
    self->mCornerEye = lbl_7F493220;
    self->mCornerTarget = lbl_7F493220;
}

void fn_7F290C50(s32 part) {
    lbl_80580A8C |= MapBit(part);       /* the parts are numbered like the maps' bits, from 0x40000000 down */
}

void SnakeFindPlace(SnakeActor* self) {
    Vec4 at = self->mControl.mPosition;

    at.y = self->mControl.mGround;
    self->mControl.mPlace = fn_7F1025F8(self->mControl.mMap, &at, self->mControl.mPlace);
}

f32 SnakePartHeight(SnakeActor* self, s32 part) {
    return self->mBody.mObject->mParts[part].mMatrix.mRow[3].y;
}

Matrix* SnakePartMatrix(SnakeActor* self, s32 part) {
    return &self->mBody.mObject->mParts[part].mMatrix;
}

s32 MessageWordOr(Message* message, s32 word, s32 other) {
    if (message->mWordCount >= word + 1) {
        return message->mWords[word];
    }
    return other;
}

s32 SnakeWeaponFlags(SnakeActor* self) {
    if (self->mWeaponKind == NULL) {
        return 0;
    }
    return self->mWeaponKind->mFlags;
}

s32 SnakeItemFlags(SnakeActor* self) {
    if (self->mItemKind == NULL) {
        return 0;
    }
    return self->mItemKind->mFlags;
}

s32 SnakeFrame(SnakeActor* self) {
    return self->mBody.mMotion->mLayers->mTime / 5.0f;
}

s32 SnakeHighFrame(SnakeActor* self) {
    return self->mBody.mMotion->mLayers[1].mTime / 5.0f;
}
