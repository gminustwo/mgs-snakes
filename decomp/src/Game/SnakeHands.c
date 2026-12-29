#include "Engine/Actor.h"
#include "Engine/Object.h"
#include "Game/Body.h"
#include "Game/Bullet.h"
#include "Game/Control.h"
#include "Game/SnakeHands.h"
#include "Game/Status.h"
#include "Game/WeaponUse.h"

static s8 sFired;                   /* 80580008  the weapon fired since the last frame, -1: none */

/* Every part of what he holds is hidden, or shown where he himself is. */
static void SnakeHandsUpdate(void* self) {
    u64 isHidden;
    Object* object;
    ObjectPart* part;
    s32 i;
    s32 notIn;
    s32 own;

    if (gPause != 0) {
        return;
    }
    if (SnakeActorPtr == NULL || lbl_80580B5C == NULL) {
        return;
    }
    lbl_80580A24 = -1;
    if (sFired >= 0) {
        lbl_80580A24 = sFired;
    }
    sFired = -1;
    isHidden = SnakeStatus(0x40000000, 0);
    if (lbl_80580B58 != NULL) {
        object = lbl_80580B58->mObject;
        part = object->mParts;
        notIn = SnakeActorPtr->mObject->mFlags & 0x3000;
        for (i = 0; i < object->mPartCount; i++) {
            if (isHidden) {
                part->mFlags |= 0x3000;
            } else {
                part->mFlags &= ~0x3000;
            }
            part->mFlags |= notIn;
            part++;
        }
        if (isHidden) {
            object->mFlags |= 0x1000000;
        } else {
            object->mFlags &= ~0x1000000;
        }
    }
    if (lbl_80580B54 != NULL) {
        object = lbl_80580B54->mObject;
        part = object->mParts;
        own = lbl_80580B5C->mShadow != NULL ? lbl_80580B5C->mShadow->mFlags & 0x300 : 0;
        own >>= 8;
        own <<= 12;
        for (i = 0; i < object->mPartCount; i++) {
            if (isHidden) {
                part->mFlags |= 0x3000;
            } else {
                part->mFlags &= ~0x3000;
            }
            part->mFlags |= own;
            part++;
        }
    }
    if (SnakeStatus(0, 0x8000000000000100ULL)) {
        if (lbl_80580B5C->mShadow != NULL) {
            lbl_80580B5C->mShadow->mFlags |= 0x300;
        }
    }
}

void* fn_7F256880(void) {
    void* self = ActorNew(10, 0x2000, sizeof(ActorListEnd), 0x20);

    if (self != NULL) {
        ActorSetFuncs(self, SnakeHandsUpdate, NULL);
    }
    sFired = -1;
    return self;
}

void fn_7F2568E4(s32 weapon) {
    sFired = weapon;
}

void fn_7F2568F0(void) {
    lbl_80580A24 = -1;
}
