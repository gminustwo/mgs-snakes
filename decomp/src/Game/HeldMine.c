#include "Engine/Actor.h"
#include "Engine/Object.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/C4.h"
#include "Game/Claymore.h"
#include "Game/ClaymoreBlast.h"
#include "Game/Items.h"
#include "Game/MerylAlly.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Walls.h"
#include "Game/WeaponUse.h"
#include "Sdk/MTX.h"

/* C4 or a claymore in Snake's hand: its two models, and what happens when he puts it down. What stays there is an actor of its own. */

enum { kC4 = 0, kClaymore = 1 };
enum { kMostLaid = 16 };                /* of each kind, in the whole stage */
enum { kPauseC4 = 32, kPauseClaymore = 60 };    /* frames until he has the next one in his hand */

/* HeldMineState.mAct */
enum { kLays = 1, kPutsOnFloor = 2, kPutsOnBody = 10, kPutsOnWall = 11 };

/* What Snake does with it. */
typedef struct HeldMineState {
    u32 mAct;                       /* 0x00 */
    s32 x04_;
    C4Holder* mBody;                /* 0x08  on whom he puts it */
    s32 x0c_;
    ControlWall mWall;              /* 0x10  or on what */
} HeldMineState;

typedef struct MineModels {
    s32 mModel;                     /* 0x0 */
    s32 mOwnModel;                  /* 0x4  for the first person */
} MineModels;

typedef struct HeldMine {
    Actor mActor;                   /* 0x00 */
    Body mBody;                     /* 0x30  as the others see it */
    Body mOwnBody;                  /* 0x5C  as the first person does */
    Control* mControl;              /* 0x88  Snake's */
    Body** mHolder;                 /* 0x8C */
    s32* mPart;                     /* 0x90  the part of him that holds it */
    HeldMineState* mState;          /* 0x94 */
    s32 x98_;                       /* 0x98 */
    s32 mWait;                      /* 0x9C  frames until he takes the next one */
    s32 mKind;                      /* 0xA0 */
    s32 mView;                      /* 0xA4  that shows him */
    s32 mHidden;                    /* 0xA8  the bit of Object.mFlags for it */
    s32 mIsLaid;                    /* 0xAC  he is laying a claymore; Game/ClaymoreBeam.c looks at it */
} HeldMine;
CHECK_SIZEOF(HeldMine, 0xB0);

static s32 sWeapons[2] = {9, 8};    /* of gWeaponNames */
static MineModels sModels[2] = {{0x19932, 0x19932}, {0x199ED, 0x174A1}};

static void HeldMineUpdate(HeldMine* self) {
    s32 hidden = self->mHidden;
    s32 kind;
    u32 act;
    Matrix* hand;

    MapSetCurrent(self->mControl->mMapBit);
    ObjectUseTextures(self->mBody.mObject, self->mControl->mMapBit);
    if (self->mWait > 0) {
        self->mBody.mObject->mFlags |= 3 * kObjectNotIn;
        self->mOwnBody.mObject->mFlags |= 3 * kObjectNotIn;
        self->mWait--;
        return;
    }
    kind = self->mKind;
    if (SnakeActorPtr->mObject->mFlags & hidden) {
        fn_7F042B74(&self->mOwnBody, *self->mHolder, *self->mPart);
        self->mBody.mObject->mFlags |= kObjectNotIn;
        self->mBody.mObject->mFlags &= ~(kObjectNotIn << 1);
        if (gSnakeStatus & 1) {
            self->mOwnBody.mObject->mFlags &= ~kObjectNotIn;
        }
    } else {
        fn_7F042B74(&self->mBody, *self->mHolder, *self->mPart);
        self->mBody.mObject->mFlags &= ~kObjectNotIn;
        self->mBody.mObject->mFlags &= ~(kObjectNotIn << 1);
        self->mOwnBody.mObject->mFlags |= kObjectNotIn;
    }
    hand = &SnakeActorPtr->mObject->mParts[6].mMatrix;
    act = self->mState->mAct;
    self->mIsLaid = 0;
    switch (act) {
    case kLays:
        if (kind == kClaymore) {
            self->mIsLaid = 1;
        }
        break;
    case kPutsOnFloor:
    case kPutsOnBody:
    case kPutsOnWall:
        if (AmmoCount(sWeapons[kind]) == 0) {
            break;
        }
        switch (kind) {
        case kC4: {
            Matrix at;

            if (lbl_80580946 == kMostLaid) {
                return;
            }
            SoundPlayAt(0x31, &gSnakePosition, 1);
            at = *hand;
            if (act == kPutsOnWall) {
                Vec4 before = {0.0f, 0.0f, -250.0f, 0.0f};
                Vec4 place;
                Vec4 toWall;

                MatrixGetPlace(hand, &place);
                TransformMake(&place, &self->mControl->mRotation);
                TransformPoints(&before, &before, 1);
                if (fn_7F10B764(&self->mState->mWall, &place, &before)) {
                    f32 length;

                    fn_7F10B7A4(&toWall);
                    length = VecLength(&toWall);
                    if (length > 50.0f) {
                        VecSetLength(&toWall, &toWall, 0.0f, length - 50.0f);
                        PSVEC4Add(&place, &toWall, &place);
                        MatrixSetPlace(&place, &at);
                    }
                }
            } else if (act == kPutsOnFloor) {
                Vec4 below = {47.5f, -131.5f, 7.5f, 0.0f};
                f32 height;

                TransformSet(hand);
                TransformPoints(&below, &below, 1);
                fn_7F1070C0(&height, &below, &self->mState->mWall);
                if (below.y - height > 20.0f) {
                    at.mRow[3].y = height + 20.0f;
                }
            }
            if (act == kPutsOnFloor) {
                NewC4(&at, 3, &self->mState->mWall, 1);
            } else if (act == kPutsOnWall) {
                NewC4(&at, 3, &self->mState->mWall, 0);
            } else {
                NewC4(&at, 3, self->mState->mBody, kC4OnBody);
            }
            self->mWait = kPauseC4;
            break;
        }
        case kClaymore:
            if (gClaymores == kMostLaid) {
                return;
            }
            SoundPlayAt(0xB0, &gSnakePosition, 1);
            NewClaymore(hand, 3, &self->mState->mWall, 1);
            self->mWait = kPauseClaymore;
            break;
        }
        self->mBody.mObject->mFlags |= 3 * kObjectNotIn;
        self->mOwnBody.mObject->mFlags |= 3 * kObjectNotIn;
        AmmoUse(sWeapons[kind], 1);
        break;
    }
}

static void HeldMineEnd(HeldMine* self) {
    if (SnakeActorPtr != NULL) {
        ObjectDetach(SnakeActorPtr->mObject, self->mBody.mObject);
    }
    fn_7F042AAC(&self->mBody);
    fn_7F042AAC(&self->mOwnBody);
    lbl_80580B58 = NULL;
    lbl_80580B54 = NULL;
}

static s32 HeldMineInit(HeldMine* self, Body** holder, s32* part, s32 kind) {
    Body* body;

    body = &self->mBody;
    fn_7F04272C(body, sModels[kind].mModel, 0x32);
    if (body->mObject == NULL) {
        return -1;
    }
    fn_7F042B74(body, *holder, *part);
    body = &self->mOwnBody;
    fn_7F04272C(body, sModels[kind].mOwnModel, 0x32);
    if (body->mObject == NULL) {
        return -1;
    }
    fn_7F042B74(body, *holder, *part);
    ObjectAttach(SnakeActorPtr->mObject, self->mBody.mObject);
    lbl_80580B48 = sModels[kind].mModel;
    lbl_80580B58 = &self->mBody;
    lbl_80580B54 = &self->mOwnBody;
    if (SnakeActorPtr->mObject->mFlags & kObjectNotIn) {
        fn_7F07AA5C(0x40000000, 0);
    }
    self->mOwnBody.mObject->mFlags |= 3 * kObjectNotIn;
    if (kind == kClaymore) {
        self->mIsLaid = 0;
        ActorLink(self, fn_7F2591B0(&SnakeActorPtr->mObject->mParts[6].mMatrix, &self->mIsLaid));
    }
    return 0;
}

static void* HeldMineNew(Control* control, Body** holder, s32* part, HeldMineState* state, s32 r7, s32 kind) {
    HeldMine* self = ActorNew(5, 0x2000, sizeof(HeldMine), 0x18);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)HeldMineUpdate, (ActorFunc)HeldMineEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (HeldMineInit(self, holder, part, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mControl = control;
        self->mHolder = holder;
        self->mPart = part;
        self->mState = state;
        self->x98_ = r7;
        self->mKind = kind;
        self->mView = lbl_80580AA4;
        self->mHidden = kObjectNotIn << self->mView;
    }
    return self;
}

void* NewHeldC4(Control* control, Body** holder, s32* part, HeldMineState* state, s32 r7) {
    return HeldMineNew(control, holder, part, state, r7, kC4);
}

void* NewHeldClaymore(Control* control, Body** holder, s32* part, HeldMineState* state, s32 r7) {
    return HeldMineNew(control, holder, part, state, r7, kClaymore);
}
