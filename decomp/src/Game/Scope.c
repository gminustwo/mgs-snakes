#include "Engine/Actor.h"
#include "Engine/Pad.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/ZoomCamera.h"
#include "Game/WeaponUse.h"
#include "Game/Sights.h"
#include "Game/Situation.h"

/* The scope that Snake looks through: a camera of its own that zooms, and what is drawn over the picture. */

enum { kSituationScope = 0x80 };    /* a guess */

typedef struct Scope {
    Actor mActor;                   /* 0x00 */
    Body mBody;                     /* 0x30 */
    Control* mControl;              /* 0x5C */
    Body** mHolder;                 /* 0x60 */
    s32* mPart;                     /* 0x64 */
    s32 x68_;                       /* 0x68 */
    Camera* mEyes;                  /* 0x6C  the camera that looks out of his eyes (a guess) */
    Camera* mCamera;                /* 0x70 */
    Pad* mPad;                      /* 0x74 */
    void* mOverlay;                 /* 0x78 */
    void* mZoom;                    /* 0x7C  the actor that moves mCamera */
    s32 mIsRaised;                  /* 0x80  1: Snake wasn't drawn in his view any more */
    s32 mView;                      /* 0x84 */
    u8 x88_[4];
} Scope;
CHECK_SIZEOF(Scope, 0x8C);

static void ScopeNothing(Scope* self);

static void ScopeLook(Scope* self) {
    if (self->mZoom == NULL) {
        self->mZoom = fn_7F27FF9C(&self->mCamera, lbl_80580AF8[0], gPads, 0, 2.0f, 24.0f, 0.15f, 0x51BBC9);
        ActorLink(self, self->mZoom);
    }
    if (self->mOverlay == NULL) {
        self->mOverlay = fn_7F280274(NULL);
        ActorLink(self, self->mOverlay);
    }
}

static void ScopeNothing(Scope* self) {
}

static void ScopeUpdate(Scope* self) {
    ScopeLook(self);
    if (self->mIsRaised == 0 && (*self->mHolder)->mObject->mFlags & kObjectNotIn << self->mView) {
        SituationFlagsClear(kSituationScope);
        self->mIsRaised = 1;
    }
    ScopeNothing(self);
}

static void ScopeEnd(Scope* self) {
    fn_7F042AAC(&self->mBody);
}


static void ScopeBegin(Scope* self) {
    ScopeLook(self);
    SituationFlagsSet(kSituationScope);
    ActorLink(self, NewScopeDisplay(1.0f));
}

static s32 ScopeInit(Scope* self, Control* control, Body** holder, s32* part) {
    ScopeBegin(self);
    self->mPad = &gPads[lbl_80580AA4];
    self->mEyes = lbl_80580AF8[lbl_80580AA4];
    fn_7F04272C(&self->mBody, 0x317216, 0x12);
    if (self->mBody.mObject == NULL) {
        return -1;
    }
    fn_7F042B74(&self->mBody, SnakeActorPtr, 6);
    self->mBody.mObject->mFlags |= 0x3000;
    self->mBody.mObject->mFlags &= ~0x2000;
    return 0;
}

void* NewScope(Control* control, Body** holder, s32* part, s32 x68) {
    Scope* self = ActorNew(5, 0x2000, sizeof(Scope), 0x20);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScopeUpdate, (ActorFunc)ScopeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ScopeInit(self, control, holder, part) < 0) {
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
