#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectFlags.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Book.h"
#include "Game/Control.h"
#include "Game/Items.h"
#include "Game/MerylAlly.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Walls.h"
#include "Game/WeaponUse.h"

/* The weapon 21, BOOK, in Snake's hand: two models of it, one for each way to see him, that he opens and lays on the ground. */

enum {
    kBookModel = 0x149F94,
    kBook = 21,
    kBooks = 16,                    /* that may lie around, as in Game/Book.c */
    kHiddenA = 0x1000, kHiddenB = 0x2000,
    kLays = 2, kReads = 0x11,       /* *mState */
    kOpened = -0x708,               /* 158 degrees */
    kNextBook = 40                  /* frames without one in his hand */
};

/* What Snake's actor tells the weapon in his hand. */
typedef struct HeldState {
    s32 mAct;                       /* 0x00 */
    u8 x04_[0xC];
    ControlWall mFloor;             /* 0x10  the ground in front of him (a guess) */
} HeldState;

typedef struct HeldBook {
    Actor mActor;                   /* 0x000 */
    Body mBody;                     /* 0x030  as others see it */
    Body mOwnBody;                  /* 0x05C  as he sees it (a guess) */
    Control* mControl;              /* 0x088 */
    Body** mHolder;                 /* 0x08C */
    s32* mPart;                     /* 0x090  the part of him it is in */
    HeldState* mState;              /* 0x094 */
    Angles mTurns[2];               /* 0x098  its two halves */
    s32 mWait;                      /* 0x0A8  frames until he takes the next one */
    s32 mOpens;                     /* 0x0AC */
    Lighting mLighting;             /* 0x0B0 */
} HeldBook;
CHECK_SIZEOF(HeldBook, 0x130);

static Vec4 sInHand = {-4.0f, -277.0f, 72.0f, 0.0f};
static Angles sTurnInHand = {0x400, 0, 0x200, 0};

static void HeldBookPlace(HeldBook* self, Matrix* hand, Vec4* offset, Angles* turn) {
    Matrix whole, first, second;
    Vec4 at;

    TransformSet(hand);
    TransformPoints(offset, &at, 1);
    TransformTurn(turn);
    TransformGet2(&whole);
    MatrixSetPlace(&at, &whole);
    TransformMake(&lbl_7F493220, &self->mTurns[0]);
    TransformGet2(&first);
    PSMTX44Concat(&first, &whole, &first);
    TransformMake(&lbl_7F493220, &self->mTurns[1]);
    TransformGet2(&second);
    PSMTX44Concat(&second, &whole, &second);
    self->mBody.mTextureSet = (*self->mHolder)->mTextureSet;
    ObjectUseTextures(self->mBody.mObject, (*self->mHolder)->mTextureSet);
    self->mBody.mObject->mMatrix = whole;
    self->mBody.mObject->mParts[0].mMatrix = first;
    self->mBody.mObject->mParts[1].mMatrix = second;
    self->mOwnBody.mTextureSet = (*self->mHolder)->mTextureSet;
    ObjectUseTextures(self->mOwnBody.mObject, (*self->mHolder)->mTextureSet);
    self->mOwnBody.mObject->mMatrix = whole;
    self->mOwnBody.mObject->mParts[0].mMatrix = first;
    self->mOwnBody.mObject->mParts[1].mMatrix = second;
}

/* How the ground slopes half a meter ahead, which way the book looks: a pitch. */
static s32 HeldBookSlope(ControlWall* floor, Vec4* place, s32 yaw, f32 ground) {
    Vec4 at;
    Vec4 way;
    Angles angles;
    f32 height;
    s32 pitch;

    if (floor == NULL || (floor->mFlags & 2)) {
        return 0;
    }
    angles.x = 0;
    angles.y = yaw;
    angles.z = 0;
    TransformMake(place, &angles);
    at.y = 0.0f;
    at.x = 0.0f;
    at.z = 500.0f;
    TransformPoints(&at, &at, 1);
    fn_7F1070C0(&height, &at, floor);
    way.x = height - ground;
    way.z = 500.0f;
    pitch = -VecYaw(&way);
    if (pitch < -0x800) {
        pitch += 0x1000;
    }
    return pitch;
}

static void HeldBookUpdate(HeldBook* self) {
    Vec4 at;
    Angles angles;
    f32 heights[2];
    s32 act;

    if (SnakeActorPtr->mObject->mFlags & kHiddenA) {
        self->mBody.mObject->mFlags |= kHiddenA;
        self->mBody.mObject->mFlags &= ~kHiddenB;
    } else {
        self->mBody.mObject->mFlags &= ~kHiddenA;
        self->mBody.mObject->mFlags &= ~kHiddenB;
        self->mOwnBody.mObject->mFlags |= kHiddenA;
    }
    if (SnakeStatus(2, 0)) {
        self->mOwnBody.mObject->mFlags |= kHiddenA;
        self->mOwnBody.mObject->mFlags |= kHiddenB;
    }
    HeldBookPlace(self, &SnakeActorPtr->mObject->mParts[*self->mPart].mMatrix, &sInHand, &sTurnInHand);
    LightsAt(&self->mControl->mPosition, self->mBody.mObject->mLight, &self->mBody.mObject->mLights);
    LightsAt(&self->mControl->mPosition, self->mOwnBody.mObject->mLight, &self->mOwnBody.mObject->mLights);
    if (self->mWait > 0) {
        self->mWait--;
        self->mBody.mObject->mFlags |= kHiddenA | kHiddenB;
        self->mOwnBody.mObject->mFlags |= kHiddenA | kHiddenB;
        return;
    }
    act = self->mState->mAct;
    if (act == kReads) {
        self->mOpens = 1;
    } else {
        self->mTurns[0].y += 0xC0;
        if (self->mTurns[0].y > 0) {
            self->mOpens = 0;
            self->mTurns[0].y = 0;
        }
    }
    if (self->mOpens == 1) {
        self->mTurns[0].y -= 0x60;
        self->mTurns[1].y = 0;
        if (self->mTurns[0].y < kOpened) {
            self->mTurns[0].y = kOpened;
        }
    }
    if (act == kLays && AmmoCount(kBook) > 0 && gBooks < kBooks) {
        self->mOwnBody.mObject->mFlags &= ~kHiddenA;
        MatrixGetPlace(&self->mBody.mObject->mMatrix, &at);
        at.y += 250.0f;
        if (fn_7F106A30(self->mControl->mMap, &at, 15, 0) & 1) {
            fn_7F106FC0(heights);
            at.y = 10.0f + heights[0];
        }
        angles.y = self->mControl->mRotation.y;
        angles.x = HeldBookSlope(&self->mState->mFloor, &at, self->mControl->mRotation.y, at.y - 10.0f);
        angles.z = 0;
        MatrixSetPlace(&at, &self->mBody.mObject->mMatrix);
        self->mBody.mObject->mFlags |= kHiddenA | kHiddenB;
        self->mOwnBody.mObject->mFlags |= kHiddenA | kHiddenB;
        self->mTurns[0].y = 0;
        self->mTurns[1].y = 0;
        self->mOpens = 0;
        SoundPlayAt(0xB1, &self->mControl->mPosition, 1);
        NewBook(&self->mBody, &angles);
        self->mWait = kNextBook;
        AmmoUse(kBook, 1);
    }
}

static void HeldBookEnd(HeldBook* self) {
    if (SnakeActorPtr != NULL) {
        ObjectDetach(SnakeActorPtr->mObject, self->mBody.mObject);
    }
    fn_7F042AAC(&self->mBody);
    fn_7F042AAC(&self->mOwnBody);
    lbl_80580B58 = NULL;
    lbl_80580B54 = NULL;
}

static s32 HeldBookInit(HeldBook* self, Body** holder, s32* part) {
    Body* body = &self->mBody;

    fn_7F04272C(body, kBookModel, 0x22);
    if (body->mObject == NULL) {
        return -1;
    }
    lbl_80580B48 = kBookModel;
    fn_7F042B20(body, &self->mLighting);
    ObjectAttach(SnakeActorPtr->mObject, body->mObject);
    body->mTextureSet = (*holder)->mTextureSet;
    ObjectUseTextures(body->mObject, (*holder)->mTextureSet);
    body = &self->mOwnBody;
    fn_7F04272C(body, kBookModel, 0x22);
    if (body->mObject == NULL) {
        return -1;
    }
    fn_7F042B20(body, &self->mLighting);
    body->mTextureSet = (*holder)->mTextureSet;
    ObjectUseTextures(body->mObject, (*holder)->mTextureSet);
    lbl_80580B58 = &self->mBody;
    lbl_80580B54 = &self->mOwnBody;
    if (SnakeActorPtr->mObject->mFlags & kHiddenA) {
        fn_7F07AA5C(0x40000000, 0);
    }
    self->mOwnBody.mObject->mFlags |= kHiddenA | kHiddenB;
    HeldBookPlace(self, &SnakeActorPtr->mObject->mParts[*self->mPart].mMatrix, &sInHand, &sTurnInHand);
    switch (fn_7F022504()) {
    case 5:
    case 13:
    case 38:
    case 39:
        ObjectSetKind(self->mBody.mObject, 3);
        LightsAt(&self->mBody.mObject->mMatrix.mRow[3], &self->mLighting, &self->mBody.mObject->mLights);
        ObjectSetKind(self->mOwnBody.mObject, 3);
        LightsAt(&self->mOwnBody.mObject->mMatrix.mRow[3], &self->mLighting, &self->mOwnBody.mObject->mLights);
        break;
    }
    return 0;
}

void* NewHeldBook(Control* control, Body** holder, s32* part, HeldState* state) {
    HeldBook* self = ActorNew(5, 0x2000, sizeof(HeldBook), 0x18);

    if (self != NULL) {
        self->mControl = control;
        self->mHolder = holder;
        self->mPart = part;
        self->mState = state;
        ActorSetFuncs(self, (ActorFunc)HeldBookUpdate, (ActorFunc)HeldBookEnd);
        if (HeldBookInit(self, holder, part) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
