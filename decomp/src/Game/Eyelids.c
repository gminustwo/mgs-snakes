#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"

/* The eyes of guards and others: five models of the lids, from open to shut, of which one is shown. fn_7F3828F4, which makes them, is
   declared in Game/Effects.h. */

enum { kLids = 5 };

/* What the owner writes to *mState (from what the lids do then) */
enum {
    kEyesEnd = -1,
    kEyesBlink = 1,                 /* now and then */
    kEyesTired = 2,                 /* nearly shut, and flutter now and then (a guess) */
    kEyesHalf = 5,
    kEyesNarrow = 6,
    kEyesClose = 7                  /* once, and stay nearly shut */
};

/* Whose eyes */
enum {
    kLidsGenome, kLidsPlain, kLidsCold, kLidsColdA, kLidsIndoor, kLidsGas, kLidsGasBlue, kLidsHeavy, kLidsJohnny, kLidsWolfDog, kLidsWolfPup,
    kLidsIndoorGlass, kLidsHeavy2
};

typedef struct Eyelids {
    Actor mActor;                   /* 0x000 */
    Body* mBody;                    /* 0x030  whose they are */
    Body mLids[kLids];              /* 0x034 */
    s32 mNames[kLids];              /* 0x110 */
    s32 mShown;                     /* 0x124  which of them */
    s32* mState;                    /* 0x128 */
    s32 mTime;                      /* 0x12C  frames in this state, 16 bits */
    s32 mStateBefore;               /* 0x130 */
    s32 mKind;                      /* 0x134 */
} Eyelids;
CHECK_SIZEOF(Eyelids, 0x138);

/* No lids where the body isn't seen. */
static void EyelidsHideWithBody(Eyelids* self) {
    s32 shown = self->mShown;

    if (self->mBody->mObject->mFlags & 0x3000) {
        self->mLids[shown].mObject->mFlags |= 0x3000;
    } else {
        self->mLids[shown].mObject->mFlags &= ~0x3000;
    }
}

static void EyelidsShow(Eyelids* self) {
    s32 i;

    for (i = 0; i < kLids; i++) {
        if (i == self->mShown) {
            self->mLids[i].mObject->mFlags &= ~0x3000;
        } else {
            self->mLids[i].mObject->mFlags |= 0x3000;
        }
    }
}

/* Which of them is to be seen now. */
static s32 EyelidsChoose(Eyelids* self) {
    s32 lids;

    if (self->mStateBefore != *self->mState) {
        self->mTime = 0;
    }
    self->mStateBefore = *self->mState;
    lids = *self->mState;
    switch (*self->mState) {
    case kEyesBlink:
        lids = 0;
        if (self->mTime < 5) {
            lids = 1;
        } else if (self->mTime == 9) {
            if ((Random() & 3) == 0) {
                self->mTime = 0;
            }
        } else if (self->mTime > 120) {
            if ((u32)Random() % 90 == 0) {
                self->mTime = 0;
            }
        }
        break;
    case kEyesTired:
        lids = 2;
        if (self->mTime >= 180) {
            if (self->mTime < 184) {
                lids = 1;
            } else if (self->mTime == 188) {
                if ((Random() & 3) == 0) {
                    self->mTime = 180;
                }
            } else if (self->mTime > 300) {
                if ((u32)Random() % 60 == 0) {
                    self->mTime = 180;
                }
            }
        }
        break;
    case kEyesHalf:
        lids = 1;
        break;
    case kEyesNarrow:
        lids = 2;
        break;
    case kEyesClose:
        lids = 4;
        if (self->mTime < 4) {
            lids = 1;
        } else if (self->mTime < 10) {
            lids = 3;
        } else if (self->mTime < 13) {
            lids = 0;
        } else if (self->mTime < 15) {
            lids = 2;
        }
        break;
    }
    if (lids < 0 || lids >= kLids) {
        lids = 0;
    }
    return lids;
}

static Vec4 sBack = {0.0f, 0.0f, -2.5f, 0.0f};
static Vec4 sNowhere = {0.0f, 0.0f, 0.0f, 0.0f};

static void EyelidsUpdate(Eyelids* self) {
    s32 lids, i;

    if (*self->mState == kEyesEnd) {
        ActorEnd(self);
        return;
    }
    lids = EyelidsChoose(self);
    if (self->mShown != lids) {
        self->mShown = lids;
        EyelidsShow(self);
    }
    EyelidsHideWithBody(self);
    if (self->mKind == kLidsWolfDog || self->mKind == kLidsWolfPup) {
        TransformSet(&self->mBody->mObject->mParts[16].mMatrix);
        TransformMove(&sNowhere);
    } else if (self->mKind == kLidsHeavy || self->mKind == kLidsHeavy2) {
        TransformSet(&self->mBody->mObject->mParts[12].mMatrix);
        TransformMove(&sNowhere);
    } else {
        TransformSet(&self->mBody->mObject->mParts[12].mMatrix);
        TransformMove(&sBack);
    }
    for (i = 0; i < kLids; i++) {
        self->mLids[i].mTextureSet = self->mBody->mTextureSet;
        ObjectUseTextures(self->mLids[i].mObject, self->mBody->mTextureSet);
    }
    TransformToObject(self->mLids[self->mShown].mObject);
    self->mTime++;
    self->mTime &= 0xFFFF;
    if (!(self->mBody->mObject->mFlags & 0x3000)) {
        for (i = 0; i < kLids; i++) {       /* does nothing */
            if (!(self->mLids[i].mObject->mFlags & 0x3000)) {
                break;
            }
        }
    }
}

static void EyelidsEnd(Eyelids* self) {
    s32 i;

    for (i = 0; i < kLids; i++) {
        fn_7F042AAC(&self->mLids[i]);
    }
}

#define NAMES(a, b, c, d, e)           \
    self->mNames[0] = NameHash(a);     \
    self->mNames[1] = NameHash(b);     \
    self->mNames[2] = NameHash(c);     \
    self->mNames[3] = NameHash(d);     \
    self->mNames[4] = NameHash(e)

static s32 EyelidsInit(Eyelids* self, Body* body, s32* state, s32 kind) {
    s32 i;

    self->mBody = body;
    self->mState = state;
    self->mKind = kind;
    switch (kind) {
    case kLidsGenome:
        NAMES("gbs_eye0", "gbs_eye2", "gbs_eye1", "gbs_eye3", "gbs_eye4");
        break;
    case kLidsCold:
        NAMES("out_cold_blink_01", "out_cold_blink_02", "out_cold_blink_01", "out_cold_blink_02", "out_cold_blink_01");
        break;
    case kLidsColdA:
        NAMES("out_cold_blink_a01", "out_cold_blink_a02", "out_cold_blink_a01", "out_cold_blink_a02", "out_cold_blink_a01");
        break;
    case kLidsIndoor:
    case kLidsIndoorGlass:
        NAMES("in_door_blink_1", "in_door_blink_2", "in_door_blink_1", "in_door_blink_2", "in_door_blink_1");
        break;
    case kLidsGas:
        NAMES("in_gus_blink_1", "in_gus_blink_2", "in_gus_blink_1", "in_gus_blink_2", "in_gus_blink_1");
        break;
    case kLidsGasBlue:
        NAMES("in_gus_blue_blink_1", "in_gus_blue_blink_2", "in_gus_blue_blink_1", "in_gus_blue_blink_2", "in_gus_blue_blink_1");
        break;
    case kLidsPlain:
        NAMES("gps_eye0", "gps_eye2", "gps_eye1", "gps_eye3", "gps_eye4");
        break;
    case kLidsHeavy:
        NAMES("hev_grd_blink1", "hev_grd_blink2", "hev_grd_blink1", "hev_grd_blink2", "hev_grd_blink1");
        break;
    case kLidsJohnny:
        NAMES("joh_in_door_blink_1", "joh_in_door_blink_2", "joh_in_door_blink_1", "joh_in_door_blink_2", "joh_in_door_blink_1");
        break;
    case kLidsWolfDog:
        NAMES("wlf_def_blink_1", "wlf_def_blink_2", "wlf_def_blink_1", "wlf_def_blink_2", "wlf_def_blink_1");
        break;
    case kLidsWolfPup:
        NAMES("wlf_pup_blink_1", "wlf_pup_blink_2", "wlf_pup_blink_1", "wlf_pup_blink_2", "wlf_pup_blink_1");
        break;
    case kLidsHeavy2:
        NAMES("hev_grd_blink1", "hev_grd_blink2", "hev_grd_blink1", "hev_grd_blink2", "hev_grd_blink1");
        break;
    }
    self->mShown = 0;
    self->mTime = 0;
    self->mStateBefore = -1;
    for (i = 0; i < kLids; i++) {
        fn_7F04272C(&self->mLids[i], self->mNames[i], 0x112);
        if (self->mLids[i].mObject == NULL) {
            return -1;
        }
        if (kind == kLidsWolfDog || kind == kLidsWolfPup) {
            TransformSet(&self->mBody->mObject->mParts[16].mMatrix);
        } else {
            TransformSet(&self->mBody->mObject->mParts[12].mMatrix);
        }
        TransformToObject(self->mLids[i].mObject);
        ObjectSetLighting(self->mLids[i].mObject, self->mBody->mObject->mLight);
        self->mLids[i].mObject->mFlags |= 0x3000;
        if (kind == kLidsIndoorGlass) {
            ActorLink(self, fn_7F2D02B8(self->mLids[i].mObject, 0));
        }
    }
    self->mLids[0].mObject->mFlags &= ~0x3000;
    return 0;
}

void* fn_7F3828F4(Body* body, s32* state, s32 kind) {
    Eyelids* self = ActorNew(6, 0x4000, sizeof(Eyelids), 0x40);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)EyelidsUpdate, (ActorFunc)EyelidsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (EyelidsInit(self, body, state, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
