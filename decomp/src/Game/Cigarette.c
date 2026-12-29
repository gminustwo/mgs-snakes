#include "Engine/Actor.h"
#include "Engine/Object.h"
#include "Game/Body.h"
#include "Game/Control.h"

/* The cigarette that Snake smokes: its tip glows up and down again, and after each drag he waits. */

enum { kTip = 3, kHeadPart = 1, kDragFrames = 30, kRestFrames = 290, kHiddenA = 0x1000, kHiddenB = 0x2000 };

typedef struct Cigarette {
    Actor mActor;                   /* 0x000 */
    Body mBody;                     /* 0x030 */
    Control* mControl;              /* 0x05C */
    Body** mHolder;                 /* 0x060 */
    s32* mPart;                     /* 0x064  the part of him it is stuck to */
    s32 x68_;                       /* 0x068 */
    Vec4 mGlow;                     /* 0x06C  the tip's color; x (red) goes from 100 to 255 */
    Lighting mLighting;             /* 0x07C  of the tip */
    s32 mWait;                      /* 0x0FC */
    s16 mWay;                       /* 0x100  1: it gets brighter, -1: darker */
} Cigarette;
CHECK_SIZEOF(Cigarette, 0x104);

static void CigaretteUpdate(Cigarette* self) {
    if (SnakeActorPtr->mObject->mFlags & kHiddenA) {
        self->mBody.mObject->mFlags |= kHiddenA;
        self->mBody.mObject->mFlags &= ~kHiddenB;
    } else {
        self->mBody.mObject->mFlags &= ~(kHiddenA | kHiddenB);
    }
    ObjectUseTextures(self->mBody.mObject, gTextureSet);
    fn_7F042B74(&self->mBody, *self->mHolder, *self->mPart);
    self->mLighting.mPlaces = self->mBody.mObject->mParts[kHeadPart].mLight->mPlaces;
    self->mLighting.mColorRows = self->mBody.mObject->mParts[kHeadPart].mLight->mColorRows;
    if (self->mWait == 0) {
        self->mGlow.x += 2.0f * self->mWay;
        if (self->mGlow.x >= 255.0f) {
            self->mGlow.x = 255.0f;
            if (self->mWay == 1) {
                self->mWait = kDragFrames;
            }
            self->mWay = -1;
        }
        if (self->mGlow.x <= 100.0f) {
            if (self->mWay == -1) {
                self->mWait = kRestFrames;
            }
            self->mWay = 1;
        }
    } else {
        self->mWait--;
    }
    self->mLighting.mColors[3].x = self->mGlow.x;
    self->mLighting.mColors[3].y = self->mGlow.y;
    self->mLighting.mColors[3].z = self->mGlow.z;
    self->mBody.mObject->mParts[kTip].mLight = &self->mLighting;
}

static void CigaretteEnd(Cigarette* self) {
    if (SnakeActorPtr != NULL) {
        ObjectDetach(SnakeActorPtr->mObject, self->mBody.mObject);
    }
    fn_7F042AAC(&self->mBody);
}

static Vec4 sGlow = {120.0f, 90.0f, 90.0f, 0.0f};

static s32 CigaretteInit(Cigarette* self, Body** holder, s32* part) {
    Body* body = &self->mBody;

    fn_7F04272C(body, 0x19987, 0x32);
    fn_7F042B74(body, *holder, *part);
    ObjectAttach(SnakeActorPtr->mObject, self->mBody.mObject);
    self->mGlow = sGlow;
    self->mWait = 0;
    self->mWay = 1;
    return 0;
}

void* NewCigarette(Control* control, Body** holder, s32* part, s32 x68) {
    Cigarette* self = ActorNew(5, 0x2000, sizeof(Cigarette), 0x20);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CigaretteUpdate, (ActorFunc)CigaretteEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (CigaretteInit(self, holder, part) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mControl = control;
        self->mHolder = holder;
        self->mPart = part;
        self->x68_ = x68;
    }
    return self;
}
