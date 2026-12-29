#include "Engine/GameState.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Camera.h"
#include "Game/Ground.h"
#include "Game/HindBoss.h"
#include "Game/Raven.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"

/* The Hind in one stage of its fight: it flies from place to place in front of the roof, shoots, and hides below. mGoalEnd is chosen anew
 * every few seconds, mGoal follows it, and mPlace follows mGoal. */

/* HindBoss.mMode here */
enum {
    kHoverSides = 0,
    kHoverHigh = 1,
    kHoverLow = 2
};

/* What Liquid says when he was hit. */
static void HindHoverSpeakHit(HindBoss* self) {
    if (self->mPlayIsOver != 1 && !self->mIsSilent) {
        switch (self->mSaidHit++ % 4) {
        case 0:
            HindBossSpeakToo(self, 13);
            break;
        case 1:
            HindBossSpeakToo(self, 14);
            break;
        case 2:
            HindBossSpeakToo(self, 15);
            break;
        case 3:
            HindBossSpeakToo(self, 16);
            break;
        }
        if (self->mControl.mPosition.x > 0.0f) {
            self->x854_ = -1;
        } else {
            self->x854_ = 1;
        }
    }
}

/* It aims a little beside Snake. */
static void HindHoverAim(HindBoss* self) {
    self->mLook.x = gSnakePosition.x + RandomSigned(2) * 500;
    self->mLook.y = gSnakePosition.y + RandomSigned(2) * 500;
    self->mLook.z = gSnakePosition.z + RandomSigned(2) * 500;
}

/* 1: something of the map is between Snake and the middle of the way to it */
static s32 HindHoverIsHidden(HindBoss* self) {
    Vec4 at;

    at.x = (gSnakePosition.x + self->mMiddle.x) / 2.0f;
    at.y = (gSnakePosition.y + self->mMiddle.y) / 2.0f;
    at.z = (gSnakePosition.z + self->mMiddle.z) / 2.0f;
    return fn_7F10B744(self->mControl.mMap, &gSnakePosition, &at, 5, 0x40, 0x40) != 0;
}

/* One step of a number that nears another one, in whole millimeters. step: how much it went back */
static void HindHoverEase(f32* value, const f32* to, f32* step, s32 frames) {
    s32 next;

    frames *= 2.0f;
    next = (*value * (frames - 1) + *to) / frames;
    *step = *value - next;
    *value = next;
}

static void HindHoverEasePlace(Vec4* place, Vec4* to, s32 frames) {
    switch (gState->mDifficulty) {
    case 10:
    case 20:
    case 30:
    default:
        frames *= 2.0f;
        break;
    case 40:
    case 50:
        frames *= 0.75f;
        break;
    }
    place->x = (place->x * (frames - 1) + to->x) / frames;
    place->y = (place->y * (frames - 1) + to->y) / frames;
    place->z = (place->z * (frames - 1) + to->z) / frames;
}

/* The same for angles, the short way round. */
static void HindHoverEaseAngles(Angles* angles, Angles* to, s32 frames) {
    s32 before = frames - 1;
    s16 x, y, z;

    angles->x &= 0xFFF;
    angles->y &= 0xFFF;
    angles->z &= 0xFFF;
    to->x &= 0xFFF;
    to->y &= 0xFFF;
    to->z &= 0xFFF;
    x = to->x - angles->x;
    y = to->y - angles->y;
    z = to->z - angles->z;
    if (x >= 0x800) {
        angles->x += 0x1000;
    }
    if (y >= 0x800) {
        angles->y += 0x1000;
    }
    if (z >= 0x800) {
        angles->z += 0x1000;
    }
    if (x <= -0x800) {
        to->x += 0x1000;
    }
    if (y <= -0x800) {
        to->y += 0x1000;
    }
    if (z <= -0x800) {
        to->z += 0x1000;
    }
    angles->x = (to->x + angles->x * before) / frames;
    angles->y = (to->y + angles->y * before) / frames;
    angles->z = (to->z + angles->z * before) / frames;
}

/* Up, over to the other side, and back and forth there. */
static void HindHoverSides(HindBoss* self) {
    switch (self->mStep) {
    case 0:
        self->mStep = 1;
        self->mTime = 8;
        self->mGoalEnd = self->mPlace;
    case 1:
        if (self->mTime > 0) {
            HindHoverEasePlace(&self->mGoal, &self->mGoalEnd, 16);
            break;
        }
        self->mStep = 2;
        self->mTime = RandomUnsigned(16) + 60;
        self->mGoalEnd = self->mPlace;
        self->mGoalEnd.y = 20000.0f;
        break;
    case 2:
        if (self->mTime > 0) {
            HindHoverEasePlace(&self->mGoal, &self->mGoalEnd, 64);
            break;
        }
        self->mPassing = 1;
        self->mStep = 3;
        self->mTime = RandomUnsigned(32) + 90;
        self->mCount = RandomUnsigned(2);
        if (self->mGoalEnd.x < 0.0f) {
            self->mGoalEnd.x = 10000.0 + (67500.0 + RandomUnsigned(0x4000));
            self->mGoalEnd.y = RandomUnsigned(0x1000) + 20000;
            self->mGoalEnd.z = 18000.0 - RandomUnsigned(0x1000) - 4000.0;
        } else {
            self->mGoalEnd.x = -1.0 * (10000.0 + (67500.0 + RandomUnsigned(0x4000)));
            self->mGoalEnd.y = 20000.0f;
            self->mGoalEnd.z = 18000.0 - RandomUnsigned(0x1000);
        }
        self->mAround = self->mGoalEnd;
        break;
    case 3:
        if (self->mTime > 0) {
            HindHoverEasePlace(&self->mGoal, &self->mGoalEnd, 128);
            break;
        }
        if (self->mCount < 0) {
            self->mStep = 4;
            self->mTime = RandomUnsigned(128) + 128;
            if (self->mGoalEnd.x < 0.0f) {
                self->mGoalEnd.x = -20000.0f;
            }
            if (self->mGoalEnd.x > 0.0f) {
                self->mGoalEnd.x = 20000.0f;
            }
            self->mGoalEnd.y = 7000.0f;
            self->mGoalEnd.z = gSnakePosition.z + RandomSigned(0x1000);
            if (self->mGoalEnd.z > 18000.0) {
                self->mGoalEnd.z = 18000.0 - RandomSigned(0x1000);
            }
        } else {
            self->mStep = 3;
            self->mTime = RandomUnsigned(16) + 10;
            self->mGoalEnd.x = self->mAround.x + RandomSigned(0x2000);
            self->mGoalEnd.y = self->mAround.y + RandomSigned(0x2000);
            self->mGoalEnd.z = self->mAround.z + RandomSigned(0x2000);
        }
        self->mCount--;
        break;
    case 4:
        if (self->mTime > 0) {
            HindHoverEasePlace(&self->mGoal, &self->mGoalEnd, 32);
            break;
        }
        self->mMode = kHoverLow;
        self->mStep = 0;
        break;
    }
}

/* High above the roof, where it shoots every other time. */
static void HindHoverAbove(HindBoss* self) {
    switch (self->mStep) {
    case 0:
        self->mStep = 1;
        self->mTime = 8;
        self->mGoalEnd = self->mPlace;
    case 1:
        if (self->mTime > 0) {
            HindHoverEasePlace(&self->mGoal, &self->mGoalEnd, 16);
            break;
        }
        self->mStep = 2;
        self->mTime = RandomUnsigned(16) + 60;
        self->mGoalEnd = self->mPlace;
        self->mGoalEnd.y = 20000.0f;
        break;
    case 2:
        if (self->mTime > 0) {
            HindHoverEasePlace(&self->mGoal, &self->mGoalEnd, 64);
            break;
        }
        self->mStep = 3;
        self->mTime = RandomUnsigned(32) + 150;
        self->mCount = RandomUnsigned(4) * 2 + 8;
        self->mGoalEnd.x = RandomSigned(0x1000) + 2000;
        self->mGoalEnd.y = RandomUnsigned(0x400) + 9000;
        self->mGoalEnd.z = RandomSigned(0x800) - 15000;
        break;
    case 3:
        if (self->x850_ == 1 && (gSnakeStatus & 0x10000000000ULL)) {
            self->x850_ = 0;
            self->mMode = kHoverSides;
            self->mStep = 0;
            HindHoverSpeakHit(self);
            break;
        }
        if (self->mTime > 0) {
            HindHoverEasePlace(&self->mGoal, &self->mGoalEnd, 128);
            break;
        }
        switch (self->mSaid++ % 4) {
        case 0:
            HindBossSpeakToo(self, 17);
            break;
        case 1:
            HindBossSpeakToo(self, 18);
            break;
        case 2:
            HindBossSpeakToo(self, 19);
            break;
        case 3:
            HindBossSpeakToo(self, 20);
            break;
        }
        if (RandomUnsigned(4) != 0) {
            if (self->mCount % 2 == 0 && self->mTime2 < 0) {
                HindHoverAim(self);
                self->x850_ = 1;
            } else {
                self->x850_ = 0;
                self->mBurstsLeft = RandomUnsigned(8) + 8;
            }
            self->mStep = 3;
            self->mTime = RandomUnsigned(32) + 150;
            self->mGoalEnd.x = RandomSigned(0x1000) + 2000;
            self->mGoalEnd.y = RandomUnsigned(0x1000) + 12000;
            self->mGoalEnd.z = RandomSigned(0x800) - 2000;
        } else {
            self->x850_ = 0;
            self->mBurstsLeft = RandomUnsigned(8) + 8;
            self->mMode = kHoverSides;
            self->mStep = 0;
        }
        self->mCount--;
        break;
    }
}

/* Beside the roof, higher each time, until nothing is between it and Snake any more. */
static void HindHoverBeside(HindBoss* self) {
    switch (self->mStep) {
    case 0:
        self->mStep = 1;
        self->mTime = 8;
        self->mGoalEnd = self->mPlace;
        self->mAround = self->mPlace;
        self->mCount = RandomUnsigned(4) + 4;
        HindHoverAim(self);
    case 1:
        if (self->x850_ == 1 && (gSnakeStatus & 0x200) && self->mTime2 < 0) {
            self->x850_ = 0;
            self->mBurstsLeft = RandomUnsigned(2) + 4;
            self->mTime = -1;
            self->mCount = -1;
            self->mTime2 = 60;
            HindHoverSpeakHit(self);
        }
        if (self->mTime > 0) {
            HindHoverEasePlace(&self->mGoal, &self->mGoalEnd, 128);
            break;
        }
        self->mAround.y += 1500.0f;
        if (self->mAround.y > 12000.0f) {
            self->mAround.y = RandomSigned(0x1000) + 8000;
        }
        if (self->mCount < 0 || HindHoverIsHidden(self)) {
            if (RandomUnsigned(2) == 0) {
                self->x850_ = 0;
                self->mBurstsLeft = RandomUnsigned(4) + 4;
                if (RandomUnsigned(8) == 0) {
                    switch (RandomUnsigned(8)) {
                    case 0:
                    case 1:
                    case 2:
                    case 3:
                    case 4:
                    case 5:
                        HindBossSpeakToo(self, 9);
                        break;
                    case 6:
                        HindBossSpeakToo(self, 10);
                        break;
                    case 7:
                        HindBossSpeakToo(self, 24);
                        break;
                    }
                }
                if (RandomUnsigned(8) != 0) {
                    self->mMode = kHoverSides;
                    self->mStep = 0;
                } else {
                    self->mMode = kHoverHigh;
                    self->mStep = 0;
                }
            } else {
                switch (RandomUnsigned(4)) {
                case 0:
                    HindBossSpeakToo(self, 8);
                    break;
                case 1:
                    HindBossSpeakToo(self, 22);
                    break;
                }
                self->mStep = 2;
                self->mTime = RandomUnsigned(32) + 60;
                self->mGoalEnd.x = self->mAround.x;
                self->mGoalEnd.y = self->mAround.y + RandomUnsigned(0x1000);
                self->mGoalEnd.z = gSnakePosition.z + RandomSigned(0x2000);
                if (self->mGoalEnd.z > 18000.0) {
                    self->mGoalEnd.z = 18000.0 - RandomSigned(0x1000);
                }
            }
        } else {
            if (self->mCount % 2 == 0 && self->mTime2 < 0) {
                HindHoverAim(self);
                self->x850_ = 1;
            } else {
                self->x850_ = 0;
                self->mBurstsLeft = RandomUnsigned(4) + 4;
            }
            self->mStep = 1;
            self->mTime = RandomUnsigned(32) + 60;
            self->mGoalEnd.x = self->mAround.x;
            self->mGoalEnd.y = self->mAround.y + RandomSigned(0x800);
            self->mGoalEnd.z = gSnakePosition.z + RandomSigned(0x2000);
            if (self->mGoalEnd.z > 18000.0) {
                self->mGoalEnd.z = 18000.0 - RandomSigned(0x1000);
            }
        }
        self->mCount--;
        break;
    case 2:
        if (self->mTime > 0) {
            HindHoverEasePlace(&self->mGoal, &self->mGoalEnd, 128);
            break;
        }
        self->mStep = 1;
        self->mTime = RandomUnsigned(32) + 60;
        self->mCount = RandomUnsigned(2) + 2;
        self->mGoalEnd.x = self->mAround.x;
        self->mGoalEnd.y = self->mAround.y - RandomUnsigned(0x2000);
        self->mGoalEnd.z = gSnakePosition.z + RandomSigned(0x2000);
        if (self->mGoalEnd.z > 18000.0) {
            self->mGoalEnd.z = 18000.0 - RandomSigned(0x1000);
        }
        break;
    }
}

/* Its flight in this frame: sways, follows mGoal and leans into the way it goes. */
void fn_7F08F990(HindBoss* self) {
    Vec4 way;
    Angles turn;
    Angles goal;
    f32 step, stepY;
    s32 age;

    if (self->xbf4_ == 1) {
        ActorEnd(self);
    }
    self->mLook.x = gSnakePosition.x;
    self->mLook.y = gSnakePosition.y;
    self->mLook.z = gSnakePosition.z;
    self->mAge++;
    self->mTime--;
    self->mTime2--;
    switch (self->mMode) {
    case kHoverSides:
        HindHoverSides(self);
        break;
    case kHoverHigh:
        HindHoverAbove(self);
        break;
    case kHoverLow:
        HindHoverBeside(self);
        break;
    }
    age = self->mAge;
    self->mGoal.y += (AngleSin(age * 64) - AngleSin((age - 1) * 64)) / 2;
    self->mGoal.x += AngleSin(age * 23) - AngleSin((age - 1) * 23);
    self->mGoal.z += AngleSin(age * 32) - AngleSin((age - 1) * 32);
    if (gSnakeStatus & 0x40000000000ULL) {
        ViewCamera(0);
    }
    HindHoverEase(&self->mPlace.x, &self->mGoal.x, &step, 40);
    way.x = step;
    HindHoverEase(&self->mPlace.y, &self->mGoal.y, &stepY, 26);
    way.y = 0.0f;
    HindHoverEase(&self->mPlace.z, &self->mGoal.z, &step, 40);
    way.z = -step;
    goal.y = YawOf((gSnakePosition.x - self->mPlace.x) / 2.0f, (gSnakePosition.z - self->mPlace.z) / 2.0f) & 0xFFF;
    goal.x = 0;
    goal.z = 0;
    HindHoverEaseAngles(&self->mControl.mTurn, &goal, 128);
    turn.x = 0;
    turn.y = self->mControl.mRotation.y;
    turn.z = 0;
    TransformMake(&lbl_7F493220, &turn);
    TransformPoints(&way, &way, 1);
    self->mControl.mTurn.x = way.z;
    self->mControl.mTurn.z = way.x;
    if ((self->mRotorTurn.y -= self->mRotorSpeed) < 0) {
        self->mRotorTurn.y += 0x1000;
    }
    if ((self->mTailRotorTurn.x -= self->mTailRotorSpeed) < 0) {
        self->mTailRotorTurn.x += 0x1000;
    }
    if (fn_7F0688B8() - self->mPassedAt > 7) {
        self->mPassedAt = fn_7F0688B8();
        if (!self->mIsSilent && self->x86c_ <= 0) {
            switch (self->mPassing) {
            case 0:
                break;
            case 1:
                self->mPassing = 2;
                SoundPlay(0, 0x3F, 0x813);
                break;
            case 5:
                self->mPassing = 0;
                break;
            }
        }
    }
    if (self->mHoldsFire == 0) {
        if (fn_7F0688B8() - self->xb7c_ > 3) {
            self->xb7c_ = fn_7F0688B8();
        }
    }
}
