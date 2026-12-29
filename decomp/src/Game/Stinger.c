#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Pad.h"
#include "Engine/Resource.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Items.h"
#include "Game/Raven.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Stinger.h"
#include "Game/StingerSight.h"
#include "Game/WeaponUse.h"
#include "Sdk/MTX.h"

/* The Stinger in Snake's hands: two bodies, one that is seen while he looks through its sight and one for all other views, a small lamp on
 * it, and the sight as its child. */

#define PI 3.1415937f                       /* the game's */

enum { kStingerModel = 0xA178B0, kStinger = 7, kHand = 6 };

enum {                              /* Stinger.mState, and what its children are told */
    kStingerHeld = 4,
    kStingerAimed = 8
};

enum { kOrderShoot = 2 };

typedef struct Stinger {
    Actor mActor;                   /* 0x00 */
    Body mBody;                     /* 0x30 */
    Body mAimed;                    /* 0x5C  the one for his own view */
    Control* mControl;              /* 0x88 */
    Body** mOwner;                  /* 0x8C */
    s32* mPart;                     /* 0x90  not used */
    s32* mOrders;                   /* 0x94 */
    s32 x98_;                       /* 0x98 */
    s32 mView;                      /* 0x9C  the view that shows him */
    s32 mNotInView;                 /* 0xA0  its bit for objects that aren't drawn there */
    Camera* mEyes;                  /* 0xA4  that of the first person; not used */
    Prim* mLamp;                    /* 0xA8  one dot of light */
    f32 mLight;                     /* 0xAC  its alpha */
    s32 mWait;                      /* 0xB0  frames until it lights up again */
    f32 mPhase;                     /* 0xB4  of the length of these pauses */
    Vec4 mBack;                     /* 0xB8  how far it still is from where it is held while he aims */
    s8 mState;                      /* 0xC8 */
    u8 xc9_[0xB];
} Stinger;
CHECK_SIZEOF(Stinger, 0xD4);


/* It comes up to his eye. */
static void StingerRaise(Stinger* self) {
    Vec4 way;
    Vec4 step;

    if (self->mOwner == NULL) {
        return;
    }
    TransformSet(&(*self->mOwner)->mObject->mParts[kHand].mMatrix);
    TransformDirections(&self->mBack, &way, 1);
    gMissilesFly = way.x + way.y + way.z <= 1.0f ? gMissilesFly & ~0x200 : gMissilesFly | 0x200;
    PSVEC4Scale(&self->mBack, &step, 0.2f);
    PSVEC4Subtract(&self->mBack, &step, &self->mBack);
    PSVEC4Add(&(*self->mOwner)->mObject->mParts[kHand].mMatrix.mRow[3], &way, &self->mAimed.mObject->mMatrix.mRow[3]);
}

static void StingerUpdate(Stinger* self) {
    Matrix muzzle;
    Vec4 back;
    Vec4 way;
    Matrix* matrix;
    s32 view = self->mView;
    s32 mask = self->mNotInView;
    PrimSprite* sprite;

    MapSetCurrent(self->mControl->mMapBit);
    ObjectUseTextures(self->mBody.mObject, self->mControl->mMapBit);
    ObjectUseTextures(self->mAimed.mObject, self->mControl->mMapBit);
    if (SnakeActorPtr->mObject->mFlags & mask) {
        self->mBody.mObject->mFlags |= kObjectNotIn << view;
        SituationFlagsClear(0x10);
        self->mAimed.mObject->mFlags &= (u32)~(kObjectNotIn << view);
        self->mLamp->mFlags |= 0x3000;
    } else {
        self->mAimed.mObject->mFlags |= kObjectNotIn << view;
        SituationFlagsSet(0x10);
        self->mBody.mObject->mFlags &= (u32)~(kObjectNotIn << view);
    }
    {
        Vec4 up = {0.0f, 1000.0f, 0.0f, 0.0f};

        self->mAimed.mObject->mMatrix = (*self->mOwner)->mObject->mParts[kHand].mMatrix;
        TransformSet(&self->mAimed.mObject->mMatrix);
        TransformDirections(&up, &way, 1);
        PSVEC4Add(&self->mAimed.mObject->mMatrix.mRow[3], &way, &self->mAimed.mObject->mMatrix.mRow[3]);
    }
    if (gPads[0].mButtons & kPadR1) {
        if ((self->mState & 0xFF) == kStingerHeld) {
            NoiseMake(3, &self->mAimed.mObject->mMatrix.mRow[3], self->mControl->mMapBit);
            self->mLamp->mParent = &self->mAimed.mObject->mMatrix;
        }
        StingerRaise(self);
        self->mState = kStingerAimed;
        ActorSendToChildren(self, self->mState, 0);
        self->mLamp->mFlags &= ~0x3000;
    }
    if ((self->mState & 0xFF) == kStingerAimed && !(gPads[0].mButtons & kPadR1)) {
        self->mBack = lbl_7F493220;
        self->mBack.y = 1000.0f;
        self->mState = kStingerHeld;
        ActorSendToChildren(self, self->mState, 0);
        self->mLamp->mParent = &self->mBody.mObject->mMatrix;
        gMissilesFly &= ~0x200;
        self->mLamp->mFlags |= 0x3000;
    }
    if ((self->mState & 0xFF) == kStingerHeld) {
        matrix = &self->mAimed.mObject->mMatrix;
        back = lbl_7F493220;
        back.y = -1000.0f;
    } else {
        matrix = &self->mAimed.mObject->mMatrix;
        back = lbl_7F493220;
    }
    PSMTX44Copy(matrix, &muzzle);
    switch (*self->mOrders) {
    case kOrderShoot:
        if (!(gMissilesFly & 0x201)) {
            if (AmmoCount(kStinger) == 0) {
                SoundPlayAt(4, &self->mControl->mPosition, 1);
            } else {
                static Vec4 sStingerMuzzle = {17.5f, -641.0f, 112.7f, 0.0f};

                TransformSet(matrix);
                TransformMove(&sStingerMuzzle);
                if ((self->mState & 0xFF) == kStingerHeld) {
                    TransformMove(&back);
                }
                TransformGet2(&muzzle);
                NewStingerMissile(&muzzle, self->mControl, 3, self->mView);
            }
        }
        break;
    }
    PrimUseTexture(self->mLamp, gTextureSet);
    self->mLamp->mBuffer ^= 1;
    sprite = self->mLamp->mVertices[self->mLamp->mBuffer];
    self->mWait--;
    if (self->mWait < 0) {
        self->mPhase += 0.05f;
        if (self->mPhase >= 2.0f * PI) {
            self->mPhase -= 2.0f * PI;
        }
        self->mWait = 40.0f * sinf(self->mPhase);
        self->mLight = 255.0f;
    } else {
        self->mLight *= 0.9f;
    }
    sprite->a = self->mLight;
}

static void StingerEnd(Stinger* self) {
    ObjectDetach(SnakeActorPtr->mObject, self->mBody.mObject);
    fn_7F042AAC(&self->mBody);
    fn_7F042AAC(&self->mAimed);
    lbl_80580B58 = NULL;
    lbl_80580B54 = NULL;
    gMissilesFly &= ~0x200;
    if (self->mLamp != NULL) {
        PrimDelete(self->mLamp);
    }
}

static void StingerMakeLamp(Stinger* self, Prim* prim, void* texture, s32 count, s32 points) {
    PrimSprite* sprite;
    s32 buffer, i, k;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    prim->mPriority = 0;
    for (buffer = 0; buffer < 2; buffer++) {
        sprite = prim->mVertices[buffer];
        for (i = 0; i < count; i++) {
            for (k = 0; k < points; k++) {
                sprite->u0 = 0;
                sprite->v0 = 0;
                sprite->u1 = 0x1000;
                sprite->v1 = 0x1000;
                sprite->mWidth = 3;
                sprite->mHeight = 3;
                sprite->r = 0xFF;
                sprite->g = 0x10;
                sprite->b = 0x10;
                sprite->a = 0;
                sprite++;
            }
        }
    }
}

static s32 StingerInit(Stinger* self, Body** owner, s32* part) {
    void* texture;
    s32 i;
    Prim* lamp;
    Body* body = &self->mBody;
    Body* aimed;
    Vec4* points1;
    Vec4* points0;

    self->mWait = 0;
    self->mPhase = 0.0f;
    fn_7F04272C(body, kStingerModel, 0x12);
    if (body->mObject == NULL) {
        return -1;
    }
    fn_7F042B74(body, SnakeActorPtr, kHand);
    aimed = &self->mAimed;
    fn_7F04272C(aimed, kStingerModel, 0x12);
    if (aimed->mObject == NULL) {
        return -1;
    }
    self->mAimed.mObject->mParent = NULL;
    self->mBody.mObject->mMatrix = SnakeActorPtr->mObject->mMatrix;
    self->mEyes = lbl_80580AF8[lbl_80580AA4];
    body->mObject->mFlags |= kObjectNotIn << self->mView;
    aimed->mObject->mFlags |= kObjectNotIn << self->mView;
    aimed->mObject->mFlags |= 0x3000;
    ObjectAttach(SnakeActorPtr->mObject, self->mBody.mObject);
    lbl_80580B48 = kStingerModel;
    lbl_80580B58 = &self->mBody;
    lbl_80580B54 = &self->mAimed;
    self->mBack = lbl_7F493220;
    self->mBack.y = 1000.0f;
    self->mState = kStingerHeld;
    texture = TextureFind(0xBBA1ED);
    if (texture == NULL) {
        fn_7F275ECC("Non Tex light10_msk");
        return -1;
    }
    if ((lamp = self->mLamp = PrimNew(0xA0004, 1, 1, 0)) == NULL) {
        return -1;
    }
    StingerMakeLamp(self, lamp, texture, 1, 1);
    self->mLamp->mParent = &self->mBody.mObject->mMatrix;
    TransformSet(self->mLamp->mParent);
    points0 = self->mLamp->mPoints[0];
    points1 = self->mLamp->mPoints[1];
    for (i = 0; i < 1; i++) {
        points0->x = 144.0f;
        points0->y = -160.0f;
        points0->z = 201.0f;
        points1->x = 144.0f;
        points1->y = -160.0f;
        points1->z = 201.0f;
    }
    SituationFlagsSet(0x10);
    ActorLink(self, fn_7F250D68(-1));
    return 0;
}

void* NewStinger(Control* control, Body** owner, s32* part, s32* orders, s32 r7) {
    Stinger* self = ActorNew(5, 0x2000, sizeof(Stinger), 0x18);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)StingerUpdate, (ActorFunc)StingerEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (StingerInit(self, owner, part) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mControl = control;
        self->mOwner = owner;
        self->mPart = part;
        self->mOrders = orders;
        self->x98_ = r7;
        self->mView = lbl_80580AA4;
        self->mNotInView = kObjectNotIn << self->mView;
    }
    return self;
}
