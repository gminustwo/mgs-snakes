#include "Engine/ObjectDraw.h"
#include "Engine/Transform.h"
#include "Game/Hanging.h"

/* Fills in a HangBetween. */

void HangBetweenSet(HangBetween* self, Object* object, const Vec4* axis, const Angles* turn, Body* body, s32 part, const Vec4* place, s32 endPart,
                    const Vec4* end) {
    self->mPartMatrix = NULL;
    self->mEndMatrix = NULL;
    self->mTurn = kIdentity;
    VEC4_CLEAR(self->mPlace);
    VEC4_CLEAR(self->mEnd);
    self->mBody = NULL;
    self->mPart = 0;
    self->mEndPart = 0;
    if (place != NULL) {
        self->mPlace = *place;
        self->mPlace.w = 1.0f;
    }
    if (end != NULL) {
        self->mEnd = *end;
        self->mEnd.w = 1.0f;
    }
    if (body != NULL) {
        self->mBody = body;
    }
    self->mPart = part;
    self->mEndPart = endPart;
    if (self->mBody != NULL) {
        self->mPartMatrix = &self->mBody->mObject->mParts[self->mPart].mMatrix;
        self->mEndMatrix = &self->mBody->mObject->mParts[self->mEndPart].mMatrix;
        ObjectSetLighting(object, self->mBody->mObject->mLight);
    } else {
        LightsAt(&self->mPlace, &self->mLighting, &object->mLights);
        ObjectSetLighting(object, &self->mLighting);
    }
    if (axis != NULL) {
        self->mAxis = *axis;
        self->mAxis.w = 0.0f;
    }
    if (turn != NULL) {
        TransformSet(&kIdentity);
        TransformTurnYXZ(turn);
        TransformGet2(&self->mTurn);
    }
}
