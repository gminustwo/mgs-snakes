#include "Engine/ObjectDraw.h"
#include "Engine/Transform.h"
#include "Game/Hanging.h"

/* Fills in a HangLater. */

void HangLaterSet(HangLater* self, Object* object, const Angles* turn, Body* body, s32 part, const Vec4* place, s32 delay) {
    self->mPartMatrix = NULL;
    self->mTurn = kIdentity;
    VEC4_CLEAR(self->mPlace);
    self->mBody = NULL;
    self->mPart = 0;
    self->mDelay = 6;
    if (place != NULL) {
        self->mPlace = *place;
        self->mPlace.w = 1.0f;
    }
    if (body != NULL) {
        self->mBody = body;
    }
    self->mPart = part;
    if (self->mBody != NULL) {
        self->mPartMatrix = &self->mBody->mObject->mParts[self->mPart].mMatrix;
        ObjectSetLighting(object, self->mBody->mObject->mLight);
    } else {
        LightsAt(&self->mPlace, &self->mLighting, &object->mLights);
        ObjectSetLighting(object, &self->mLighting);
    }
    self->mDelay = delay;
    if (turn != NULL) {
        TransformSet(&kIdentity);
        TransformTurnYXZ(turn);
        TransformGet2(&self->mTurn);
    }
}
