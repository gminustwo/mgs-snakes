#include "Engine/ObjectDraw.h"
#include "Engine/Transform.h"
#include "Game/Hanging.h"

/* Fills in a HangSwing. */

#define PI 3.1415927f

void HangSwingSet(HangSwing* self, Object* object, const Vec4* axis, const Angles* turn, Body* body, s32 part, const Vec4* place, const s32* ways,
                  s32 angle, f32 pushSize) {
    f32 half;

    self->x140_ = 0.001f;
    self->mKeeps = -0.0001f / self->x140_;
    self->mBounce = -1.0f;
    self->mPushSize = 1.2f;
    self->mPartMatrix = NULL;
    self->mTurn = kIdentity;
    self->xc0_ = kIdentity;
    VEC4_CLEAR(self->mPlace);
    self->mBody = NULL;
    self->mPart = 0;
    self->mSin = 0.25881904f;         /* 15 degrees */
    self->mCos = 0.9659258f;
    if (place != NULL) {
        self->mPlace = *place;
        self->mPlace.w = 0.0f;
    }
    self->mBody = body;
    self->mPart = part;
    if (self->mBody != NULL) {
        self->mPartMatrix = &self->mBody->mObject->mParts[self->mPart].mMatrix;
        object->mParent = &self->mTurn;
        ObjectSetLighting(object, self->mBody->mObject->mLight);
    } else {
        LightsAt(&self->mPlace, &self->mLighting, &object->mLights);
        ObjectSetLighting(object, &self->mLighting);
    }
    if (axis != NULL) {
        self->mAxis = *axis;
        self->mAxis.w = 0.0f;
    }
    if (ways != NULL) {
        self->mWayCount = 0;
        if (ways[0]) {
            self->mWays.x = 1.0f;
            self->mWayCount++;
        } else {
            self->mWays.x = 0.0f;
        }
        if (ways[1]) {
            self->mWays.y = 1.0f;
            self->mWayCount++;
        } else {
            self->mWays.y = 0.0f;
        }
        if (ways[2]) {
            self->mWays.z = 1.0f;
            self->mWayCount++;
        } else {
            self->mWays.z = 0.0f;
        }
        if (self->mWayCount == 2) {
            self->mWays.x = 1.0f - self->mWays.x;
            self->mWays.y = 1.0f - self->mWays.y;
            self->mWays.z = 1.0f - self->mWays.z;
        }
    }
    self->mPushSize = pushSize;
    half = 0.5f * (PI * angle / 2048.0f);
    self->mSin = sinf(half);
    self->mCos = cosf(half);
    if (turn != NULL) {
        TransformSet(&kIdentity);
        TransformTurnYXZ(turn);
        TransformGet2(&self->xc0_);
    }
}
