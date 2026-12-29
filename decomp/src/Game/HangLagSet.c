#include "Engine/ObjectDraw.h"
#include "Engine/Transform.h"
#include "Game/Hanging.h"

/* Fills in a HangLag. */

#define PI 3.1415927f

void HangLagSet(HangLag* self, Object* object, const Vec4* axis, const Angles* turn, Body* body, s32 part, const Vec4* place, s32 angle, s32 delay) {
    f32 half;

    self->mPartMatrix = NULL;
    self->mTurn = kIdentity;
    VEC4_CLEAR(self->mPlace);
    self->mBody = NULL;
    self->mPart = 0;
    self->mEnds = NULL;
    self->mNow = 0;
    self->mDelay = 6;
    if (delay > 0) {
        self->mDelay = delay;
    }
    self->mSin = 0.25881904f;         /* 15 degrees */
    self->mCos = 0.9659258f;
    if (place != NULL) {
        self->mPlace = *place;
    }
    self->mPlace.w = 1.0f;
    self->mBody = body;
    self->mPart = part;
    if (self->mBody != NULL) {
        self->mPartMatrix = &self->mBody->mObject->mParts[self->mPart].mMatrix;
        ObjectSetLighting(object, self->mBody->mObject->mLight);
    } else {
        LightsAt(&self->mPlace, &self->mLighting, &object->mLights);
        ObjectSetLighting(object, &self->mLighting);
    }
    if (axis != NULL) {
        self->mAxis = *axis;
    }
    self->mAxis.w = 1.0f;
    half = 0.5f * (PI * angle / 2048.0f);
    self->mSin = sinf(half);
    self->mCos = cosf(half);
    if (turn != NULL) {
        TransformSet(&kIdentity);
        TransformTurnYXZ(turn);
        TransformGet2(&self->mTurn);
    }
}
