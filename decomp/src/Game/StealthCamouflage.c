#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/NameHash.h"
#include "Engine/Object.h"
#include "Engine/Refraction.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/MerylAlly.h"
#include "Game/Status.h"
#include "Game/WeaponUse.h"

/* The stealth camouflage: Snake, and his own body in the first person, are drawn as glass while it is on. */

enum { kGunFire = 0x20 };           /* a flag of that body's shadow, or of what hangs on it (a guess) */

/* A second actor, on a list that runs early: gives him back the flag that StealthUpdate takes away. */
typedef struct StealthShadow {
    Actor mActor;                   /* 0x00 */
    s32* mFlags;                    /* 0x30 */
    s32* x34_;                      /* 0x34 */
} StealthShadow;
CHECK_SIZEOF(StealthShadow, 0x38);

typedef struct Stealth {
    Actor mActor;                   /* 0x00 */
    Actor* mGlass;                  /* 0x30  Snake's */
    Actor* mOwnGlass;               /* 0x34  his own body's */
    u8 x38_[4];
    s32 mFlags;                     /* 0x3C  0x1000000 of Snake's object, as it was */
    s32 x40_;                       /* 0x40 */
    StealthShadow* mShadow;         /* 0x44 */
} Stealth;
CHECK_SIZEOF(Stealth, 0x48);

static void StealthUpdate(Stealth* self) {
    if (SnakeActorPtr == NULL) {
        return;
    }
    fn_7F07AA5C(0x4000000000000000LL, 0);
    if (self->mGlass == NULL) {
        self->mGlass = fn_7F2D02B8(SnakeActorPtr->mObject, 1);
        if (self->mGlass != NULL) {
            self->mGlass->mWait = NameHash("rai_stealth_work");
        }
    }
    self->mFlags = SnakeActorPtr->mObject->mFlags & 0x1000000;
    SnakeActorPtr->mObject->mFlags &= ~0x1000000;
    if (lbl_80580B5C != NULL && self->mOwnGlass == NULL) {
        self->mOwnGlass = fn_7F2D02B8(lbl_80580B5C->mObject, 1);
    }
    if (lbl_80580B5C->mShadow != NULL) {
        lbl_80580B5C->mShadow->mFlags |= kGunFire;
    }
}

static void StealthEnd(Stealth* self) {
    Actor* glass;

    SnakeStatusClear(0x4000000000000000LL, 0);
    if (self->mShadow != NULL) {
        ActorEndIfAlive(self->mShadow);
    }
    if (SnakeActorPtr != NULL) {
        if (self->mGlass != NULL) {
            glass = ActorFind(self->mGlass);
            if (glass != NULL && (u32)glass->mWait == NameHash("rai_stealth_work")) {
                ActorEndNowIfAlive(self->mGlass);
            }
            RefractionRemove(SnakeActorPtr->mObject);
        }
    }
    if (self->mOwnGlass != NULL) {
        RefractionRemove(lbl_80580B5C->mObject);
    }
}

static void StealthShadowUpdate(StealthShadow* self) {
    if (SnakeActorPtr != NULL) {
        SnakeActorPtr->mObject->mFlags |= *self->mFlags;
        if (lbl_80580B5C->mShadow != NULL && lbl_80580B5C != NULL) {
            lbl_80580B5C->mShadow->mFlags &= ~kGunFire;
        }
    }
}

void* NewStealthCamouflage(void) {
    Stealth* self;
    StealthShadow* shadow;

    self = ActorNew(10, 0x2000, sizeof(Stealth), 0x60);
    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)StealthUpdate, (ActorFunc)StealthEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    shadow = ActorNew(3, 0x2000, sizeof(StealthShadow), 0x1C);
    if (shadow == NULL) {
        ActorEnd(self);
        return NULL;
    }
    ActorSetFuncs(shadow, (ActorFunc)StealthShadowUpdate, NULL);
    shadow->mFlags = &self->mFlags;
    shadow->x34_ = &self->x40_;
    self->mShadow = shadow;
    fn_7F07AA5C(0x4000000000000000LL, 0);
    gState->x15b8_[3] |= 0x1020;
    return self;
}
