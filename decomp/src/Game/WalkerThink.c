#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/Vector.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/LipSync.h"
#include "Game/StreamPlayer.h"
#include "Game/Walker.h"
#include "Sdk/MTX.h"
#include "Sound/Voice.h"

/* Where a walker goes and what it does there. */

enum { kNear = 350, kThere = 250 };     /* millimeters: walks on without looking further; is as good as there */

/* A command's bits (Walker.mAction). */
static u32 sActions[32] = {
    0, 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80, 0x100, 0x200, 0x400, 0x800, 0x1000, 0, kCommandWalk,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, kCommandRun, kCommandScript, kCommandEnd,
};


/* Goes to where it started. */
static void WalkerGoBack(Walker* self) {
    self->mGoalPlace = self->x784_;
    self->mGoal = self->x764_;
    self->mGoalMap = self->x788_;
}

static void WalkerNextPoint(Walker* self) {
    s32 next = self->mPoint + 1;

    if (next >= self->mPointCount) {
        next = 0;
    }
    self->mPoint = next;
    self->mGoal = self->mPoints[self->mPoint];
    self->mGoalPlace = fn_7F1025F8(self->mControl.mMap, &self->mGoal, -1);
    self->mGoalMap = self->x788_;
    if (((s32)self->mGoal.w & 0x1F) == kCommandEnd) {
        ActorEnd(self);
    }
}

/* 1: its goal is nearer than that. Else turns to it. */
static s32 WalkerIsNear(Walker* self, s32 range) {
    Vec4 way;
    s32 x, z;

    x = self->mGoal.x - self->mControl.mPosition.x;
    way.x = x;
    z = self->mGoal.z - self->mControl.mPosition.z;
    way.z = z;
    if (x > -range && x < range && z > -range && z < range) {
        return 1;
    }
    self->mGoalYaw = VecYaw(&way);
    self->mStateTime++;
    return 0;
}

/* 1: it is there, as near as its steps can bring it. */
static s32 WalkerArrives(Walker* self) {
    Vec4 way;
    Vec4 at = self->mControl.mPosition;
    Vec4 goal;
    Vec4 next;
    s32 x, z;
    s32 yaw;

    at.y = 0.0f;
    goal = self->mGoal;
    goal.y = 0.0f;
    x = goal.x - at.x;
    way.x = x;
    z = goal.z - at.z;
    way.z = z;
    yaw = VecYaw(&way);
    if (x > -kThere && x < kThere && z > -kThere && z < kThere) {
        s32 distance = VecDistance(&at, &goal);

        VecAdd(&at, &self->mControl.mStep, &next);
        if (distance < (s32)PSVECDistance(&next, &at)) {
            self->mControl.mPosition = self->mGoal;
            self->mControl.mStep = lbl_7F493220;
            return 1;
        }
    }
    if (AngleBetween(yaw, self->mControl.mRotation.y) > 0x40) {
        self->mControl.mTurn.y = yaw;
    } else {
        self->mGoalYaw = yaw;
    }
    self->mStateTime++;
    return 0;
}

/* a guess: 1: it is called back */
static s32 WalkerIsCalledBack(Walker* self) {
    return 0;
}

static void WalkerSpeak(Walker* self, s32 command) {
    if (!fn_80051BB0(self->mVoice, 0, 0) && !gPlayStopWait && gState->mLife > 0) {
        s32 line = command - kCommandLine;

        StreamPlayVoice(self->mTexts[line], 0, kStreamFirst);
        self->mVoice = fn_800501FC((u16)self->mVoices[line], 100, NULL, 0, 0, 0, 0x2B, 0, 0, 0);
    }
}

static void WalkerCallScript(Walker* self, s32 number) {
    s32 script = self->mScripts[number];

    if (script >= 0) {
        ScriptCall(script, NULL);
    }
}

/* 1: the message it waits for has come. */
static s32 WalkerIsTold(Walker* self) {
    s32 isTold = 0;
    Message* message;
    s32 i, count;

    self->mControl.mMessageCount = MessagesFor(self->mControl.mName, &self->mControl.mMessages);
    message = self->mControl.mMessages;
    count = self->mControl.mMessageCount;
    for (i = 0; i < count; i++, message++) {
        if (message->mWords[1] == self->mNumber) {
            isTold = 1;
        }
    }
    return isTold;
}

/* What the point it has come to says. 1: mAction for as long as mWait says; 0: walks on or stands. */
static s32 WalkerObey(Walker* self) {
    s32 word = self->mGoal.w;
    s32 command = word & 0x1F;
    s32 direction = (word & 0x300) >> 8;
    s32 number = (word & 0xFC00) >> 10;

    self->mWait = self->mWaits[(word & 0xE0) >> 5];
    if (self->mWait == kWaitForMessage) {
        self->mNumber = number;
    } else if (self->mWait == kWaitForVoice) {
        self->mNumber = number;
        self->xa18_ = 0;
        self->xa14_ = 0;
    }
    if (command >= kCommandLine && command <= kCommandLineLast) {
        WalkerSpeak(self, command);
        self->mWait = 0;
        self->mGoalYaw = self->mControl.mRotation.y;
        WalkerNextPoint(self);
        if (WalkerIsNear(self, kNear)) {
            return WalkerObey(self);
        }
        return 0;
    }
    if (command == kCommandScript) {
        WalkerCallScript(self, number);
        self->mWait = 0;
        self->mGoalYaw = self->mControl.mRotation.y;
        WalkerNextPoint(self);
        if (WalkerIsNear(self, kNear)) {
            return WalkerObey(self);
        }
        return 0;
    }
    self->mAction = sActions[command];
    if (self->mAction == kCommandRun) {
        if (!self->mIsRunning) {
            self->mIsRunning = 1;
        } else {
            self->mIsRunning = 0;
        }
        self->mWait = 0;
        WalkerNextPoint(self);
        return 0;
    }
    if (self->mAction == 0 && self->mWait == kWaitForMotion) {
        self->mWait = 0;
        self->mGoalYaw = self->mControl.mRotation.y;
        WalkerNextPoint(self);
        return 0;
    }
    if (self->mAction == kCommandWalk) {
        self->mWait = 0;
        self->mGoalYaw = self->mControl.mRotation.y;
        return 0;
    }
    self->mGoalYaw = self->mYaws[direction];
    return 1;
}

/* 1: it has waited long enough. */
static s32 WalkerWaits(Walker* self) {
    s32 wait = self->mWait;

    if (wait == kWaitForMessage) {
        if (WalkerIsTold(self)) {
            self->mNumber = 0;
            self->mWait = 0;
            return 1;
        }
        self->mOrders |= self->mAction;
        return 0;
    }
    if (wait == kWaitForMotion) {
        if (self->mHasEnded) {
            self->mWait = 0;
            return 1;
        }
        self->mOrders |= self->mAction;
        return 0;
    }
    if (wait == kWaitForVoice) {
        if (self->mNumber == 0) {
            if (!fn_80051BB0(self->mVoice, 0, 0)) {
                self->mWait = 0;
                return 1;
            }
            self->mOrders |= self->mAction;
            return 0;
        }
        if (self->mCounts[self->mNumber - 1] <= LipSyncEventCount() || !StreamState(0)) {
            self->mWait = 0;
            return 1;
        }
        self->mOrders |= self->mAction;
        return 0;
    }
    if (wait > 0) {
        self->mOrders |= self->mAction;
        self->mWait--;
    } else {
        return 1;
    }
    return 0;
}

static s32 WalkerWalksUp(Walker* self) {
    if (self->mWait > 0) {
        self->mOrders |= self->mAction;
        self->mWait--;
    }
    if (WalkerIsNear(self, kNear)) {
        return 1;
    }
    return 0;
}

static s32 WalkerWalksBy(Walker* self) {
    if (WalkerArrives(self)) {
        return 1;
    }
    self->mStateTime++;
    return 0;
}

static void WalkerStuck(Walker* self) {
    self->mStateTime++;
}

static void WalkerGivesUp(Walker* self) {
    if (self->mStateTime > 30) {
        self->mState = kWalkerIsStuck;
        self->mStateTime = 0;
        return;
    }
    if (self->mStateTime == 0 || self->mStateTime == 6 || self->mStateTime == 12) {
        self->mOrders |= 2;
    }
    self->mOrders |= 1;
    self->mGoalYaw = self->mSnakeYaw;
    self->mStateTime++;
}

static void WalkerOnItsWay(Walker* self) {
    switch (self->mState) {
    case kWalkerStands:
        if (WalkerWalksUp(self)) {
            if (WalkerIsCalledBack(self)) {
                WalkerGoBack(self);
                self->mPoint = self->mPointCount - 1;
                break;
            }
            if (WalkerObey(self)) {
                self->mOrders |= self->mAction;
                if (self->mGoalYaw >= 0) {
                    self->mControl.mTurn.y = self->mGoalYaw;
                }
                self->mState = kWalkerActs;
            } else if (self->mAction == kCommandWalk) {
                self->mState = kWalkerWalks;
            }
            self->mStateTime = 0;
        }
        break;
    case kWalkerWalks:
        if (WalkerWalksBy(self)) {
            WalkerNextPoint(self);
            if (WalkerIsNear(self, kNear)) {
                if (WalkerObey(self)) {
                    self->mOrders |= self->mAction;
                    if (self->mGoalYaw >= 0) {
                        self->mControl.mTurn.y = self->mGoalYaw;
                    }
                    self->mState = kWalkerActs;
                } else if (self->mAction != kCommandWalk) {
                    self->mState = kWalkerStands;
                }
            } else {
                self->mState = kWalkerStands;
            }
            self->mStateTime = 0;
        }
        break;
    case kWalkerActs:
        if (WalkerWaits(self)) {
            WalkerNextPoint(self);
            if (WalkerIsNear(self, kNear)) {
                if (WalkerObey(self)) {
                    self->mOrders |= self->mAction;
                    if (self->mGoalYaw >= 0) {
                        self->mControl.mTurn.y = self->mGoalYaw;
                        self->mGoalYaw = -1;
                    }
                } else if (self->mAction != kCommandWalk) {
                    self->mState = kWalkerStands;
                } else {
                    self->mState = kWalkerWalks;
                }
            } else {
                self->mState = kWalkerStands;
            }
            self->mStateTime = 0;
        }
        break;
    }
}

static void WalkerLost(Walker* self) {
    switch (self->mState) {
    case kWalkerIsStuck:
        WalkerStuck(self);
        break;
    case kWalkerGivesUp:
        WalkerGivesUp(self);
        break;
    }
}

static void WalkerDecide(Walker* self) {
    switch (self->x7e4_) {
    case 0:
        WalkerOnItsWay(self);
        break;
    case 1:
        WalkerLost(self);
        break;
    }
}

void WalkerThink(Walker* self) {
    self->mGoalYaw = -1;
    self->mOrders = 0;
    switch (self->x7e0_) {
    case 0:
        WalkerDecide(self);
        break;
    }
    self->mFrames++;
}
