#include "Engine/Actor.h"
#include "Engine/ObjectDraw.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/GunShots.h"
#include "Game/OcelotGun.h"

/* What Ocelot holds in his hand: an object of its own with motions, his revolver (a guess: it flashes, and it hangs on his part 6).
 * He tells it what to do by the bits of a word of his. */

enum {                              /* the word; a bit is cleared once it is done */
    kGunMotion0 = 1,                /* plays the motion 0 to its end */
    kGunMotion1 = 2,
    kGunFlash = 4,
    kGunStill = 8,
    kGunHide = 0x10,
    kGunShow = 0x20,
    kGunNothing = 0x8000            /* set as long as there is nothing to do */
};

typedef struct OcelotGun {
    Actor mActor;                   /* 0x000 */
    Object* mObject;                /* 0x030  mBody's */
    u8 x34_[0xC];
    Control mControl;               /* 0x040 */
    u8 x120_[0xB0];
    Body mBody;                     /* 0x1D0 */
    Body* mOwner;                   /* 0x1FC  who holds it */
    Matrix* mHand;                  /* 0x200  where his hand is */
    Matrix mMatrix;                 /* 0x204  not turned, at 0 */
    s32* mOrders;                   /* 0x244 */
    s32 mModel;                     /* 0x248 */
    s32 mOrder;                     /* 0x24C  what it does now */
    u8 x250_[0x10];
} OcelotGun;
CHECK_OFFSETOF(OcelotGun, mBody, 0x1D0);
CHECK_OFFSETOF(OcelotGun, mOrders, 0x244);
CHECK_SIZEOF(OcelotGun, 0x260);

extern OcelotGun* gOcelotGun;       /* 80557718 */


void OcelotGunEnd(OcelotGun* self) {
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    gOcelotGun = NULL;
}

static void OcelotGunObey(OcelotGun* self) {
    Body* body = &self->mBody;
    s32 orders;

    while (*self->mOrders != kGunNothing) {
        orders = *self->mOrders;

        if (orders & kGunMotion0) {
            fn_7F042C94(body, 0, 0, 0, 0, 40);
            self->mBody.mMotion->mLayers->mFlags &= ~2;
            self->mOrder = *self->mOrders;
            *self->mOrders &= ~kGunMotion0;
        } else if (orders & kGunMotion1) {
            fn_7F042C94(body, 0, 1, 0, 0, 40);
            self->mBody.mMotion->mLayers->mFlags &= ~2;
            self->mOrder = *self->mOrders;
            *self->mOrders &= ~kGunMotion1;
        } else if (orders & kGunFlash) {
            Matrix at = *self->mHand;

            at.mRow[3].x += -200.0f;
            at.mRow[3].y += 30.0f;
            at.mRow[3].z += 55.0f;
            fn_7F260828(&at, 0);
            *self->mOrders &= ~kGunFlash;
        } else if (orders & kGunStill) {
            self->mBody.mMotion->mLayers->mFlags |= 2;
            *self->mOrders &= ~kGunStill;
        } else if (orders & kGunHide) {
            *self->mOrders &= ~kGunHide;
            self->mBody.mObject->mFlags |= 0x3000;
        } else if (orders & kGunShow) {
            *self->mOrders &= ~kGunShow;
            self->mBody.mObject->mFlags &= ~0x3000;
        }
    }
    switch (self->mOrder) {
    case kGunMotion0:
        if (self->mBody.mMotion->mLayers->mFlags & 4) {
            fn_7F042C94(body, 0, -1, 0, 0, 0);
            self->mBody.mMotion->mLayers->mFlags |= 2;
            self->mOrder = kGunNothing;
        }
        break;
    case kGunMotion1:
        if (self->mBody.mMotion->mLayers->mFlags & 4) {
            fn_7F042C94(body, 0, -1, 0, 0, 0);
            self->mBody.mMotion->mLayers->mFlags |= 2;
            self->mOrder = kGunNothing;
        }
        break;
    }
}

void OcelotGunUpdate(OcelotGun* self) {
    OcelotGunObey(self);
    fn_7F04291C(&self->mBody);
    fn_7F023170(&self->mControl);
    fn_7F0429C4(&self->mBody);
    self->mBody.mMotion->mLayers->mFlags |= 2;
}

s32 OcelotGunInit(OcelotGun* self, Body* owner, Matrix* hand, s32* orders, s32 model) {
    Body* body = &self->mBody;

    fn_7F04272C(body, model, 0x22);
    fn_7F022FB4(&self->mControl, 0, 0, 0);
    fn_7F042C2C(body, 1, 0x26F426, 0x20000);
    fn_7F042C94(body, 0, 0, 0, 0, 40);
    fn_7F042B6C(body, &self->mControl.mStep);
    fn_7F023E5C(&self->mControl, body);
    fn_7F042B74(&self->mBody, owner, 6);
    ObjectAttach(self->mBody.mObject, owner->mObject);
    self->mObject = body->mObject;
    self->mOwner = owner;
    self->mOrders = orders;
    self->mMatrix = kIdentity;
    self->mHand = hand;
    self->mModel = model;
    self->mOrder = *self->mOrders = kGunNothing;
    return 0;
}

void* NewOcelotGun(Body* owner, Matrix* hand, s32* orders, s32 model) {
    OcelotGun* self = ActorNew(6, 0x2000, sizeof(OcelotGun), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)OcelotGunUpdate, (ActorFunc)OcelotGunEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (OcelotGunInit(self, owner, hand, orders, model) < 0) {
            ActorEnd(self);
            return NULL;
        }
        gOcelotGun = self;
    }
    return self;
}
