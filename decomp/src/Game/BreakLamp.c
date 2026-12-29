#include "Engine/Light.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/BreakLamp.h"
#include "Game/GameTask.h"
#include "Game/Hanging.h"
#include "Game/Map.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/SparksAndSmoke.h"
#include "Game/Target.h"
#include "Sdk/MTX.h"

/* A lamp that can be shot: it has a glow (Game/BreakLampGlow.c), and once it is hit another model takes its place. It stands alone or
   goes with a part of something that has a Control. */

enum { kLampWhole = 0, kLampBroken = 1, kLampDone = 2 };        /* BreakLamp.mState */

/* Which lamps go with what: of each the Control's name, the lamp's own and the part. */
typedef struct LampOwners {
    u32* mControls;                 /* 0x0 */
    s32* mLamps;                    /* 0x4 */
    s32* mParts;                    /* 0x8 */
    s32 mCount;                     /* 0xC */
} LampOwners;

typedef struct LampModels {
    s32 mWhole;                     /* 0x0 */
    s32 mBroken;                    /* 0x4 */
    s32 x8_;                        /* 0x8 */
} LampModels;

typedef struct BreakLamp {
    Actor mActor;                   /* 0x000 */
    Body mWhole;                    /* 0x030  these two only when it stands alone */
    Body mBroken;                   /* 0x05C */
    Lighting mLighting;             /* 0x088 */
    Vec4 mPlace;                    /* 0x108  seen from the part, unless it stands alone */
    Angles mTurn;                   /* 0x118 */
    Target mTarget;                 /* 0x120 */
    TargetDamage mDamage;           /* 0x1E0 */
    Control* mControl;              /* 0x200  what it goes with, or NULL */
    s32 mName;                      /* 0x204 */
    s32 mHeld;                      /* 0x208  its model on the part: a number from fn_7F2F7418 */
    s32 mPart;                      /* 0x20C */
    s32 mIsAlone;                   /* 0x210  2: its owner is gone (LampMessage) */
    s32 mControlName;               /* 0x214 */
    s32 mState;                     /* 0x218  kLamp... */
    s32 mMap;                       /* 0x21C */
    s32 x220_;                      /* 0x220 */
    LampModels mModels;             /* 0x224 */
    u64 mTells;                     /* 0x230  not 0: its owner is told when it breaks */
    s32 mScript;                    /* 0x238  called when it breaks, 0: none */
    void (*mAct)(struct BreakLamp* self);       /* 0x23C */
} BreakLamp;
CHECK_SIZEOF(BreakLamp, 0x240);

/* A model on a part of a body; they return and take its number. */

static void LampTell(BreakLamp* self) {
    if (self->mState == kLampBroken) {
        self->mState = kLampDone;
        if (self->mTells != 0) {
            ActorSendToOwner(self, 2, self->mTells);
            ActorSendToOwner(self, 0x40, self->mName);
        }
        if (self->mScript != 0) {
            GameScriptCallInPlay(self->mScript, NULL);
        }
        if (self->mTells != 0) {
            ActorSendToOwner(self, 0x80, 0);
        }
    }
}

/* It ends when what it goes with isn't there any more. */
static s32 LampCheckOwner(BreakLamp* self, s32 name) {
    s32 i;

    for (i = 0; i < gControlCount; i++) {
        Control* control = gControls[i];

        if (control->mName == name) {
            return 1;
        }
    }
    fn_7F2F6B9C(self->mHeld);
    ActorEnd(self);
    return -1;
}

static s32 LampLeave(BreakLamp* self, s32 name) {
    if (self->mIsAlone == 0 && self->mControlName == name) {
        fn_7F2F6B9C(self->mHeld);
        return 0;
    }
    return -1;
}

static void LampRest(BreakLamp* self) {
}

static void LampHold(BreakLamp* self, s32 model, s32 r5);

static s32 LampMessage(void* data, s32 message, s32 value) {
    BreakLamp* self = data;

    switch (message) {
    case 8:                         /* the thing of that name goes */
        if (LampLeave(self, value) < 0) {
            return 0;
        }
        self->mAct = LampRest;
        ActorSendToChildren(self, kGlowEnds, 0);
        self->mState = kLampBroken;
        self->mIsAlone = 2;
        LampTell(self);
        ActorEnd(self);
        break;
    case 0x20:                      /* only the lamp of that name */
        if (self->mName != value) {
            break;
        }
    case 0x10:
        if (self->mState == kLampWhole) {
            self->mState = kLampBroken;
            self->mAct = LampRest;
            ActorSendToChildren(self, kGlowEnds, 0);
            if (self->mIsAlone == 0) {
                fn_7F2F6B9C(self->mHeld);
            } else {
                fn_7F042AAC(&self->mWhole);
            }
            if (self->mIsAlone == 0) {
                MapSetCurrent(self->mMap);
                LampHold(self, self->mModels.mBroken, 0);
            } else {
                TransformMake(&self->mPlace, &self->mTurn);
                fn_7F0427FC(&self->mBroken);
                LightsAt(&self->mPlace, &self->mLighting, NULL);
                self->mBroken.mObject->mFlags &= ~0x3000;
            }
        }
        break;
    case 0xFF01:
        ((Actor*)data)->mFlags |= kActorEndedByOwner;
        ActorEnd(data);
        return -1;
    }
    return 0;
}

static void LampHold(BreakLamp* self, s32 model, s32 r5) {
    if (self->mIsAlone == 0) {
        self->mHeld = fn_7F2F7418(model, &self->mTurn, self->mControl->mBody, self->mPart, &self->mPlace, 0);
        fn_7F2F7248(self->mHeld, r5);
        self->mMap = self->mControl->mMapBit;
    }
}

static void LampLetGo(BreakLamp* self) {
    if (self->mIsAlone == 0) {
        fn_7F2F6B9C(self->mHeld);
    }
}

static void LampHit(Target* attack, Target* target, BreakLamp* self) {
    Vec4 at;

    if (self->mState == kLampWhole && target->mHit & 1 && target->mKind & 0x800000004801CLL) {
        self->mState = kLampBroken;
        self->mAct = LampRest;
        NewSparksAndSmoke(&self->mPlace, &self->mTurn);
        ActorSendToChildren(self, kGlowBreaks, 0);
        if (self->mIsAlone == 0) {
            fn_7F2F6B9C(self->mHeld);
        } else {
            fn_7F042AAC(&self->mWhole);
        }
        if (self->mIsAlone == 0) {
            MapSetCurrent(self->mMap);
            LampHold(self, self->mModels.mBroken, 0);
            TransformMake(&self->mControl->mPosition, &self->mControl->mRotation);
            TransformDirections(&self->mPlace, &at, 1);
            PSVEC4Add(&at, &self->mControl->mPosition, &at);
        } else {
            MapSetCurrent(self->mMap);
            TransformMake(&self->mPlace, &self->mTurn);
            fn_7F0427FC(&self->mBroken);
            LightsAt(&self->mPlace, &self->mLighting, NULL);
            self->mBroken.mObject->mFlags &= ~0x3000;
            at = self->mPlace;
        }
        SoundPlayAt(0x49, &at, 1);
    }
}

static void LampInitTarget(BreakLamp* self) {
    Target* target = &self->mTarget;
    Matrix matrix;
    Vec4 size;
    Vec4 offset;

    size.x = 124.0f;
    size.y = 190.0f;
    size.z = 100.0f;
    size.w = 1.0f;
    offset.x = 0.0f;
    offset.y = 190.0f;
    offset.z = 0.0f;
    if (self->mIsAlone == 0) {
        TransformSet(&self->mControl->mBody->mObject->mParts[self->mPart].mMatrix);
        TransformMove(&self->mPlace);
        TransformTurn(&self->mTurn);
        TransformGet2(&matrix);
    } else {
        TransformMake(&self->mPlace, &self->mTurn);
        TransformGet2(&matrix);
    }
    TargetInit(target, 0x2004011, self->mMap, 2, &size, &offset);
    TargetSetMatrix(target, &matrix, gCurrentMap);
    TargetSetDamage(target, &self->mDamage, 0, 1, 0, 0, &lbl_7F493220);
    TargetAdd(target);
    TargetSetFunc(target, (TargetFunc)LampHit, self);
}

static s32 LampShine(BreakLamp* self) {
    Matrix matrix;

    if (self->mIsAlone == 0) {
        TransformSet(&self->mControl->mBody->mObject->mParts[self->mPart].mMatrix);
        TransformMove(&self->mPlace);
        TransformTurn(&self->mTurn);
        TransformGet2(&matrix);
        TargetSetMatrix(&self->mTarget, &matrix, gCurrentMap);
    } else {
        LightsAt(&self->mPlace, &self->mLighting, NULL);
    }
    return 0;
}

static void LampFindOwner(BreakLamp* self, LampOwners* owners) {
    Control* control;
    s32 i, k;

    for (i = 0; i < owners->mCount; i++) {
        for (k = 0; k < gControlCount; k++) {
            control = gControls[k];
            if (control->mName == owners->mControls[i] && self->mName == owners->mLamps[i]) {
                self->mControl = control;
                self->mControlName = control->mName;
                self->mPart = owners->mParts[i];
                self->mIsAlone = 0;
                LampHold(self, self->mModels.mWhole, 1);
                return;
            }
        }
    }
    self->mIsAlone = 1;
}

static s32 LampInit(BreakLamp* self, Vec4* place, Angles* turn, LampModels* models, LampOwners* owners, s32 name, s32 map) {
    self->mPlace = *place;
    self->mTurn = *turn;
    self->mName = name;
    self->mState = kLampWhole;
    self->mControl = NULL;
    self->mIsAlone = 1;
    self->mModels.mWhole = models->mWhole;
    self->mModels.mBroken = models->mBroken;
    self->mModels.x8_ = models->x8_;
    self->x220_ = 0;
    LampFindOwner(self, owners);
    if (self->mIsAlone == 0) {
        MapSetCurrent(self->mMap);
        ActorLink(self, NewBreakLampGlow(self->mControl, place, &self->mTurn, self->mIsAlone, self->mPart, map));
        LampInitTarget(self);
        self->mAct = (void (*)(BreakLamp*))LampShine;
        return 0;
    }
    fn_7F04272C(&self->mWhole, models->mWhole, 0x112);
    fn_7F042B20(&self->mWhole, &self->mLighting);
    self->mWhole.mObject->mFlags &= ~0x3000;
    fn_7F04272C(&self->mBroken, models->mBroken, 0x12);
    fn_7F042B20(&self->mBroken, &self->mLighting);
    self->mBroken.mObject->mFlags |= 0x3000;
    TransformMake(&self->mPlace, &self->mTurn);
    if (!MapIsNormal(map)) {
        map = MapsAt(map, &self->mPlace);
    }
    MapSetCurrent(map);
    fn_7F0427FC(&self->mWhole);
    LightsAt(&self->mPlace, &self->mLighting, NULL);
    self->mMap = map;
    self->mAct = (void (*)(BreakLamp*))LampShine;
    ActorLink(self, NewBreakLampGlow(self->mControl, place, &self->mTurn, self->mIsAlone, 0, map));
    LampInitTarget(self);
    return 0;
}

static s32 LampBegin(BreakLamp* self, Vec4* place, Angles* turn, LampModels* models, LampOwners* owners, s32 name, s32 map) {
    ActorSetMessage(self, LampMessage);
    return LampInit(self, place, turn, models, owners, name, map) < 0 ? -1 : 0;
}

static void LampUpdate(BreakLamp* self) {
    MapSetCurrent(self->mMap);
    if (self->mIsAlone == 0) {
        fn_7F023170(self->mControl);
    }
    if (self->mIsAlone == 0 && LampCheckOwner(self, self->mControlName) < 0) {
        return;
    }
    self->mAct(self);
    LampTell(self);
}

static void LampEnd(BreakLamp* self) {
    if (self->mState == kLampWhole && self->mIsAlone == 1) {
        fn_7F042AAC(&self->mWhole);
    }
    if (self->mIsAlone == 1) {
        fn_7F042AAC(&self->mBroken);
    }
    TargetForget(&self->mTarget);
    TargetEnd(&self->mTarget);
    LampLetGo(self);
}

static void* LampNew(Vec4* place, Angles* turn, LampModels* models, LampOwners* owners, s32 name, s32 map, s32 script, u64 tells) {
    BreakLamp* self = ActorNew(6, 0x2000, sizeof(BreakLamp), 0x40);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LampUpdate, (ActorFunc)LampEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mTells = tells;
        self->mScript = script;
        if (LampBegin(self, place, turn, models, owners, name, map) != 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* NewBreakLamp(s32 name, s32 map) {
    Vec4 place;
    LampModels models;
    LampOwners owners;
    Angles turn;
    s32 i;
    s32 script;

    owners.mControls = NULL;
    owners.mLamps = NULL;
    owners.mParts = NULL;
    owners.mCount = 0;
    if (ScriptFind('p') != NULL) {
        place.x = ScriptNextNumber();
        place.y = ScriptNextNumber();
        place.z = ScriptNextNumber();
        turn.x = ScriptNextNumber();
        turn.y = ScriptNextNumber();
        turn.z = ScriptNextNumber();
    } else {
        return NULL;
    }
    script = ScriptNumber('e', 0);
    ScriptFind('m');
    i = 0;
    while (ScriptMore() != NULL && i < 3) {
        ((s32*)&models)[i] = ScriptNextNumber();
        i++;
    }
    return LampNew(&place, &turn, &models, &owners, name, map, script, 0);
}
