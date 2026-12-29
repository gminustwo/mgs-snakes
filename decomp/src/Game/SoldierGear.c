#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/Transform.h"
#include "Game/CarriedGun.h"
#include "Game/Effects.h"
#include "Game/Gear.h"
#include "Game/GunSling.h"
#include "Game/HungModel.h"
#include "Game/Strap.h"

/* Everything that a soldier has on him, for a figure that is no guard of Game/Watcher.h: what is left of one (Game/WatcherRemains.c), or one in a
   scene of the script. Messages to its name fire the guns and move them. */

enum {                              /* what he has; the names are guesses where nothing is said */
    kGearPouch1 = 1,
    kGearPouch2 = 2,
    kGearPouch3 = 8,
    kGearPouch4 = 0x10,
    kGearRadio = 0x20,
    kGearGoggles = 0x40,            /* in one place, */
    kGearGunInHand = 0x80,
    kGearGunOnBack = 0x100,
    kGearOtherGoggles = 0x200,      /* or the other */
    kGearLamp = 0x400,              /* on the gun */
    kGearSecondLamp = 0x800,
    kGearSecondGun = 0x1000,        /* in the other hand */
    kGearLongStraps = 0x2000,       /* other pouches, and another sling for the gun 0x190AB */
    kGearOtherGun = 0x4000,         /* this or the last one: his usual gun is 0x190AB */
    kGearPlainPouch = 0x8000,       /* only kGearPouch3 counts */
    kGearTwoPouches = 0x10000,      /* only the next one counts */
    kGearTwoPouchesShown = 0x20000
};

enum {                              /* models of guns */
    kGunUsual = 1,                  /* no model: his usual one */
    kGun_1E = 0x1E,
    kGun_190AB = 0x190AB,
    kGun_191D3 = 0x191D3,
    kGun_1A6995 = 0x1A6995,
    kGun_EB0B98 = 0xEB0B98
};

enum { kPartHand = 6, kPartOtherHand = 10 };

typedef struct SoldierGear {
    Actor mActor;                   /* 0x00 */
    Body* mBody;                    /* 0x30  the figure */
    Body mGun;                      /* 0x34 */
    s32 mPieces;                    /* 0x60  kGear... */
    s32 mName;                      /* 0x64  for messages */
    s32 mGunModel;                  /* 0x68 */
    s32 mSecondModel;               /* 0x6C */
    s32 mRadioState;                /* 0x70  what the actors below look at */
    s32 mGogglesState;              /* 0x74 */
    s32 mGunFlags;                  /* 0x78  kGunShown ... (Game/CarriedGun.h) */
    s32 mLampIsOn;                  /* 0x7C */
    s32 mSecondLampIsOn;            /* 0x80 */
    s32 mMagazineState;             /* 0x84  a guess, as mMagazine */
    void* mPouches;                 /* 0x88  the actors, or NULL */
    void* mRadio;                   /* 0x8C */
    void* mGoggles;                 /* 0x90 */
    void* mCarriedGun;              /* 0x94 */
    void* mSling;                   /* 0x98 */
    void* mSecondGun;               /* 0x9C */
    void* xa0_;                     /* 0xA0  never set here */
    void* mLamp;                    /* 0xA4 */
    void* mSecondLamp;              /* 0xA8 */
    void* mMagazine;                /* 0xAC */
    WeaponAction mAction;           /* 0xB0 */
} SoldierGear;
CHECK_SIZEOF(SoldierGear, 0xD8);

static Vec4 sPlace1 = {-185.0f, 27.5f, 61.5f, 0.0f};
static Vec4 sPlace2 = {-67.5f, -2.5f, 152.5f, 0.0f};
static Vec4 sPlace3 = {120.0f, 22.5f, -60.0f, 0.0f};
static Vec4 sPlace3Long = {140.0f, 37.0f, -49.0f, 0.0f};
static Vec4 sEnd1 = {-65.0f, -10.0f, 42.5f, 0.0f};
static Vec4 sEnd2 = {32.5f, -140.0f, 112.5f, 0.0f};
static Vec4 sEnd3 = {20.0f, -92.5f, -117.5f, 0.0f};
static Vec4 sMorePlace1 = {0.0f, -40.0f, -140.0f, 0.0f};
static Vec4 sMorePlace2 = {150.0f, 40.0f, 37.0f, 0.0f};
static Vec4 sMorePlace3 = {164.0f, 40.0f, 6.0f, 0.0f};
static Vec4 sMorePlace4 = {0.0f, 0.0f, 0.0f, 0.0f};
static const Angles kLongAngles = {-68, 0, 0, 0};

static GearFixed sPouches[6] = {
    {0x291040, 0, NULL, 0, &sPlace1, 13, &sEnd1},
    {0x2A96F2, 0, NULL, 0, &sPlace2, 13, &sEnd2},
    {0x615B12, 0, NULL, 0, &sPlace3, 17, &sEnd3},
    {0x291040, 0, NULL, 0, &sPlace1, 13, &sEnd1},                   /* with kGearLongStraps */
    {0x534EAA, 0, &kLongAngles, 0, &sPlace2, 13, &sEnd2},
    {0x615B12, 0, NULL, 0, &sPlace3Long, 17, &sEnd3}
};
static GearMore sMorePouches[4] = {
    {0x5B0984, NULL, 2, &sMorePlace1, 2},
    {0x916EFE, NULL, 0, &sMorePlace2, 1},
    {0x2ECFD5, NULL, 0, &sMorePlace3, 1},
    {0xE35F15, NULL, 0, &sMorePlace4, 1}
};

static Vec4 sMuzzle = {20.0f, -712.0f, 90.0f, 0.0f};

/* how: 1: the gun in the other hand, 2: another kind of bullet, 4: not straight, 8 and 0x10: kinds of the flash */
static void SoldierGearFire(SoldierGear* self, s32 how) {
    Matrix* hand;
    Matrix muzzle;
    Vec4 place;
    Angles turn;
    s32 model;
    s32 flash;
    s32 kind;

    if (how & 1) {
        model = self->mSecondModel;
        hand = &self->mBody->mObject->mParts[kPartOtherHand].mMatrix;
    } else {
        model = self->mGunModel;
        hand = &self->mBody->mObject->mParts[kPartHand].mMatrix;
    }
    TransformSet(hand);
    TransformPoints(&sMuzzle, &place, 1);
    fn_7F173EC4(&place, &muzzle);
    kind = 0;
    kind |= how & 2 ? 0 : 2;
    flash = 0;
    if (how & 8) {
        flash = 1;
    } else if (how & 0x10) {
        flash = 2;
    }
    if (how & 4) {
        TransformSet(&muzzle);
        turn.x = fn_7F173B8C(64);
        turn.y = fn_7F173B8C(64);
        turn.z = 0;
        TransformTurn(&turn);
        TransformGet2(&muzzle);
    }
    fn_7F27727C(&muzzle, kind, 1, 25, 0, 20000, 1000, 0x3F);
    switch (model) {
    case kGun_191D3:
        fn_7F26ED88(hand, self->mBody, NULL);
        fn_7F2615E8(hand, 0, flash);
        break;
    case kGun_1E:
    case kGun_EB0B98:
        fn_7F26ED88(hand, self->mBody, NULL);
        fn_7F2615E8(hand, 1, flash);
        break;
    }
}

static void SoldierGearReadMessages(SoldierGear* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 0:
            SoldierGearFire(self, message->mWords[1]);
            break;
        case 1:
            self->mMagazineState = message->mWords[1];
            break;
        case 2:
            self->mGunFlags |= kGunToBack;
            break;
        case 3:
            self->mGunFlags &= ~kGunToBack;
            break;
        }
        message--;
    }
}

static void SoldierGearUpdate(SoldierGear* self) {
    SoldierGearReadMessages(self);
    if (self->mGunModel == kGun_190AB) {
        WeaponActionUpdate(&self->mAction);
    }
}

static void SoldierGearEnd(SoldierGear* self) {
    if (ActorIsEndedByOthers(self)) {
        return;
    }
    if (self->mPouches != NULL) {
        ActorEnd(self->mPouches);
    }
    if (self->mRadio != NULL) {
        ActorEnd(self->mRadio);
    }
    if (self->mGoggles != NULL) {
        ActorEnd(self->mGoggles);
    }
    if (self->mCarriedGun != NULL) {
        ActorEnd(self->mCarriedGun);
    }
    if (self->mSling != NULL) {
        ActorEnd(self->mSling);
    }
    if (self->mSecondGun != NULL) {
        ActorEnd(self->mSecondGun);
    }
    if (self->xa0_ != NULL) {
        ActorEnd(self->xa0_);
    }
    if (self->mLamp != NULL) {
        ActorEnd(self->mLamp);
    }
    if (self->mSecondLamp != NULL) {
        ActorEnd(self->mSecondLamp);
    }
    if (self->mMagazine != NULL) {
        ActorEnd(self->mMagazine);
    }
}

/* The slings, as in Game/WatcherGear.c: where they are sewn on, and where they hang on the gun. */
static void SoldierSling(SoldierGear* self, void* owner, Body* body, Body* gun) {
    Vec4 upper[8];
    Vec4 lower[4];

    upper[0].x = -89.28f;
    upper[0].y = 308.22f;
    upper[0].z = 11.59f;
    upper[1].x = -112.58f;
    upper[1].y = 282.1f;
    upper[1].z = 11.59f;
    upper[2].x = 205.86f;
    upper[2].y = 44.79f;
    upper[2].z = 59.88f;
    upper[3].x = 182.56f;
    upper[3].y = 18.67f;
    upper[3].z = 59.88f;
    upper[4].x = -89.0f;
    upper[4].y = 308.0f;
    upper[4].z = -47.0f;
    upper[5].x = -112.0f;
    upper[5].y = 282.0f;
    upper[5].z = -47.0f;
    upper[6].x = 205.0f;
    upper[6].y = 44.0f;
    upper[6].z = 0.0f;
    upper[7].x = 182.0f;
    upper[7].y = 18.0f;
    upper[7].z = 0.0f;
    lower[0].x = 39.5f;
    lower[0].y = -55.5f;
    lower[0].z = 72.6f;
    lower[1].x = 39.5f;
    lower[1].y = -55.5f;
    lower[1].z = 37.6f;
    lower[2].x = 20.8f;
    lower[2].y = -452.0f;
    lower[2].z = 121.4f;
    lower[3].x = 51.0f;
    lower[3].y = -452.0f;
    lower[3].z = 103.9f;
    ActorLink(owner, self->mSling = NewGunSling(body, gun, upper, lower, body->mObject->mLight, 0xD1DFAC));
}

static void SoldierSlingLong(SoldierGear* self, void* owner, Body* body, Body* gun) {
    Vec4 upper[8];
    Vec4 lower[4];

    upper[0].x = -89.28f;
    upper[0].y = 308.22f;
    upper[0].z = 11.59f;
    upper[1].x = -112.58f;
    upper[1].y = 282.1f;
    upper[1].z = 11.59f;
    upper[2].x = 205.86f;
    upper[2].y = 44.79f;
    upper[2].z = 59.88f;
    upper[3].x = 182.56f;
    upper[3].y = 18.67f;
    upper[3].z = 59.88f;
    upper[4].x = -89.0f;
    upper[4].y = 308.0f;
    upper[4].z = -47.0f;
    upper[5].x = -112.0f;
    upper[5].y = 282.0f;
    upper[5].z = -47.0f;
    upper[6].x = 205.0f;
    upper[6].y = 44.0f;
    upper[6].z = 0.0f;
    upper[7].x = 182.0f;
    upper[7].y = 18.0f;
    upper[7].z = 0.0f;
    lower[0].x = 39.5f;
    lower[0].y = -55.5f;
    lower[0].z = 72.6f;
    lower[1].x = 39.5f;
    lower[1].y = -55.5f;
    lower[1].z = 37.6f;
    lower[2].x = 41.5f;
    lower[2].y = -492.0f;
    lower[2].z = 95.4f;
    lower[3].x = 41.5f;
    lower[3].y = -492.0f;
    lower[3].z = 57.9f;
    ActorLink(owner, self->mSling = NewGunSling(body, gun, upper, lower, body->mObject->mLight, 0xD24FAC));
}

static void SoldierSling190AB(SoldierGear* self, void* owner, Body* body, Body* gun) {
    Vec4 upper[8];
    Vec4 lower[4];

    upper[0].x = -86.0f;
    upper[0].y = 312.0f;
    upper[0].z = 59.0f;
    upper[1].x = -115.0f;
    upper[1].y = 293.0f;
    upper[1].z = 59.0f;
    upper[2].x = 211.0f;
    upper[2].y = 27.0f;
    upper[2].z = 49.0f;
    upper[3].x = 188.0f;
    upper[3].y = 0.0f;
    upper[3].z = 49.0f;
    upper[4].x = -97.0f;
    upper[4].y = 327.0f;
    upper[4].z = -15.0f;
    upper[5].x = -127.0f;
    upper[5].y = 309.0f;
    upper[5].z = -15.0f;
    upper[6].x = 219.0f;
    upper[6].y = 27.0f;
    upper[6].z = -10.0f;
    upper[7].x = 194.0f;
    upper[7].y = 0.0f;
    upper[7].z = -10.0f;
    lower[0].x = 39.5f;
    lower[0].y = -55.5f;
    lower[0].z = 72.6f;
    lower[1].x = 39.5f;
    lower[1].y = -55.5f;
    lower[1].z = 37.6f;
    lower[2].x = 41.5f;
    lower[2].y = -492.0f;
    lower[2].z = 95.4f;
    lower[3].x = 41.5f;
    lower[3].y = -492.0f;
    lower[3].z = 57.9f;
    ActorLink(owner, self->mSling = NewGunSling(body, gun, upper, lower, body->mObject->mLight, 0xD24B2C));
}

static void SoldierStrap(SoldierGear* self, void* owner, Body* body, Body* gun) {
    ActorLink(owner, self->mSling = NewStrap(body, gun, body->mObject->mLight));
}

static s32 SoldierGearInit(SoldierGear* self, s32 name, void* owner, Body* body, s32 pieces, s32 gun, s32 secondGun) {
    GearFixed fixed[6];
    GearMore more[2];
    s32 fixedCount, moreCount;
    s32 isLong;

    if (owner == NULL) {
        owner = self;
    }
    self->mName = name;
    self->mBody = body;
    self->mPieces = pieces;
    self->mGunModel = gun;
    self->mSecondModel = secondGun;
    self->mPouches = NULL;
    self->mRadio = NULL;
    self->mGoggles = NULL;
    self->mCarriedGun = NULL;
    self->mSling = NULL;
    self->mSecondGun = NULL;
    self->xa0_ = NULL;
    self->mLamp = NULL;
    self->mSecondLamp = NULL;
    self->mMagazine = NULL;
    fixedCount = moreCount = 0;
    isLong = pieces & kGearLongStraps;
    if (isLong) {
        if (pieces & kGearPouch1) {
            fixed[fixedCount++] = sPouches[3];
        }
        if (pieces & kGearPouch2) {
            fixed[fixedCount++] = sPouches[4];
        }
        if (pieces & kGearPouch3) {
            fixed[fixedCount++] = sPouches[5];
        }
    } else if (pieces & kGearPlainPouch) {
        if (pieces & kGearPouch3) {
            more[moreCount++] = sMorePouches[1];
        }
    } else if (pieces & kGearTwoPouches) {
        if (pieces & kGearTwoPouchesShown) {
            more[moreCount++] = sMorePouches[2];
        }
        if (pieces & kGearTwoPouchesShown) {
            more[moreCount++] = sMorePouches[3];
        }
    } else {
        if (pieces & kGearPouch1) {
            fixed[fixedCount++] = sPouches[0];
        }
        if (pieces & kGearPouch2) {
            fixed[fixedCount++] = sPouches[1];
        }
        if (pieces & kGearPouch3) {
            fixed[fixedCount++] = sPouches[2];
        }
        if (pieces & kGearPouch4) {
            more[moreCount++] = sMorePouches[0];
        }
    }
    if (moreCount + fixedCount > 0) {
        ActorLink(owner, self->mPouches = fn_7F2F8060(body, 0, 0, fixed, fixedCount, more, moreCount));
    }
    if (pieces & kGearRadio) {
        ActorLink(owner, self->mRadio = fn_7F176630(body, 0x1D484, &self->mRadioState, 0));
        self->mRadioState = 1;
    }
    if (pieces & kGearGoggles) {
        ActorLink(owner, self->mGoggles = NewHolster(body, 0x2C367E, 0x2C367D, &self->mGogglesState));
        self->mGogglesState = 1;
        self->mGogglesState = 2;
    } else if (pieces & kGearOtherGoggles) {
        ActorLink(owner, self->mGoggles = NewHolster(body, 0x2C367E, 0x2C367D, &self->mGogglesState));
        self->mGogglesState = 1;
        self->mGogglesState = 1;
    }
    if (pieces & (kGearGunInHand | kGearGunOnBack)) {
        if (gun == kGunUsual) {
            self->mGunModel = gun = pieces & (kGearLongStraps | kGearOtherGun) ? kGun_190AB : kGun_EB0B98;
        }
        if (gun == kGun_190AB || gun == kGun_191D3 || gun == kGun_EB0B98 || gun == kGun_1E) {
            s32 isOnBack = pieces & kGearGunOnBack;

            if (isOnBack) {
                self->mGunFlags |= kGunToBack;
            } else {
                self->mGunFlags |= kGunOtherHand;
            }
            self->mGunFlags |= kGunPlain;
            ActorLink(owner, self->mCarriedGun = NewCarriedGun(body, &self->mGun, gun, &self->mGunFlags, &self->mAction, 0));
            self->mGunFlags = kGunShown;
            if (isOnBack) {
                self->mGunFlags |= kGunToBack;
            }
            if (gun == kGun_1E) {
                SoldierStrap(self, owner, body, &self->mGun);
                self->mMagazineState = 1;
                ActorLink(owner, self->mMagazine = fn_7F275D10(&self->mMagazineState, body, &self->mGun, 0));
            } else if (gun == kGun_190AB) {
                if (isLong) {
                    SoldierSlingLong(self, owner, body, &self->mGun);
                } else {
                    SoldierSling190AB(self, owner, body, &self->mGun);
                }
                self->mMagazineState = 1;
                ActorLink(owner, self->mMagazine = fn_7F275D10(&self->mMagazineState, body, &self->mGun, 6));
            } else {
                SoldierSling(self, owner, body, &self->mGun);
                self->mMagazineState = 1;
                ActorLink(owner, self->mMagazine = fn_7F275D10(&self->mMagazineState, body, &self->mGun, 0));
            }
        } else {
            ActorLink(owner, self->mCarriedGun = NewHungModel(body, kPartHand, NULL, NULL, gun));
        }
        if (pieces & kGearLamp) {
            s32 kind = 0;

            self->mLampIsOn = 1;
            switch (gun) {
            case kGun_191D3:
                kind = 1;
                break;
            case kGun_1E:
            case kGun_EB0B98:
                kind = 0;
                break;
            case kGun_1A6995:
                kind = 4;
                break;
            }
            ActorLink(owner, self->mLamp = fn_7F207F3C(&body->mObject->mParts[kPartHand].mMatrix, &self->mLampIsOn, kind, &gCurrentMap));
        }
    }
    if (pieces & kGearSecondGun) {
        if (secondGun == 0) {
            secondGun = kGun_EB0B98;
        }
        ActorLink(owner, self->mSecondGun = NewHungModel(body, kPartOtherHand, NULL, NULL, secondGun));
        if (pieces & kGearSecondLamp) {
            s32 kind = 0;

            self->mSecondLampIsOn = 1;
            switch (secondGun) {
            case kGun_191D3:
                kind = 1;
                break;
            case kGun_EB0B98:
                kind = 0;
                break;
            case kGun_1A6995:
                kind = 4;
                break;
            }
            ActorLink(owner, self->mSecondLamp = fn_7F207F3C(&body->mObject->mParts[kPartOtherHand].mMatrix, &self->mSecondLampIsOn, kind,
                                                             &gCurrentMap));
        }
    }
    return 0;
}

/* pieces: kGear...; gun, secondGun: models, 1: the usual gun, a second gun 0: 0xEB0B98. owner NULL: the pieces belong to this actor. */
void* fn_7F175E30(s32 name, void* owner, Body* body, s32 pieces, s32 gun, s32 secondGun) {
    SoldierGear* self = ActorNew(6, 0x2000, sizeof(SoldierGear), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SoldierGearUpdate, (ActorFunc)SoldierGearEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SoldierGearInit(self, name, owner, body, pieces, gun, secondGun) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
