#include "Engine/Vector.h"
#include "Game/RoadGuard.h"

/* What a guard on the road wants. Until he has seen Snake he waits (0, 1), then he aims (2) and shoots every now and then (3), and runs to
 * wherever mGoal is. */

enum { kStateWaits = 0, kStateSees = 1, kStateAims = 2, kStateShoots = 3 };

static void GuardWaits(RoadGuard* self) {
    if (self->mSnakeDistance < 6500) {
        self->mState = kStateSees;
    } else {
        self->mGoalYaw = self->mControl.mRotation.y;
    }
}

static void GuardSees(RoadGuard* self) {
    self->mOrders = kGuardIsAlarmed;
    self->mState = kStateAims;
    self->mHasSeen = 1;
    self->mGoalYaw = self->mSnakeYaw;
}

static void GuardBegins(RoadGuard* self) {
    self->mState = kStateShoots;
    self->mStateTime = RandomUnsigned(0x20);
}

static void GuardAims(RoadGuard* self) {
    self->mOrders |= kGuardAims;
    if (self->mStateTime > 15) {
        self->mState = kStateShoots;
        self->mStateTime = 0;
        return;
    }
    self->mGoalYaw = self->mSnakeYaw;
    self->mStateTime++;
}

static void GuardShoots(RoadGuard* self) {
    if (self->mStateTime > 30 && RandomUnsigned(8) == 0) {
        self->mStateTime = 0;
    }
    if (self->mStateTime == 6) {
        self->mOrders |= kGuardShoots;
    }
    self->mOrders |= kGuardAims;
    self->mGoalYaw = self->mSnakeYaw;
    self->mStateTime++;
}

static void GuardLooks(RoadGuard* self) {
    switch (self->mState) {
    case kStateWaits:
        GuardWaits(self);
        break;
    case kStateSees:
        GuardSees(self);
        break;
    }
    if (gJeepChase.x84_) {
        self->mHasSeen = 1;
        self->mState = kStateAims;
    }
    self->mStateTime = RandomUnsigned(0x20);
}

static void GuardFights(RoadGuard* self) {
    Vec4 way;
    Vec4 goal;
    s32 yaw;

    switch (self->mState) {
    case kStateWaits:
        GuardBegins(self);
        break;
    case kStateAims:
        GuardAims(self);
        break;
    case kStateShoots:
        GuardShoots(self);
        break;
    }
    ShortsToFloats(&self->mGoal.x, &goal.x);
    VecSubtract(&goal, &self->mControl.mPosition, &way);
    way.y = 0.0f;
    yaw = VecYaw(&way);
    if ((s32)VecLength(&way) > 250) {
        self->mOrders = kGuardRuns;
        self->mGoalYaw = yaw;
    }
}

static void GuardDecides(RoadGuard* self) {
    switch (self->mHasSeen) {
    case 0:
        GuardLooks(self);
        break;
    case 1:
        GuardFights(self);
        break;
    }
}

#define ABS(x) ((x) < 0 ? -(x) : (x))

void RoadGuardThink(RoadGuard* self) {
    self->mGoalYaw = -1;
    self->mOrders = 0;
    switch (self->xf44_) {
    case 0:
        GuardDecides(self);
        break;
    }
    if (self->mName == kNameLastGuard) {
        if ((ABS(self->mSnakeYaw - gSnakeControl->mRotation.y - 0x7E0) & 0xFFF) <= 0x20) {
            self->mSeenTime++;
        } else {
            self->mSeenTime = 0;
        }
        if (gJeepChase.x114_ == 1 || self->mSeenTime >= 90) {
            FloatsToShorts(&self->mPoints[1].x, &self->mGoal.x);
        }
    }
    self->mFrames++;
}
