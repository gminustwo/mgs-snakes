#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Resource.h"
#include "Engine/Texture.h"
#include "Game/FallingFloor.h"
#include "Game/Ground.h"
#include "Game/Items.h"
#include "Game/PutTools.h"
#include "Game/Walls.h"
#include "Sdk/MTX.h"

/* A piece of a floor that falls: how it is made, and its messages. */

static void FallingFloorEnd(FallingFloor* self) {
    if (self->mObject != NULL) {
        self->mObject->mFlags |= 1;
        ObjectHide(self->mObject);
        ObjectFree(self->mObject);
    }
    if (self->mThermal != NULL) {
        ObjectHide(self->mThermal);
        ObjectFree(self->mThermal);
    }
}

static void FallingFloorUpdate(FallingFloor* self) {
    if (SnakeItemInUse() == 13) {      /* the thermal goggles */
        if (self->mThermal != NULL) {
            self->mObject->mFlags |= 3 * kObjectNotIn;
            self->mThermal->mFlags &= ~(3 * kObjectNotIn);
        }
    } else {
        self->mObject->mFlags &= ~(3 * kObjectNotIn);
        if (self->mThermal != NULL) {
            self->mThermal->mFlags |= 3 * kObjectNotIn;
        }
    }
    if (self->mThermal != NULL) {
        PSMTX44Copy(&self->mObject->mMatrix, &self->mThermal->mMatrix);
    }
    if (self->mState != kFloorRests) {
        FloorMove(self);
    }
}

static s32 FallingFloorInit(FallingFloor* self, s32 model, s32 thermal, Vec4* position, Angles* rotation) {
    Model* found;

    self->x40_ = lbl_7F493220;
    self->mHinge = lbl_7F493220;
    self->mPlace = *position;
    self->mStart = *position;
    self->mTurn.x = self->mEndTurn.x = rotation->x * 16;
    self->mTurn.y = self->mEndTurn.y = rotation->y * 16;
    self->mTurn.z = self->mEndTurn.z = rotation->z * 16;
    self->mSpin.x = 0;
    self->mSpin.y = 0;
    self->mSpin.z = 0;
    self->mState = kFloorRests;
    self->mCount = 0;
    self->mMap = gCurrentMap;
    self->mWay = Random() & 7;
    found = ResourceGet(ResourceId(model, 'k'));
    if (found == NULL) {
        return Complain("Cannot find KMS-Model<%d>( Not in data.cnf ) :: NewFallingFloor\n", model);
    }
    if ((self->mObject = ObjectNew(found, 0x111, 0)) == NULL) {
        return Complain("Cannot create DG_OBJS( Maybe no memory ) :: NewFallingFloor\n");
    }
    ObjectShow(self->mObject);
    ObjectUseTextures(self->mObject, self->mMap);
    FloorPlace(self);
    if (thermal != 0) {
        /* the game's mistake: it takes the first model again */
        found = ResourceGet(ResourceId(model, 'k'));
        if (found == NULL) {
            return Complain("Cannot find KMS-Thermal<%d>( Not in data.cnf ) :: NewFallingFloor\n", thermal);
        }
        if ((self->mThermal = ObjectNew(found, 0x112, 0)) == NULL) {
            return Complain("Cannot create DG_OBJS( Maybe no memory ) :: NewFallingFloor\n");
        }
        ObjectShow(self->mThermal);
        ObjectUseTextures(self->mThermal, self->mMap);
        self->mThermal->mFlags |= 3 * kObjectNotIn;
        PSMTX44Copy(&self->mObject->mMatrix, &self->mThermal->mMatrix);
    }
    if (fn_7F106A30(gAllGrounds, &self->mPlace, 1, 0) & 1) {
        self->mGround = fn_7F106FDC();
    } else {
        self->mGround = -1000000.0f;
    }
    return 0;
}

static s32 FallingFloorMessage(FallingFloor* self, s32 message, s32 value) {
    switch (message) {
    case kFloorReset:
    case kFloorSinkStart:
    case kFloorHangStart:
    case kFloorFallStart:
    case kFloorFalls:
        if (self->mState < kFloorHangStart) {
            self->mState = message;
            self->mCount = value;
        }
        break;
    case kFloorMessageA6:
        self->xa6_ = value;
        break;
    case kFloorMessageWay:
        self->mWay = value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewFallingFloor(s32 model, s32 thermal, Vec4* position, Angles* rotation) {
    FallingFloor* self = ActorNew(6, 0x2000, sizeof(FallingFloor), 0x10);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FallingFloorUpdate, (ActorFunc)FallingFloorEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        ActorSetMessage(self, (ActorMessageFunc)FallingFloorMessage);
        if (FallingFloorInit(self, model, thermal, position, rotation) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
