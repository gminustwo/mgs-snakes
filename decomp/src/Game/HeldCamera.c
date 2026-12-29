#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Pad.h"
#include "Game/Body.h"
#include "Game/CameraWork.h"
#include "Game/Caption.h"
#include "Game/Codec.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/HeldCamera.h"
#include "Game/HudFlags.h"
#include "Game/Shutter.h"
#include "Game/ZoomCamera.h"
#include "Game/WeaponUse.h"
#include "Game/MerylAlly.h"
#include "Game/PhotoCheck.h"
#include "Game/PhotoSave.h"
#include "Game/SecondView.h"
#include "Game/Situation.h"
#include "Game/SnakeLook.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Sound/Driver.h"

/* The camera as an item (and the item 21, that looks the same): Snake looks through it, and a picture is taken when the button is pressed: the
   game stands still, an actor of its own shows the picture, and may be told to save it. */

enum { kItemCamera = 15, kItemOther = 21 };     /* 21: tells where the targets of Game/PhotoCheck.c are (a guess) */

enum { kStateLooks = 0, kStateShoots = 1, kStateShows = 2, kStateWaits = 3 };

enum { kWasLooking = 0x80 };        /* mLast */


static void HeldCameraBack(HeldCamera* self);

static s32 HeldCameraMessage(HeldCamera* self, s32 message, s32 value) {
    switch (message) {
    case 0x10:
        ActorSendToChildren(self, 2, 8);
        SoundPlay(0, 0x3F, 0x11);
        break;
    case 0x20:
        PauseSet(4);
        self->mState = kStateShows;
        self->mTime = 0;
        self->mFlags = 1;
        fn_7F22ED88();
        GameStatusPush();
        HudFlagsPush();
        CaptionHide();
        fn_7F191328(1);
        HudFlagsSet(8);
        HudFlagsSet(0x40000);
        HudFlagsSet(4);
        HudFlagsSet(0x20);
        HudFlagsSet(3);
        fn_7F399F58(5, 3);
        fn_7F3AED60(1);
        self->mWait = 6;
        break;
    case 0x40:
        SnakeStatusClear(0x20006000000LL, 0);
        PauseClear(4);
        self->mState = kStateLooks;
        break;
    case 0x80:
        self->mLast = kWasLooking;
        HeldCameraBack(self);
        break;
    case 1:
        self->mLast = 0;
        break;
    case 2:
        self->x84_ = value;
        break;
    case 0xFF01:
        self->mActor.mFlags |= kActorEndedByOwner;
        ActorEnd(self);
        return -1;
    }
    return 0;
}

static void HeldCameraBack(HeldCamera* self) {
    s32 flags;

    flags = HudFlagsGet(0x100000);
    flags |= HudFlagsGet(0x200000);
    fn_7F3AED60(0);
    if (self->mFlags & 1) {
        GameStatusPop();
        HudFlagsPop();
        if (flags & 0x100000) {
            HudFlagsSet(0x100000);
        } else {
            HudFlagsClear(0x100000);
        }
        if (flags & 0x200000) {
            HudFlagsSet(0x200000);
        } else {
            HudFlagsClear(0x200000);
        }
        self->mFlags &= ~1;
    }
    fn_7F191328(0);
    fn_7F39A0F4(5, 3);
    SecondViewUncover();
}

static void HeldCameraLook(HeldCamera* self) {
    if (self->mZoom == NULL) {
        self->mZoom = fn_7F27FF9C(&self->mCamera, lbl_80580AF8[0], gPads, 0, 2.0f, 24.0f, 0.15f,
            self->mItem == kItemCamera ? 0x7B372B : 0x668C57);
        ActorLink(self, self->mZoom);
    }
    if (self->mOverlay == NULL) {
        self->mOverlay = fn_7F280274(NULL);
        ActorLink(self, self->mOverlay);
    }
}

static void HeldCameraTry(HeldCamera* self) {
    Pad* pad;

    if (gPause != 0) {
        return;
    }
    pad = self->mPad;
    if (++self->mTime > 30 && pad->mPressed & kPadSquare && self->mLast != kWasLooking && self->mWait <= 0 && PlayHasStopped() != 1) {
        fn_7F07AA5C(0x20006000000LL, 0);
        PauseSet(4);
        ActorSendToChildren(self, 8, 0);
        ActorLink(self, fn_7F257868());
        self->mState = kStateShoots;
        return;
    }
    if (self->mItem == kItemOther && self->mTime > 20) {
        PhotoCheck(self, kPhotoPrepare);
    }
}

static void HeldCameraShow(HeldCamera* self) {
    self->mTime++;
    if (self->mTime == 50) {
        fn_7F279D40(1, 0, 0, 0);
    } else if (self->mTime == 51) {
        SnakeStatusClear(0x20006000000LL, 0);
        self->mState = kStateLooks;
        PauseClear(4);
        HeldCameraBack(self);
    }
}

static void HeldCameraUpdate(HeldCamera* self) {
    HeldCameraLook(self);
    if (ViewCamera(self->mCamera->mView) != self->mCamera) {
        ViewChange(self->mCamera->mView);
    }
    if (SnakeActorPtr != NULL && !(SnakeActorPtr->mObject->mFlags & kObjectNotIn)) {
        SituationFlagsSet(0x201);
        self->mCamera->mEye = gCameraFollowed[0];
        CameraSetAngles(self->mCamera, FirstPersonPitch);
        return;
    }
    SituationFlagsClear(0x201);
    switch (self->mState) {
    case kStateLooks:
        ActorSendToChildren(self, 2, 0x10);
        if (self->mWait > 0) {
            self->mWait--;
        }
        HeldCameraTry(self);
        break;
    case kStateShows:
        self->mShow(self);
        break;
    case kStateWaits:
        ActorSendToChildren(self, 2, 0x10);
        break;
    }
}

static void HeldCameraEnd(HeldCamera* self) {
    if (self->mCamera != NULL) {
        ViewChange(self->mCamera->mView);
    }
    fn_7F0259FC(self->mCamera);
    lbl_7F4860BC = 0x10;
    lbl_7F4860C0[0] = 0x10;
    fn_7F042AAC(&self->mBody);
}

static void HeldCameraBegin(HeldCamera* self, Control* control, s32 item) {
    HeldCameraLook(self);
}

static s32 HeldCameraInit(HeldCamera* self, Control* control, Body** holder, s32* part, s32 item) {
    void* frame;

    self->mItem = item;
    HeldCameraBegin(self, control, item);
    SituationFlagsSet(0x201);
    self->mPad = &GvPads[lbl_80580AA4];
    self->mEyes = lbl_80580AF8[lbl_80580AA4];
    self->mState = kStateLooks;
    self->mLast = kWasLooking;
    self->mTime = 0;
    self->mWait = 0;
    ActorSetMessage(self, (ActorMessageFunc)HeldCameraMessage);
    frame = fn_7F25758C(2.0f, 24.0f);
    if (frame == NULL) {
        return -1;
    }
    ActorLink(self, frame);
    self->mShow = (ActorFunc)HeldCameraShow;
    fn_7F04272C(&self->mBody, 0x16E56, 0x12);
    if (self->mBody.mObject == NULL) {
        return -1;
    }
    fn_7F042B74(&self->mBody, SnakeActorPtr, 6);
    self->mBody.mObject->mFlags |= 0x3000;
    self->mBody.mObject->mFlags &= ~0x2000;
    return 0;
}

static void* NewHeldCameraOf(Control* control, Body** holder, s32* part, s32 x68, s32 item) {
    HeldCamera* self = ActorNew(10, 0x2000, sizeof(HeldCamera), 0x20);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)HeldCameraUpdate, (ActorFunc)HeldCameraEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (HeldCameraInit(self, control, holder, part, item) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mControl = control;
        self->mHolder = holder;
        self->mPart = part;
        self->x68_ = x68;
        self->mView = lbl_80580AA4;
    }
    return self;
}

void* NewHeldCamera(Control* control, Body** holder, s32* part, s32 x68) {
    return NewHeldCameraOf(control, holder, part, x68, kItemCamera);
}
