#include "Game/WolfDogs.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Pad.h"
#include "Engine/Transform.h"
#include "Game/Camera.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/HudFlags.h"
#include "Game/Meryl.h"
#include "Game/PadVibration.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/StatusSet.h"
#include "Game/TankCamera.h"
#include "Sound/Voice.h"

/* The wolf dogs: what they have in common, what happens when one is hit, and their first two acts. */

#define ABS(x) ((x) < 0.0f ? -(x) : (x))

enum {
    kPadsHeld = 0x103,              /* Pad.mFlags: Snake stands still meanwhile */
    kDogSteps = 40,                 /* frames from one motion into the next */
    kDogLooksRound = 0x2C, kDogSleeps = 0x2D        /* mSteps in act 0: hit by a dart (a guess) */
};

/* The one that ran at somebody with Meryl's help has been hit: she lets go, and the other two wait again. */
#define DOG_LETS_GO(self, i) \
    if ((self)->mActs[i] == 21 && (self)->x31cc_ == (i)) { \
        (self)->x31cc_ = -1; \
        gMerylHold = 0; \
        (self)->mIsAngry = 0; \
        (self)->x31bc_ = 1; \
        if ((self)->mActs[((i) + 1) % 2] == 14) { \
            (self)->mActs[((i) + 1) % 2] = 3; \
            (self)->mSteps[((i) + 1) % 2] = 0; \
        } \
        if ((self)->mActs[2] == 14) { \
            (self)->mActs[2] = 3; \
            (self)->mSteps[2] = 0; \
        } \
    }

/* The other two stop what they did together with it. */
#define DOGS_PART(self) \
    if ((self)->x31d0_ == 2) { \
        (self)->x31d0_ = 0; \
        if ((self)->x31b8_ == 1) { \
            (self)->mActs[((self)->x31cc_ + 1) % 2] = 5; \
            (self)->mSteps[((self)->x31cc_ + 1) % 2] = 0; \
            (self)->mActs[2] = 5; \
            (self)->mSteps[2] = 0; \
        } else { \
            (self)->mActs[((self)->x31cc_ + 1) % 2] = 3; \
            (self)->mSteps[((self)->x31cc_ + 1) % 2] = 0; \
            (self)->mActs[2] = 3; \
            (self)->mSteps[2] = 0; \
        } \
        (self)->x31cc_ = -1; \
        (self)->mIsAngry = 0; \
        (self)->x31ac_ = 0; \
    }

/* The scene with 2 ends early: the player has the pad again. */
#define DOGS_END_SCENE(self, i, k) \
    if ((i) == 2 && (self)->mActs[2] == 18) { \
        if ((self)->mActs[0] == 18) { \
            (self)->mSteps[0] = 17; \
        } \
        if ((self)->mActs[1] == 18) { \
            (self)->mSteps[1] = 17; \
        } \
        gMerylHold &= ~1; \
        SituationFlagsClear(0x8000); \
        fn_7F02D178(1); \
        for (k = 0; k < 4; k++) { \
            gPads[k].mFlags &= ~kPadsHeld; \
        } \
        HudFlagsClear(0xF); \
        GameStatusClear(0x22000000); \
        (self)->x31d4_ = 0; \
    }

#define DOG_IS_HIT_AWAKE(self, i) \
    fn_7F22DA88((self)->mSigns[i], -1); \
    (self)->x34c8_[i] = 2; \
    (self)->mActsBefore[i] = (self)->mActs[i]; \
    (self)->mActs[i] = 8; \
    (self)->mSteps[i] = 0

#define DOG_DIES(self, i) \
    fn_7F22DA88((self)->mSigns[i], -1); \
    (self)->mActs[i] = 9; \
    (self)->mSteps[i] = 0

#define PLACE_TO_SHORTS(to, from) \
    (to).x = (s32)(from)->x; \
    (to).y = (s32)(from)->y; \
    (to).z = (s32)(from)->z

/* the pad's motors 1 and 2 */
static const u8 sShakes1[4] = { 7, 20, 0, 0 };
static const u8 sShakes2[4] = { 7, 20, 0, 0 };

void fn_7F43D6D0(WolfDogs* self, s32 i, const Vec4* at, s32 sound, s32 volume) {
    Vec4 way;
    s32 voice;

    switch (sound) {
    case 0x7B0: case 0x7B1: case 0x7B2: case 0x7B3: case 0x7B4: case 0x7B5:
    case 0x7BA: case 0x7BB: case 0x7BC: case 0x7BD: case 0x7BE: case 0x7BF: case 0x7C0:
    case 0x7C8: case 0x7C9:
    case 0x7CD:
        if (fn_80051BB0(self->mSounds[i], 0, 0)) {
            fn_80050B54(self->mSounds[i], 5);
        }
        break;
    }
    VecSubtract(at, &gSnakePosition, &way);
    way.y = 0.0f;
    if (VecLength(&way) < 4500.0f) {
        voice = SoundStartAt(sound, at, 1, 0, 0);
    } else {
        voice = SoundStartAt(sound, at, volume, 0, 0);
    }
    switch (sound) {
    case 0x7B0: case 0x7B1: case 0x7B2: case 0x7B3: case 0x7B4: case 0x7B5:
    case 0x7BA: case 0x7BB: case 0x7BC: case 0x7BD: case 0x7BE: case 0x7BF: case 0x7C0:
    case 0x7C8: case 0x7C9:
    case 0x7CD:
        self->mSounds[i] = voice;
        break;
    }
}

void fn_7F43D834(Body* body, Angles* turns) {
    s32 i;

    for (i = 0; i < 28; i++) {
        BodyTurnBone(body, &turns[i], i);
    }
}

void fn_7F43D888(Angles* turn, Angles* goal, s32 share) {
    f32 x, y, z;

    if (share == 0) {
        return;
    }
    turn->x &= 0xFFF;
    turn->y &= 0xFFF;
    turn->z &= 0xFFF;
    goal->x &= 0xFFF;
    goal->y &= 0xFFF;
    goal->z &= 0xFFF;
    x = goal->x - turn->x;
    y = goal->y - turn->y;
    z = goal->z - turn->z;
    if (x >= 2048.0f) {
        turn->x += 0x1000;
    }
    if (y >= 2048.0f) {
        turn->y += 0x1000;
    }
    if (z >= 2048.0f) {
        turn->z += 0x1000;
    }
    if (x <= -2048.0f) {
        goal->x += 0x1000;
    }
    if (y <= -2048.0f) {
        goal->y += 0x1000;
    }
    if (z <= -2048.0f) {
        goal->z += 0x1000;
    }
    turn->y = (goal->y + turn->y * (share - 1)) / share;
    turn->x = (goal->x + turn->x * 7) / 8;
    turn->z = (goal->z + turn->z * 7) / 8;
}

s32 fn_7F43DA60(s32 angle, s32 goal, s32 step) {
    s32 left;

    if (step == 0) {
        return angle;
    }
    goal %= 4096u;
    angle %= 4096u;
    left = angle - goal < 0 ? -(angle - goal) : angle - goal;
    if (left <= 5) {
        return angle;
    }
    if (angle < goal) {
        if (left <= 0x800) {
            angle += step;
            angle &= 0xFFF;
            if (angle > goal) {
                angle = goal;
            }
        } else {
            angle -= step;
            angle &= 0xFFF;
            if (angle < goal) {
                angle = goal;
            }
        }
    } else {
        if (left <= 0x800) {
            angle -= step;
            angle &= 0xFFF;
            if (angle < goal) {
                angle = goal;
            }
        } else {
            angle += step;
            angle &= 0xFFF;
            if (angle > goal) {
                angle = goal;
            }
        }
    }
    return angle;
}

void fn_7F43DAFC(WolfDogs* self) {
    Camera* camera = CameraNew(0x1D5EDE, 0, 1, 0x80);

    self->mCamera = camera;
    if (camera != NULL) {
        CameraSetKind(camera, 1, 0x402);
        CameraSetDistance(camera, 2000);
        CameraSetZoom(camera, 2.0f);
        CameraSetBlend(camera, 0, -1, 0, 0);
        ((Actor*)self->mCamera)->mMessage = NULL;
    }
}

void fn_7F43DB94(const Vec4* at) {
    f32 way;

    way = at->x - gSnakePosition.x;
    if (way > 750.0f || way < -750.0f) {
        return;
    }
    way = at->z - gSnakePosition.z;
    if (way > 750.0f || way < -750.0f) {
        return;
    }
    way = at->y - gSnakePosition.y;
    if (way < -1250.0f || way > 0.0f) {
        return;
    }
    if (!fn_7F10B744(gSnakeControl->mMap, at, &gSnakePosition, 0xF, 0x10, 0x10)) {
        gSnakeStatus |= 0x400000000000LL;
    }
}

s32 fn_7F43DC78(WolfDogs* self) {
    f32 way;

    way = self->x3460_.x - self->mControls[2].mControl.mPosition.x;
    if (way > 750.0f || way < -750.0f) {
        return 0;
    }
    way = self->x3460_.z - self->mControls[2].mControl.mPosition.z;
    if (way > 750.0f || way < -750.0f) {
        return 0;
    }
    way = self->x3460_.y - self->mControls[2].mControl.mPosition.y;
    if (way < -1250.0f || way > 0.0f) {
        return 0;
    }
    return fn_7F10B744(self->mControls[2].mControl.mMap, &self->x3460_, &self->mControls[2].mControl.mPosition, 0xF, 0x10, 0x10) != 0;
}

s32 fn_7F43DD48(WolfDogs* self, s32 i) {
    s32 isFree = 1;

    switch (self->mActs[i]) {
    case 4:
    case 8: case 9: case 10: case 11: case 12: case 13:
    case 15:
        isFree = 0;
        break;
    }
    switch (self->mSteps[i]) {
    case kDogLooksRound:
    case kDogSleeps:
        isFree = 0;
        break;
    }
    if (self->mIsGone[i]) {
        isFree = 0;
    }
    if (self->mIsAngry) {
        isFree = 0;
    }
    return isFree;
}

s32 fn_7F43DDD4(s32 target) {
    switch (target) {
    case 0:
        return 16;
    case 1:
        return 0;
    case 2:
        return 2;
    case 3:
        return 3;
    case 4:
        return 9;
    case 5:
        return 8;
    case 6:
        return 13;
    case 7:
        return 12;
    case 8:
        return 25;
    case 9:
        return 20;
    }
    return -1;
}

static void DogHit(Target* attack, Target* target, void* data) {
    s32 i;
    WolfDogs* self = data;

    for (i = 0; i < self->mLast + 1; i++) {
        if (&self->mTargets[i] == target) {
            break;
        }
    }
    if (!(attack->mKind & 0x32300000000LL)) {
        target->mHit &= ~1LL;
        return;
    }
    DOG_LETS_GO(self, i);
    if ((target->mHit & 1) && self->x3128_[i] <= 0 && self->mActs[i] != 9) {
        self->x3128_[i] = 120;
        if (self->mActs[2] == 14 && (gMerylHold & 1)) {
            gMerylHold &= ~1;
            gMerylHold |= 2;
        }
        if (i != 2 && self->mSteps[i] == 0x25) {
            target->mHit &= ~1LL;
            return;
        }
        if (attack->mKind & 0x2200000000LL) {
            SoundPlayFull(&self->mControls[i].mControl.mPosition, 0x35);
        } else if (attack->mKind & 0x30100000000LL) {
            SoundPlayFull(&self->mControls[i].mControl.mPosition, 0x34);
        }
        if (attack->mKind & 0x2FFFFFFFFLL) {
            if (TargetHurt(attack, target)) {
                target->x80_.x = self->mControls[i].mControl.mPosition.x;
                target->x80_.y = self->mControls[i].mControl.mPosition.y;
                target->x80_.z = self->mControls[i].mControl.mPosition.z;
                target->x80_.w = 0.0f;
                target->mDamage->x00_.x = attack->mDamage->x00_.x;
                target->mDamage->x00_.y = attack->mDamage->x00_.y;
                target->mDamage->x00_.z = attack->mDamage->x00_.z;
                ActorLink(self, fn_7F1E50F0(&target->mMatrix, &target->x80_, &target->mDamage->x00_, 0, 0));
                fn_7F43F738(self, 28, i);
            }
            if (target->mDamage->mLife < 0 && i != 2) {
                DOG_DIES(self, i);
            } else {
                fn_7F22DA88(self->mSigns[i], -1);
                if (attack->mKind & 0x30100000000LL) {
                    self->x34c8_[i] = 1;
                    self->x3128_[i] = 0;
                } else {
                    self->x34c8_[i] = 2;
                }
                self->mActsBefore[i] = self->mActs[i];
                self->mActs[i] = 8;
                self->mSteps[i] = 0;
                DOGS_PART(self);
            }
        }
    } else {
        target->mHit &= ~1LL;
    }
}

static void DogPartHit(Target* attack, Target* target, WolfDogs* self) {
    s32 i;
    s32 part;

    for (i = 0; i < self->mLast + 1; i++) {
        part = -1;
        if (&self->mHeadTargets[i] == target) {
            break;
        }
        for (part = 0; part < 10; part++) {
            if (&self->mParts[i][part] == target) {
                break;
            }
        }
        if (part < 10) {
            break;
        }
    }
    if (attack->mKind & 0x32300000000LL) {
        target->mHit &= ~1LL;
        return;
    }
    DOG_LETS_GO(self, i);
    if ((target->mHit & 1) && self->x3128_[i] <= 0 && self->mActs[i] != 9) {
        self->x3128_[i] = 120;
        if (self->mActs[2] == 14 && (gMerylHold & 1)) {
            gMerylHold &= ~1;
            gMerylHold |= 2;
        }
        if (i != 2 && self->mSteps[i] == 0x25) {
            target->mHit &= ~1LL;
            return;
        }
        if ((attack->mKind & 0x800) || (attack->mKind & 0x400000000000LL)) {
            if (self->mSteps[i] == kDogLooksRound || self->mSteps[i] == kDogSleeps) {
                target->mHit &= ~1LL;
                return;
            }
            DOGS_END_SCENE(self, i, part);
            self->x3134_[i] = 400;
            self->mActs[i] = 4;
            self->mSteps[i] = 0;
            DOGS_PART(self);
        }
        if ((attack->mKind & 2) || (attack->mKind & 0x80000)) {
            if (part > 0) {
                fn_7F12BFFC(&self->mBodies[i], fn_7F43DDD4(part), &target->x80_);
            }
            DOGS_END_SCENE(self, i, part);
            if (self->mSteps[i] == kDogLooksRound || self->mSteps[i] == kDogSleeps) {
                self->mTimes[i] = self->mSleepTime;
            } else if ((self->mActs[i] == 0 && (self->mSteps[i] == 0x1B || self->mSteps[i] == 0x20 || self->mSteps[i] == 0x21
                        || self->mSteps[i] == 0x22)) || self->mActs[i] == 4) {
                self->x30ec_[i] = 0;
                self->mTimes[i] = self->mSleepTime;
                self->mActs[i] = 0;
                if (self->mMotionNumbers[i] == 15) {
                    self->mSteps[i] = kDogLooksRound;
                } else {
                    self->mSteps[i] = kDogSleeps;
                }
            } else {
                self->mActs[i] = 0;
                self->mSteps[i] = kDogLooksRound;
            }
            DOGS_PART(self);
        } else if (attack->mKind & 0x10000000000000LL) {
            target->mHit &= ~1LL;
            self->mActs[i] = 16;
            self->mSteps[i] = 0;
        } else if (attack->mKind & 0xFFFFFFFFLL) {
            if (TargetHurt(attack, target)) {
                if (attack->mKind & 0x203E0) {
                    target->x80_.x = self->mControls[i].mControl.mPosition.x;
                    target->x80_.y = self->mControls[i].mControl.mPosition.y;
                    target->x80_.z = self->mControls[i].mControl.mPosition.z;
                    target->x80_.w = 0.0f;
                }
                target->mDamage->x00_.x = attack->mDamage->x00_.x;
                target->mDamage->x00_.y = attack->mDamage->x00_.y;
                target->mDamage->x00_.z = attack->mDamage->x00_.z;
                ActorLink(self, fn_7F1E50F0(&target->mMatrix, &target->x80_, &target->mDamage->x00_, 2, 0));
                fn_7F43F738(self, 28, i);
            }
            DOGS_END_SCENE(self, i, part);
            if (i == 2) {
                DOG_IS_HIT_AWAKE(self, i);
            } else {
                if (target->mDamage->mLife < 0) {
                    DOG_DIES(self, i);
                } else if (((attack->mKind & 0x800000004801CLL) || (attack->mKind & 0x203E0))
                           && (self->mSteps[i] == kDogLooksRound || self->mSteps[i] == kDogSleeps || self->mActs[i] == 4
                               || (self->mActs[i] == 0 && (self->mSteps[i] == 0x1B || self->mSteps[i] == 0x20 || self->mSteps[i] == 0x21
                                                           || self->mSteps[i] == 0x22)))) {
                    DOG_DIES(self, i);
                } else if ((attack->mKind & 0x800000004801CLL) && part == 0) {
                    DOG_DIES(self, i);
                } else {
                    DOG_IS_HIT_AWAKE(self, i);
                }
                DOGS_PART(self);
            }
        }
    } else {
        target->mHit &= ~1LL;
    }
}

static void DogHasBitten(Target* attack, Target* target, WolfDogs* self) {
    if (target->mHit & 1) {
        if (gMerylHold & 1) {
            self->x31bc_ = 9;
        }
        if (!(gSnakeStatus & 0x20)) {
            SoundPlay(0, 0x3F, 0x6DB);
        }
    }
}

void fn_7F43EF58(WolfDogs* self, s32 i) {
    s32 time = self->mFrames[i] % 64;

    switch (i) {
    case 0:
    case 1:
        if (time == 0 || time == 30) {
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7CA, 0);
        }
        break;
    case 2:
        if (time == 0 || time == 30 || time == 14 || time == 46) {
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7CC, 0);
        }
        break;
    }
}

void fn_7F43F010(WolfDogs* self, s32 i) {
    if (self->mFrames[i] % 16 == 0) {
        switch (i) {
        case 0:
        case 1:
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7CB, 0);
            break;
        }
    }
}

void fn_7F43F07C(WolfDogs* self, s32 i) {
    self->mIsShown[i] = 0;
    self->mBodies[i].mObject->mFlags |= 0x3000;
}

void fn_7F43F0A8(WolfDogs* self, s32 i) {
    self->mIsShown[i] = 1;
    self->mBodies[i].mObject->mFlags &= ~0x3000;
}

void fn_7F43F0D4(WolfDogs* self) {
    if (self->x3448_ > 0) {
        NewPadVibration(sShakes1, 1);
        NewPadVibration(sShakes2, 2);
        self->x3448_--;
    } else {
        self->x3448_ = 0;
    }
}

/* Of two that meet one goes aside. */
#define DOG_STEPS(self, k, axis, way) \
    if ((self)->mControls[k].mControl.mWallCount) { \
        (self)->mControls[k].mControl.mStep.axis way 20.0f; \
        (self)->mTimes[k] = (RandomUnsigned(128) + 30) * 2; \
    }

void fn_7F43F140(WolfDogs* self, s32 i) {
    if (self->mActs[i] == 0x25) {
        return;
    }
    if (self->mApart[0] > 500) {
        return;
    }
    if ((gState->mPlace[0] > -3500 && gState->mPlace[0] < 7000 && gState->mPlace[2] > 2000 && gState->mPlace[2] < 7500)
        || (gState->mPlace[0] > -14000 && gState->mPlace[0] < -4000 && gState->mPlace[2] > -2000 && gState->mPlace[2] < 8000)) {
        if (ABS(self->mControls[0].mControl.mPosition.x - self->mControls[1].mControl.mPosition.x) < 500.0f) {
            if (self->mControls[0].mControl.mPosition.x < self->mControls[1].mControl.mPosition.x) {
                DOG_STEPS(self, 0, x, -=);
                DOG_STEPS(self, 1, x, +=);
            } else {
                DOG_STEPS(self, 0, x, +=);
                DOG_STEPS(self, 1, x, -=);
            }
        }
    } else if (gState->mPlace[0] > 2000 && gState->mPlace[0] < 10000 && gState->mPlace[2] > -2000 && gState->mPlace[2] < 1500) {
        if (ABS(self->mControls[0].mControl.mPosition.z - self->mControls[1].mControl.mPosition.z) < 500.0f) {
            if (self->mControls[0].mControl.mPosition.z < self->mControls[1].mControl.mPosition.z) {
                DOG_STEPS(self, 0, z, -=);
                DOG_STEPS(self, 1, z, +=);
            } else {
                DOG_STEPS(self, 0, z, +=);
                DOG_STEPS(self, 1, z, -=);
            }
        }
    }
}

void fn_7F43F440(WolfDogs* self) {
    Message* message;
    s32 i;
    s32 k;
    s32 count;

    for (i = -1; i < self->mLast; i++) {
        if (i < 0) {
            count = MessagesFor(self->mName, &message);
        } else {
            count = MessagesFor(self->mControls[i].mControl.mName, &message);
        }
        while (count-- > 0) {
            switch (message->mWords[0]) {
            case 0:
                self->x31b8_ = 1;
                if (self->x3488_ < 20) {
                    self->x31bc_ = 1;
                    for (k = 0; k < kWolfDogs; k++) {
                        if (!self->mIsGone[k] && self->mActs[k] != 17) {
                            self->mActs[k] = 5;
                            self->mSteps[k] = 0;
                            self->mControls[k].mControl.mPosition.x = RandomSigned(0x400) + 10000;
                            self->mControls[k].mControl.mPosition.y = 1000.0f;
                            self->mControls[k].mControl.mPosition.z = -RandomUnsigned(0x400);
                        }
                    }
                }
                break;
            case 2:
                self->x31b8_ = 1;
                for (k = 0; k < kWolfDogs; k++) {
                    if (!self->mIsGone[k] && self->mActs[k] != 9 && self->mActs[k] != 15) {
                        self->mActs[k] = 5;
                        self->mSteps[k] = 0;
                        if (self->mControls[k].mControl.mPosition.x < 6000.0f || self->mControls[k].mControl.mPosition.z > -1500.0f) {
                            self->mControls[k].mControl.mPosition.x = k * 500 + 8500;
                            self->mControls[k].mControl.mPosition.y = 1000.0f;
                            self->mControls[k].mControl.mPosition.z = k * 500 - 1500;
                        }
                    }
                }
                break;
            case 3:
                self->x3460_.x = message->mWords[1];
                self->x3460_.y = message->mWords[2];
                self->x3460_.z = message->mWords[3];
                self->x345c_ = 1;
                break;
            }
            message++;
        }
    }
}

void fn_7F43F738(WolfDogs* self, s32 count, s32 i) {
    Angles* turn = self->mTurns[i];
    s32 k;

    for (k = 0; k < count; k++) {
        *turn++ = gNoAngles;
    }
}

#define DOG_STANDS_UP(self, step, i, control) \
    (self)->mSteps[i] = step; \
    (self)->xd74_[i] = (control)->mPosition; \
    (control)->mTurn.y = fn_7F43DA60((control)->mRotation.y, (self)->mToSnake[i].y, 0x200); \
    (self)->mTimes[i] = (i) * 120 + 20

#define DOG_BEGINS(self, act, i) \
    (self)->mActs[i] = act; \
    (self)->mSteps[i] = 0

s32 fn_7F43F774(WolfDogs* self, s32 step, s32 i) {
    Control* control = &self->mControls[i].mControl;

    if (control->mPosition.x > -14000.0f && control->mPosition.x < -4000.0f && control->mPosition.z > -2000.0f
        && control->mPosition.z < 8000.0f) {
        if (gSnakeStatus & 0x402) {
            if ((gSnakeStatus & 2) && self->x31cc_ >= 0) {
                if (gState->mPlace[2] > 1750 && gState->mPlace[2] < 3600 && gState->mPlace[0] < -3500) {
                    if (self->mDistances[i] < 3000) {
                        self->x31bc_ = 10;
                        self->mActs[self->x31cc_] = 21;
                        self->mSteps[self->x31cc_] = 0;
                    }
                } else {
                    DOG_STANDS_UP(self, step, i, control);
                }
            } else {
                DOG_STANDS_UP(self, step, i, control);
            }
            return 1;
        }
        if (control->mPosition.z < 3000.0f && gState->mPlace[2] > 2000 && self->mActs[i] != 3
            && (self->x31cc_ == i || self->x31cc_ < 0)) {
            DOG_BEGINS(self, 10, i);
            return 1;
        }
        if (control->mPosition.z > 2000.0f && gState->mPlace[2] < 2000) {
            DOG_BEGINS(self, 11, i);
            return 1;
        }
    } else if (control->mPosition.x > 2000.0f && control->mPosition.x < 10000.0f && control->mPosition.z > -2000.0f
               && control->mPosition.z < 1500.0f) {
        if (gSnakeStatus & 0x400) {
            DOG_STANDS_UP(self, step, i, control);
            return 1;
        }
        if (control->mPosition.x < 6500.0f && (gState->mPlace[0] > 6000 || self->x31cc_ == i) && gState->mPlace[2] < 2000
            && self->mActs[i] != 12 && self->mActs[i] != 3) {
            DOG_BEGINS(self, 12, i);
            return 1;
        }
        if (control->mPosition.x > 5500.0f && gState->mPlace[0] < 6000 && gState->mPlace[2] < 2000 && self->mActs[i] != 13
            && (self->x31cc_ == i || self->x31cc_ < 0)) {
            DOG_BEGINS(self, 13, i);
            return 1;
        }
    } else if (control->mPosition.x > -500.0f && control->mPosition.x < 3500.0f && control->mPosition.z > 500.0f
               && control->mPosition.z < 2000.0f) {
        DOG_STANDS_UP(self, step, i, control);
        return 2;
    }
    return 0;
}

void fn_7F43FCAC(WolfDogs* self, s32 i) {
    if (self->x31bc_ >= 2 || self->mScene != 0 || self->x31cc_ >= 0) {
        return;
    }
    if (((gState->mItem == 0x29 || (gState->mItem == 16 && (self->mItemsMarked & 1)) || (gState->mItem == 22 && (self->mItemsMarked & 2))
          || (gState->mItem == 23 && (self->mItemsMarked & 4))) && self->x3068_[i] <= 0 && self->x31b8_ != 1) || self->x31b8_ == 1) {
        self->x3068_[i] = (RandomUnsigned(64) + 30) * 2;
        if (self->x3134_[i] == 0 && self->mIsTame[i] == 0 && self->mSteps[i] != kDogLooksRound && self->mSteps[i] != kDogSleeps
            && self->mActs[i] != 17 && self->mActs[i] != 18 && self->mActs[i] != 4 && self->mActs[i] != 22) {
            self->mIsTame[i] = 1;
            self->mActs[i] = 5;
            self->mSteps[i] = 0;
            fn_7F43F738(self, 28, i);
        }
    } else if (self->x3134_[i] == 0 && self->mIsTame[i] == 1 && self->x3158_[i] <= 0 && self->x3068_[i] <= 0 && self->mActs[i] != 3) {
        self->x3068_[i] = (RandomUnsigned(64) + 30) * 2;
        self->mIsTame[i] = 0;
        self->x3158_[i] = 0;
        self->mActs[i] = 3;
        self->mSteps[i] = 0;
        fn_7F43F738(self, 28, i);
    }
}

void fn_7F43FE98(WolfDogs* self) {
    if (gPads[0].mPressed) {
        self->x31b0_++;
    } else {
        self->x31b0_ = 0;
    }
}

void fn_7F43FEC8(WolfDogs* self, s32 i, s32 force) {
    Target* attack;
    Control* control;
    s32 most;

    if (gSnakeStatus & 0x10000000200LL) {
        return;
    }
    control = &self->mControls[i].mControl;
    attack = &self->mAttacks[i];
    attack->mDamage->mForce = force;
    most = 1;
    if (ABS(control->mStep.x) > 1.0f) {
        most = ABS(control->mStep.x);
    }
    if (ABS(control->mStep.y) > most) {
        most = ABS(control->mStep.y);
    }
    if (ABS(control->mStep.z) > most) {
        most = ABS(control->mStep.z);
    }
    if (most > 128) {
        attack->mDamage->x00_.x = (s32)(128.0f * control->mStep.x / most);
        attack->mDamage->x00_.y = (s32)(128.0f * control->mStep.y / most);
        attack->mDamage->x00_.z = (s32)(128.0f * control->mStep.z / most);
    } else {
        attack->mDamage->x00_ = control->mStep;
    }
    TargetSetPlace(attack, &control->mPosition, gCurrentMap);
    TargetAdd(attack);
}

s32 fn_7F440198(WolfDogs* self, s32 i) {
    if (i == 0 || (i == 1 && self->mApart[0] < 2000)) {
        return 1;
    }
    return 0;
}

void fn_7F4401C4(WolfDogs* self, s32 i, s32 force) {
    Target* attack;
    s32 push;

    if (gSnakeStatus & 0x10000000200LL) {
        return;
    }
    push = 32;
    attack = &self->mAttacks[i];
    attack->mDamage->mForce = force;
    if (i == 2) {
        push = 12;
    }
    attack->mDamage->x00_.x = RandomUnsigned(push);
    attack->mDamage->x00_.y = RandomUnsigned(push);
    attack->mDamage->x00_.z = RandomUnsigned(push);
    TargetSetPlace(attack, &gSnakePosition, gCurrentMap);
    TargetAdd(attack);
}

s32 fn_7F440300(Angles* from, Angles* to, Angles* turn) {
    Angles way;
    s32 length;
    s32 y;

    ShortsSubtract(&to->x, &from->x, &way.x);
    turn->y = YawOf(way.x, way.z) & 0xFFF;
    y = way.y;
    way.y = 0;
    length = ShortsLength(&way.x);
    turn->x = YawOf(length, y) & 0xFFF;
    turn->x -= 0x400;
    turn->z = 0;
    return length;
}

static void DogBeginMotion(WolfDogs* self, s32 i, s32 motion) {
    if (i != 2) {
        self->mControls[i].mControl.x40_ = 550;
    } else {
        self->mControls[i].mControl.x40_ = 250;
    }
    switch (motion) {
    case 0:
    case 2: case 3: case 4: case 5: case 6: case 7: case 8: case 9:
    case 17: case 18: case 19:
    case 21: case 22: case 23: case 24: case 25:
    case 29:
        self->mIsShown[i] = 1;
        break;
    case 1:
    case 10: case 11: case 12: case 13: case 14: case 15: case 16:
    case 20:
    case 26: case 27:
        self->mIsShown[i] = 0;
        break;
    case 28:
        break;
    }
    if (motion == 1 || motion == 12) {
        self->x3074_[i]++;
    } else {
        self->x3074_[i] = 0;
    }
}

void fn_7F44043C(WolfDogs* self, s32 i) {
    Angles head;
    Angles goal;
    s32 half;

    self->x34b0_[i] = self->mTurns[i][15].x;
    self->x34bc_[i] = self->mTurns[i][16].x;
    if (self->mMotionNumbers[i] == 11 || self->mMotionNumbers[i] == 20) {
        goal = gNoAngles;
        if (self->mDistances[i] > 4000) {
            self->mTurns[i][15].x = 0;
            self->mTurns[i][15].x = 0;
        } else {
            PLACE_TO_SHORTS(head, &self->mBodies[i].mObject->mParts[16].mMatrix.mRow[3]);
            fn_7F440300(&head, &goal, &head);
            half = head.x / 2;
            self->mTurns[i][15].x = (half + self->x34b0_[i] * 15) / 16;
            self->mTurns[i][16].x = (half + self->x34bc_[i] * 15) / 16;
        }
    }
}

void fn_7F440560(WolfDogs* self, s32 i, s32 kind) {
    if (self->x3058_[i] > 0) {
        return;
    }
    self->x3058_[i] = 120;
    switch (i) {
    case 0:
        if (kind == 8) {
            fn_7F22DA88(self->mSigns[i], 0x30008008);
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B0, 0);
        } else {
            fn_7F22DA88(self->mSigns[i], 0xA0008000);
        }
        break;
    case 1:
        if (kind == 8) {
            fn_7F22DA88(self->mSigns[i], 0x30008008);
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7BC, 0);
        } else {
            fn_7F22DA88(self->mSigns[i], 0xA0008000);
        }
        break;
    case 2:
        if (kind == 8) {
            fn_7F22DA88(self->mSigns[i], 0x30008018);
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7BE, 0);
        } else {
            fn_7F22DA88(self->mSigns[i], 0xA0008010);
        }
        break;
    }
}

void fn_7F4406B8(WolfDogs* self, s32 i, s32 maps) {
    Target* head;
    Vec4 size;
    Vec4 part;
    Vec4 bite;
    Vec4 offset;
    Target* target;
    s32 k;

    if (i == 2) {
        size.x = 300.0f;
        size.y = 1000.0f;
        size.z = 300.0f;
        part.x = 100.0f;
        part.y = 250.0f;
        part.z = 300.0f;
        bite.x = 40.0f;
        bite.y = 200.0f;
        bite.z = 40.0f;
        offset.x = 0.0f;
        offset.y = -120.0f;
        offset.z = -50.0f;
    } else {
        size.x = 500.0f;
        size.y = 1000.0f;
        size.z = 500.0f;
        part.x = 200.0f;
        part.y = 340.0f;
        part.z = 600.0f;
        bite.x = 500.0f;
        bite.y = 500.0f;
        bite.z = 500.0f;
        offset.x = 0.0f;
        offset.y = -120.0f;
        offset.z = -50.0f;
    }
    TargetInit(&self->mTargets[i], 0x2005001, maps, 2, &size, &lbl_7F493220);
    TargetSetDamage(&self->mTargets[i], &self->x15f0_[i], 1, self->mLifeMost, 0, 2, &lbl_7F493220);
    TargetSetFunc(&self->mTargets[i], (TargetFunc)DogHit, self);
    head = &self->mHeadTargets[i];
    TargetInit(head, 0x2004001, maps, 2, &part, &offset);
    TargetSetDamage(head, &self->x15f0_[i], 1, self->mLifeMost, 0, 2, &lbl_7F493220);
    TargetSetFunc(head, (TargetFunc)DogPartHit, self);
    for (k = 0; k < 10; k++) {
        target = &self->mParts[i][k];
        offset.x = 0.0f;
        offset.y = 0.0f;
        offset.z = 0.0f;
        if (i != 2) {
            switch (k) {
            case 0:
                part.x = 125.0f;
                part.z = 160.0f;
                part.y = 115.0f;
                offset.x = 0.0f;
                offset.z = 100.0f;
                offset.y = 0.0f;
                break;
            case 1:
                part.x = 150.0f;
                part.y = 155.0f;
                part.z = 275.0f;
                offset.x = 0.0f;
                offset.z = -150.0f;
                offset.y = -15.0f;
                break;
            case 2:
                part.x = 150.0f;
                part.y = 25.0f;
                part.z = 125.0f;
                offset.x = 0.0f;
                offset.z = 10.0f;
                offset.y = -150.0f;
                break;
            case 3:
                part.x = 150.0f;
                part.y = 110.0f;
                part.z = 125.0f;
                offset.x = 0.0f;
                offset.z = 0.0f;
                offset.y = -10.0f;
                break;
            case 4:
                part.x = 50.0f;
                part.z = 50.0f;
                part.y = 120.0f;
                offset.x = 0.0f;
                offset.z = 0.0f;
                offset.y = -50.0f;
                break;
            case 5:
                part.x = 70.0f;
                part.z = 80.0f;
                part.y = 100.0f;
                offset.x = 0.0f;
                offset.z = -15.0f;
                offset.y = 20.0f;
                break;
            case 6:
                part.x = 60.0f;
                part.z = 60.0f;
                part.y = 175.0f;
                offset.x = 0.0f;
                offset.z = 0.0f;
                offset.y = -50.0f;
                break;
            case 7:
                part.x = 70.0f;
                part.z = 80.0f;
                part.y = 100.0f;
                offset.x = 0.0f;
                offset.z = -15.0f;
                offset.y = 20.0f;
                break;
            case 8:
                part.x = 40.0f;
                part.z = 40.0f;
                part.y = 175.0f;
                offset.x = 0.0f;
                offset.z = 0.0f;
                offset.y = -125.0f;
                break;
            case 9:
                part.x = 40.0f;
                part.z = 40.0f;
                part.y = 175.0f;
                offset.x = 0.0f;
                offset.z = 0.0f;
                offset.y = -125.0f;
                break;
            }
        } else {
            switch (k) {
            case 0:
                part.x = 65.0f;
                part.z = 90.0f;
                part.y = 75.0f;
                offset.x = 0.0f;
                offset.z = 50.0f;
                offset.y = 0.0f;
                break;
            case 1:
                part.x = 75.0f;
                part.y = 110.0f;
                part.z = 125.0f;
                offset.x = 0.0f;
                offset.z = -125.0f;
                offset.y = -25.0f;
                break;
            case 2:
                part.x = 75.0f;
                part.y = 25.0f;
                part.z = 75.0f;
                offset.x = 0.0f;
                offset.z = -5.0f;
                offset.y = -100.0f;
                break;
            case 3:
                part.x = 75.0f;
                part.y = 90.0f;
                part.z = 70.0f;
                offset.x = 0.0f;
                offset.z = 0.0f;
                offset.y = -10.0f;
                break;
            case 4:
                part.x = 30.0f;
                part.z = 30.0f;
                part.y = 110.0f;
                offset.x = 0.0f;
                offset.z = 0.0f;
                offset.y = -10.0f;
                break;
            case 5:
                part.x = 45.0f;
                part.z = 45.0f;
                part.y = 60.0f;
                offset.x = 0.0f;
                offset.z = 0.0f;
                offset.y = 0.0f;
                break;
            case 6:
                part.x = 30.0f;
                part.z = 30.0f;
                part.y = 80.0f;
                offset.x = 0.0f;
                offset.z = 0.0f;
                offset.y = -10.0f;
                break;
            case 7:
                part.x = 45.0f;
                part.z = 45.0f;
                part.y = 60.0f;
                offset.x = 0.0f;
                offset.z = 0.0f;
                offset.y = 0.0f;
                break;
            case 8:
                part.x = 25.0f;
                part.z = 25.0f;
                part.y = 90.0f;
                offset.x = 0.0f;
                offset.z = 0.0f;
                offset.y = -70.0f;
                break;
            case 9:
                part.x = 25.0f;
                part.z = 25.0f;
                part.y = 90.0f;
                offset.x = 0.0f;
                offset.z = 0.0f;
                offset.y = -70.0f;
                break;
            }
        }
        TargetInit(target, 0x2004001, maps, 2, &part, &offset);
        TargetSetDamage(target, &self->x15f0_[i], 1, self->mLifeMost, 0, 2, &lbl_7F493220);
        TargetSetFunc(target, (TargetFunc)DogPartHit, self);
    }
    TargetAddParts(head, self->mParts[i], 10, 0);
    TargetInit(&self->mAttacks[i], 0x1000001, maps, 1, &bite, &lbl_7F493220);
    TargetSetName(&self->mAttacks[i], 0xB23BC2);
    if (i == 2) {
        TargetSetKind(&self->mAttacks[i], 0x203E0);
    } else {
        TargetSetKind(&self->mAttacks[i], 0x2000000000000000LL);
    }
    TargetSetDamage(&self->mAttacks[i], &self->x1650_[i], 0, 0, 0, 2, &lbl_7F493220);
    TargetSetFunc(&self->mAttacks[i], (TargetFunc)DogHasBitten, self);
}

void fn_7F440F80(WolfDogs* self, s32 i) {
    Matrix matrix;
    Control* control = &self->mControls[i].mControl;
    Target* part = self->mParts[i];
    Body* body = &self->mBodies[i];
    s32 k;

    TransformMake(&control->mPosition, &control->mRotation);
    TransformGet2(&matrix);
    TargetSetMatrix(&self->mTargets[i], &matrix, gCurrentMap);
    TargetSetMatrix(&self->mHeadTargets[i], &matrix, gCurrentMap);
    for (k = 0; k < 10; k++, part++) {
        TransformSet(&body->mObject->mParts[fn_7F43DDD4(k)].mMatrix);
        TransformGet2(&matrix);
        TargetSetMatrix(part, &matrix, gCurrentMap);
    }
}

void fn_7F441060(s32* value, s32 goal, s32 share) {
    *value = (goal + *value * (share - 1)) / share;
}

void fn_7F44107C(WolfDogs* self, s32 i) {
    self->mMarks[i].mAngle = self->mControls[i].mControl.mRotation.y + self->mTurns[i][16].y;
    if (i != 2) {
        self->mMarks[i].mLength = 2500.0f;
    } else {
        self->mMarks[i].mLength = 3500.0f;
    }
    if (self->mScene == 0) {
        GameStatusSet(0x90);
        GameStatus2Set(0x90);
    }
}

void fn_7F441100(WolfDogs* self, s32 i) {
    self->mMarks[i].mAngle = self->mControls[i].mControl.mRotation.y + self->mTurns[i][16].y;
}

#define DOG_PLAYS_ANOTHER(self, motion, i) \
    (((i) != 2 && (self)->mMotionNumbers[i] != (self)->mMotionTable[motion]) || ((i) == 2 && (self)->mMotionNumbers[i] != (self)->mMotionTable2[motion]))

#define DOG_MOTION_ENDED(self, i) ((self)->mBodies[i].mMotion->mLayers->mFlags & 4)

void fn_7F44112C(WolfDogs* self, s32 motion, s32 step, s32 i) {
    if (DOG_PLAYS_ANOTHER(self, motion, i)) {
        DogBeginMotion(self, i, motion);
        fn_7F441228(self, motion, kDogSteps, i);
    } else if (DOG_MOTION_ENDED(self, i)) {
        if (motion != 13) {
            self->x308c_[i] = -1;
        } else {
            self->x308c_[i] = 0;
        }
        self->mSteps[i] = step;
    }
}

void fn_7F441228(WolfDogs* self, s32 motion, s32 frames, s32 i) {
    if (i == 2) {
        self->mMotionNumbers[i] = self->mMotionTable2[motion];
    } else {
        self->mMotionNumbers[i] = self->mMotionTable[motion];
    }
    fn_7F042C94(&self->mBodies[i], 0, self->mMotionNumbers[i], 0, 0xFFFFFF, frames);
}

void fn_7F4412B8(WolfDogs* self, s32 motion, s32 motion2, s32 step, s32 i) {
    if (DOG_PLAYS_ANOTHER(self, motion, i)) {
        fn_7F441228(self, motion, kDogSteps, i);
    } else if (DOG_MOTION_ENDED(self, i)) {
        if (motion != 13) {
            self->x308c_[i] = -1;
        } else {
            self->x308c_[i] = 0;
        }
        fn_7F441228(self, motion2, kDogSteps, i);
        self->mSteps[i] = step;
    }
}

void fn_7F4413B4(WolfDogs* self, s32 motion, s32 step, s32 rareStep, s32 i, s32 chance) {
    if (DOG_PLAYS_ANOTHER(self, motion, i)) {
        DogBeginMotion(self, i, motion);
        fn_7F441228(self, motion, kDogSteps, i);
    } else if (DOG_MOTION_ENDED(self, i)) {
        if (motion != 13) {
            self->x308c_[i] = -1;
        } else {
            self->x308c_[i] = 0;
        }
        if (RandomUnsigned(chance)) {
            self->mSteps[i] = step;
        } else {
            self->mSteps[i] = rareStep;
        }
    }
}

s32 fn_7F4414D8(WolfDogs* self, s32 i) {
    Control* control;
    RadarMark* mark;

    if (self->mScene == 0 && gState->mPlace[0] > -3500 && gState->mPlace[0] < 7000 && gState->mPlace[2] > 2000
        && gState->mPlace[2] < 7500) {
        return 0;
    }
    control = &self->mControls[i].mControl;
    mark = &self->mMarks[i];
    if (control->mMapBit != lbl_80580AA8) {
        return 0;
    }
    if (gState->mPlace[2] > 2000 && self->mIsAngry == 0 && self->x31cc_ < 0) {
        return 0;
    }
    if ((gSnakeStatus & 2) && self->x31cc_ < 0) {
        return 0;
    }
    if (self->mSteps[i] == kDogLooksRound || self->mSteps[i] == kDogSleeps) {
        return 0;
    }
    if ((i != 2 && self->mDistances[i] > 1000) || (i == 2 && self->mDistances[i] > 1500)) {
        if (self->mDistances[i] > mark->mLength) {
            return 0;
        }
        /* the game compares the angle with the length too, not with mWidth */
        if (AngleBetween(mark->mAngle, self->mToSnake[i].y) > mark->mLength) {
            return 0;
        }
    }
    if (fn_7F10B744(control->mMap, &gSnakePosition, &control->mPosition, 0xF, 0x80, 0)) {
        return 0;
    }
    self->x31ac_ = 0x600;
    return 1;
}

void fn_7F441708(WolfDogs* self, s32 act, s32 step) {
    s32 i;

    for (i = 0; i < kWolfDogs; i++) {
        if (self->mActs[i] != 9 && self->mActs[i] != 4 && self->mSteps[i] != kDogLooksRound && self->mSteps[i] != kDogSleeps) {
            self->mActs[i] = act;
            self->mSteps[i] = step;
        }
    }
}

void fn_7F441754(WolfDogs* self, s32 i) {
    ActorLink(self, fn_7F1E50F0(&SnakeActorPtr->mObject->mParts[0].mMatrix, &gSnakePosition, &self->mAttacks[i].mDamage->x00_, 0, 0));
    if (RandomUnsigned(16) == 0) {
        if (i == 0) {
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B4, 0);
        } else {
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B5, 0);
        }
    } else if (RandomUnsigned(2)) {
        fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7BB, 0);
    } else {
        fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7BB, 0);
    }
}

void fn_7F441874(WolfDogs* self, s32 i) {
    ActorLink(self, fn_7F1E50F0(&self->mBodies[i].mObject->mParts[17].mMatrix, &gSnakePosition, &self->mAttacks[i].mDamage->x00_, 0, 0));
    if (RandomUnsigned(2)) {
        fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7BA, 0);
    } else {
        fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7BB, 0);
    }
    self->x31c0_ = 0;
}

/* Two acts: it runs to the far end of its cave and leaps there, at Snake if he is in the way. */
void fn_7F441938(WolfDogs* self, s32 i) {
    Body* body = &self->mBodies[i];
    Control* control = &self->mControls[i].mControl;
    s32 map = control->mMap;
    Vec4 goal;
    Angles turn;
    Angles to;
    Angles from;
    MapZone* zone;
    s32 goalPlace, place, length;

    switch (self->mSteps[i]) {
    case 0:
        self->mSteps[i] = 1;
        fn_7F43F738(self, 28, i);
        self->x31d0_ = 0;
    case 1:
        self->mPlaces[i] = fn_7F1025F8(map, &control->mPosition, self->mPlaces[i]);
        goal.x = 0.0f;
        goal.y = 0.0f;
        goal.z = -500.0f;
        goalPlace = fn_7F1025F8(map, &goal, -1);
        place = fn_7F1029CC(self->mPlaces[i], goalPlace, &control->mPosition);
        zone = ZoneAt(PlaceMap(place), PlaceZone(place));
        PLACE_TO_SHORTS(to, zone);
        from.x = control->mPosition.x;
        from.y = control->mPosition.y;
        from.z = control->mPosition.z;
        length = fn_7F440300(&from, &to, &turn);
        turn.x = 0;
        fn_7F43D888(&control->mTurn, &turn, 16);
        if (length < 1000 && self->mPlaces[i] == goalPlace) {
            if (self->x31cc_ >= 0) {
                self->mSteps[i] = 14;
                break;
            }
            self->mSteps[i] = 5;
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B1, 0);
            break;
        }
        fn_7F43F010(self, i);
        fn_7F44112C(self, 0, 1, i);
        break;
    case 2:
        to.x = 3500;
        to.y = 0;
        to.z = 0;
        from.x = control->mPosition.x;
        from.y = control->mPosition.y;
        from.z = control->mPosition.z;
        length = fn_7F440300(&from, &to, &control->mTurn);
        control->mTurn.x = 0;
        if (length < 500) {
            if (self->x31cc_ >= 0) {
                self->mSteps[i] = 14;
                break;
            }
            self->mSteps[i] = 5;
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B1, 0);
            break;
        }
        fn_7F43F010(self, i);
        fn_7F44112C(self, 0, 1, i);
        break;
    case 5:
        to.x = 9500;
        to.y = 0;
        to.z = 0;
        from.x = control->mPosition.x;
        from.y = control->mPosition.y;
        from.z = control->mPosition.z;
        fn_7F440300(&from, &to, &control->mTurn);
        fn_7F44112C(self, 2, 14, i);
        if (RandomUnsigned(16) == 0) {
            static const Vec4 kNose = { 0.0f, 10.0f, 50.0f, 0.0f };
            static s32 sBreath = 9;

            fn_7F20C798(&body->mObject->mParts[17].mMatrix, &kNose, &sBreath);
        }
        break;
    case 14:
        to.x = 9500;
        to.y = 0;
        to.z = 0;
        from.x = control->mPosition.x;
        from.y = control->mPosition.y;
        from.z = control->mPosition.z;
        fn_7F440300(&from, &to, &control->mTurn);
        control->mRotation = control->mTurn;
        fn_7F44112C(self, 21, 17, i);
        if (self->mDistances[i] < 400 && self->x31cc_ == i) {
            control->mTurn = self->mToSnake[i];
            control->mTurn.x = 0;
            if (self->mFrames[i] % 48 == 0) {
                fn_7F441754(self, i);
            }
            if (gState->mDifficulty < 40) {
                fn_7F4401C4(self, i, 3);
            } else {
                fn_7F4401C4(self, i, 5);
            }
        }
        break;
    case 17:
        if (self->x31cc_ == i && self->mDistances[i] < 3000 && (gSnakeStatus & 2) && self->x31d0_ != 2) {
            to.x = gState->mPlace[0];
            to.y = 200;
            to.z = gState->mPlace[2];
            self->x31d0_ = 1;
        } else if (self->x31cc_ == i || self->x31cc_ < 0) {
            to.x = 9000;
            to.y = 200;
            to.z = 0;
        }
        control->x38_[0] = 250.0f;
        from.x = control->mPosition.x;
        from.y = control->mPosition.y;
        from.z = control->mPosition.z;
        length = fn_7F440300(&from, &to, &control->mTurn);
        control->mRotation = control->mTurn;
        if (self->mDistances[i] < 400 && self->x31d0_ == 1) {
            control->mTurn = self->mToSnake[i];
            control->mTurn.x = 0;
            if (self->mFrames[i] % 48 == 0) {
                fn_7F441754(self, i);
            }
            if (gState->mDifficulty < 40) {
                fn_7F4401C4(self, i, 3);
            } else {
                fn_7F4401C4(self, i, 5);
            }
            break;
        }
        if (length < 1000 && self->x31d0_ != 1) {
            self->mSteps[i] = 20;
            break;
        }
        if (self->mFrames[i] % 16 == 0) {
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B7, 0);
        }
        if (self->mFrames[i] % 160 == 0 && self->mIsTame[i] == 0) {
            if (i == 0) {
                fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B4, 0);
            } else {
                fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B5, 0);
            }
        }
        fn_7F44112C(self, 22, 17, i);
        break;
    case 20:
        fn_7F44112C(self, 23, 27, i);
        break;
    case 27:
        control->x38_[0] = 500.0f;
        if (self->x31d0_ == 2) {
            self->mActs[i] = 17;
            self->x31d0_ = 0;
            self->x31cc_ = -1;
        } else if (self->mIsAngry != 1) {
            self->mActs[i] = 3;
        } else {
            self->mActs[i] = 6;
        }
        self->mSteps[i] = 0;
        self->mIsTame[i] = 0;
        fn_7F43FCAC(self, i);
        break;
    }
}

void fn_7F4420F8(WolfDogs* self, s32 i) {
    Angles turn, from;
    Angles to;
    s32 length;
    Body* body;
    Control* control;

    body = &self->mBodies[i];
    control = &self->mControls[i].mControl;
    switch (self->mSteps[i]) {
    case 0:
        self->mSteps[i] = 1;
        fn_7F43F738(self, 28, i);
        self->x31d0_ = 0;
    case 1:
        to.x = 11000;
        to.y = 0;
        to.z = 0;
        from.x = control->mPosition.x;
        from.y = control->mPosition.y;
        from.z = control->mPosition.z;
        length = fn_7F440300(&from, &to, &turn);
        turn.x = 0;
        fn_7F43D888(&control->mTurn, &turn, 4);
        if (length < 1000) {
            if (self->x31cc_ >= 0) {
                self->mSteps[i] = 14;
                break;
            }
            self->mSteps[i] = 5;
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B1, 0);
            break;
        }
        fn_7F43F010(self, i);
        fn_7F44112C(self, 0, 1, i);
        break;
    case 2:
        to.x = 8500;
        to.y = 0;
        to.z = 0;
        from.x = control->mPosition.x;
        from.y = control->mPosition.y;
        from.z = control->mPosition.z;
        length = fn_7F440300(&from, &to, &control->mTurn);
        control->mTurn.x = 0;
        if (length < 500) {
            if (self->x31cc_ >= 0) {
                self->mSteps[i] = 14;
                break;
            }
            self->mSteps[i] = 5;
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B1, 0);
            break;
        }
        fn_7F43F010(self, i);
        fn_7F44112C(self, 0, 1, i);
        break;
    case 5:
        to.x = 3000;
        to.y = 0;
        to.z = 0;
        from.x = control->mPosition.x;
        from.y = control->mPosition.y;
        from.z = control->mPosition.z;
        fn_7F440300(&from, &to, &control->mTurn);
        fn_7F44112C(self, 2, 14, i);
        if (RandomUnsigned(16) == 0) {
            static const Vec4 kNose = { 0.0f, 10.0f, 50.0f, 0.0f };
            static s32 sBreath = 9;

            fn_7F20C798(&body->mObject->mParts[17].mMatrix, &kNose, &sBreath);
        }
        break;
    case 14:
        to.x = 3000;
        to.y = 0;
        to.z = 0;
        from.x = control->mPosition.x;
        from.y = control->mPosition.y;
        from.z = control->mPosition.z;
        fn_7F440300(&from, &to, &control->mTurn);
        control->mRotation = control->mTurn;
        fn_7F44112C(self, 21, 17, i);
        if (self->mDistances[i] < 400 && self->x31cc_ == i) {
            control->mTurn = self->mToSnake[i];
            control->mTurn.x = 0;
            if (self->mFrames[i] % 48 == 0) {
                fn_7F441754(self, i);
            }
            if (gState->mDifficulty < 40) {
                fn_7F4401C4(self, i, 3);
            } else {
                fn_7F4401C4(self, i, 5);
            }
        }
        break;
    case 17:
        if (self->x31cc_ == i && self->mDistances[i] < 3000 && (gSnakeStatus & 2) && self->x31d0_ != 2) {
            to.x = gState->mPlace[0];
            to.y = 200;
            to.z = gState->mPlace[2];
            self->x31d0_ = 1;
        } else if (self->x31cc_ == i || self->x31cc_ < 0) {
            to.x = 3000;
            to.y = 200;
            to.z = 0;
        }
        control->x38_[0] = 250.0f;
        from.x = control->mPosition.x;
        from.y = control->mPosition.y;
        from.z = control->mPosition.z;
        length = fn_7F440300(&from, &to, &control->mTurn);
        control->mRotation = control->mTurn;
        if (self->mDistances[i] < 400 && self->x31d0_ == 1) {
            control->mTurn = self->mToSnake[i];
            control->mTurn.x = 0;
            if (self->mFrames[i] % 48 == 0) {
                fn_7F441754(self, i);
            }
            if (gState->mDifficulty < 40) {
                fn_7F4401C4(self, i, 3);
            } else {
                fn_7F4401C4(self, i, 5);
            }
            break;
        }
        if (length < 1000 && self->x31d0_ != 1) {
            self->mSteps[i] = 20;
            break;
        }
        if (self->mFrames[i] % 16 == 0) {
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B7, 0);
        }
        if (self->mFrames[i] % 160 == 0 && self->mIsTame[i] == 0) {
            if (i == 0) {
                fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B4, 0);
            } else {
                fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B5, 0);
            }
        }
        fn_7F44112C(self, 22, 17, i);
        break;
    case 20:
        fn_7F44112C(self, 23, 27, i);
        break;
    case 27:
        control->x38_[0] = 500.0f;
        if (self->x31d0_ == 2) {
            self->mActs[i] = 17;
            self->x31d0_ = 0;
            self->x31cc_ = -1;
        } else if (self->mIsAngry != 1) {
            self->mActs[i] = 3;
        } else {
            self->mActs[i] = 6;
        }
        self->mSteps[i] = 0;
        self->mIsTame[i] = 0;
        fn_7F43FCAC(self, i);
        break;
    }
}
