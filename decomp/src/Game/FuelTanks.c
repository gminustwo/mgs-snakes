#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Script.h"
#include "Game/AimTarget.h"
#include "Game/BlastDrum.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/HitEffects.h"
#include "Game/Map.h"
#include "Game/MapLoad.h"
#include "Game/PadVibration.h"
#include "Game/RoadFire.h"
#include "Game/Target.h"
#include "Sdk/MTX.h"
#include "Sound/Voice.h"

/* Something that stands in the way and blows up in a row of explosions when it was hit enough (two fuel tanks, a guess from the fire
 * they leave). What it stands on changes to a broken model, pieces lie around, and the way through, map 1, opens. */

enum { kTanks = 2, kPieces = 4 };

typedef struct FuelTanks {
    struct Actor* mNext;            /* 0x000  an Actor's first fields */
    u8 mActor[0x1C];
    PlaceControl mTanks;            /* 0x020 */
    PlaceControl mBase;             /* 0x1B0 */
    PlaceControl mPieces[kPieces];  /* 0x340 */
    Body mTanksBody;                /* 0x980  not there if they are gone already */
    Body mBaseBody;                 /* 0x9AC */
    Body mPieceBodies[kPieces];     /* 0x9D8 */
    Lighting mTanksLight;           /* 0xA88 */
    Lighting mBaseLight;            /* 0xB08 */
    Lighting mPieceLights[kPieces]; /* 0xB88 */
    u8 xd88_[8];
    Target mTargets[kTanks];        /* 0xD90 */
    TargetDamage mDamage;           /* 0xF10  of both */
    AimTarget mAims[kTanks];        /* 0xF30 */
    Vec4 mSize;                     /* 0xF70  of a target */
    s32 mTanksModel;                /* 0xF80 */
    s32 mBaseModel;                 /* 0xF84 */
    s32 mBrokenBaseModel;           /* 0xF88 */
    s32 mPieceModel;                /* 0xF8C */
    s32 mIsGone;                    /* 0xF90  from the beginning */
    s32 mScript;                    /* 0xF94  runs when they blow up */
    s32 mTime;                      /* 0xF98  frames of the explosions that are left */
    s32 mCanSpeak;                  /* 0xF9C  mVoice is loaded, */
    s32 mSpeaks;                    /* 0xFA0  and was started */
    s32 mIsHit;                     /* 0xFA4  they blow up as soon as the voice can begin */
    s32 mHitKind;                   /* 0xFA8  see HitEffect */
    u32 mVoice;                     /* 0xFAC */
} FuelTanks;
CHECK_OFFSETOF(FuelTanks, mTargets, 0xD90);
CHECK_OFFSETOF(FuelTanks, mSize, 0xF70);
CHECK_SIZEOF(FuelTanks, 0xFB0);

#define PI 3.1415927f
#define PLACE(v, x_, y_, z_) ((v).x = (x_), (v).y = (y_), (v).z = (z_))

static Vec4 sFire1 = {-1875.0f, 600.0f, -3350.0f, 1.0f};
static Vec4 sFire2 = {-3000.0f, 600.0f, -3800.0f, 1.0f};
static s32 sPieceHeight = 30;
static s32 sHasPieces;              /* never set: no pieces are shown */

static void TanksAim(FuelTanks* self) {
    s32 i;

    for (i = 0; i < kTanks; i++) {
        AimTargetSet(&self->mAims[i], &self->mTanksBody.mObject->mMatrix, &self->mTanksBody, &self->mTanks.mControl.mMap,
                     &self->mTanks.mControl, 2);
        AimTargetSetTarget(&self->mAims[i], &self->mTargets[i]);
        AimTargetAdd(&self->mAims[i]);
    }
}

static void TanksBlowUp(FuelTanks* self) {
    s32 i;

    fn_7F205744(&sFire1, 3);
    fn_7F205744(&sFire2, 3);
    if (self->mScript != 0) {
        ScriptCall(self->mScript, NULL);
    }
    self->mTime = 60;
    for (i = 0; i < kTanks; i++) {
        AimTargetRemove(&self->mAims[i]);
    }
}

static void TanksHit(Target* attack, Target* target, void* data) {
    FuelTanks* self = data;
    Matrix matrix;
    Vec4 direction;
    Vec4 way;

    if ((target->mHit & 1) != 0 && (attack->mFlags & 1) != 0) {
        if ((attack->mKind & 0x000800000004801CULL) != 0) {
            PSVECSubtract(&gChannels[kChannelMain].mCamera.mRow[3], &target->x80_, &direction);
            VecNormalize(&direction, &direction);
            PSVECSubtract(&target->x80_, &attack->mPosition, &way);
            if (PSVECSquareMag(&way) != 0.0f) {
                fn_7F22F07C(&matrix, &way, &target->x80_);
                HitEffect(self->mHitKind, &matrix, &direction);
            }
        }
        if ((attack->mKind & 0x1000000000000000ULL) == 0) {
            if (TargetHurt(attack, target) <= 0 && self->mTime == 0 && self->mTanksBody.mObject != NULL && self->mIsHit == 0) {
                self->mIsHit = 1;
                self->mVoice = fn_800501FC(180, 100, NULL, 0, 0, 0, 8, 0, 1, 0);
            }
        }
    }
}

static void TanksUpdate(FuelTanks* self) {
    s32 i;
    Control* tanks = &self->mTanks.mControl;
    Control* base = &self->mBase.mControl;
    s32 k;

    if (self->mTanksBody.mObject != NULL) {
        LightsAt(&tanks->mPosition, &self->mTanksLight, &self->mTanksBody.mObject->mLights);
    }
    LightsAt(&base->mPosition, &self->mBaseLight, &self->mBaseBody.mObject->mLights);
    for (i = 0; i < kPieces; i++) {
        if (self->mPieceBodies[i].mObject != NULL) {
            LightsAt(&self->mPieces[i].mControl.mPosition, &self->mPieceLights[i], &self->mPieceBodies[i].mObject->mLights);
        }
    }
    if (self->mTanksBody.mObject != NULL) {
        fn_7F023170(&self->mTanks.mControl);
        fn_7F0427FC(&self->mTanksBody);
    }
    fn_7F023170(base);
    fn_7F0427FC(&self->mBaseBody);
    for (k = 0; k < kPieces; k++) {
        if (self->mPieceBodies[k].mObject != NULL) {
            fn_7F023170(&self->mPieces[k].mControl);
            fn_7F0427FC(&self->mPieceBodies[k]);
        }
    }
    if (self->mTime > 0) {
        self->mTime--;
        switch (self->mTime) {
        case 59:
            {
                Vec4 at;

                at.x = self->mTanks.mControl.mPosition.x;
                at.y = self->mTanks.mControl.mPosition.y;
                at.z = self->mTanks.mControl.mPosition.z;
                fn_7F23ADAC(&at, 2, 5000, 7500, 0, 0, 9, 43);
                NewPadVibration(gDrumVibration, 0x201);
            }
            break;
        case 43:
            {
                Matrix fire;
                Body* body;
                s32 i;

                fn_7F205744(&sFire1, 3);
                fn_7F205744(&sFire2, 3);
                for (i = 0; i < kPieces; i++) {
                    if (sHasPieces) {
                        body = &self->mPieceBodies[i];
                        fn_7F04272C(body, self->mPieceModel, 2);
                        fn_7F042B20(body, &self->mPieceLights[i]);
                        self->mPieces[i].mControl.mPosition.y = sPieceHeight;
                        fn_7F023170(&self->mPieces[i].mControl);
                        fn_7F0427FC(body);
                    }
                }
                PSMTX44Identity(&fire);
                PLACE(fire.mRow[3], -4400.0f, 10.0f, -3000.0f);
                NewRoadFireFor(&fire, (Random() & 127) + 75);
                PLACE(fire.mRow[3], -200.0f, 10.0f, -4100.0f);
                NewRoadFireFor(&fire, (Random() & 127) + 75);
            }
            break;
        case 40:
            {
                Body* body = &self->mBaseBody;

                fn_7F042AAC(body);
                fn_7F04272C(body, self->mBrokenBaseModel, 2);
                fn_7F023170(&self->mBase.mControl);
                fn_7F0427FC(body);
                fn_7F042B20(body, &self->mBaseLight);
            }
            break;
        case 35:
            {
                Matrix fire;

                sFire1.y += 300.0f;
                sFire2.y += 300.0f;
                fn_7F205744(&sFire1, 3);
                fn_7F205744(&sFire2, 3);
                sFire1.y -= 300.0f;
                sFire2.y -= 300.0f;
                PSMTX44Identity(&fire);
                PLACE(fire.mRow[3], -1400.0f, 0.0f, -2300.0f);
                NewRoadFireFor(&fire, (Random() & 127) + 75);
                PLACE(fire.mRow[3], -1000.0f, 10.0f, -4000.0f);
                NewRoadFireFor(&fire, (Random() & 127) + 75);
            }
            break;
        case 18:
            {
                Matrix fire = kIdentity;

                sFire1.y += 700.0f;
                sFire2.y += 700.0f;
                fn_7F205744(&sFire1, 3);
                fn_7F205744(&sFire2, 3);
                sFire1.y -= 700.0f;
                sFire2.y -= 700.0f;
                fn_7F23ADAC(&self->mTanks.mControl.mPosition, 2, 5000, 7500, 0, 0, 9, 43);
                PLACE(fire.mRow[3], -2500.0f, 10.0f, -5400.0f);
                NewRoadFireFor(&fire, (Random() & 63) + 120);
                PLACE(fire.mRow[3], -2600.0f, 10.0f, -3250.0f);
                NewRoadFireFor(&fire, (Random() & 127) + 150);
            }
            break;
        case 0:
            fn_7F023E10(&self->mTanks.mControl);
            fn_7F042AAC(&self->mTanksBody);
            {
                s32 others = ~MapBit(1);

                gJoinedMaps[gShownGrounds] &= others;
            }
            break;
        }
    }
    if (self->mIsHit == 1) {
        if (self->mVoice == 0) {
            self->mVoice = fn_800501FC(180, 100, NULL, 0, 0, 0, 8, 0, 1, 0);
        }
        if (self->mVoice != 0) {
            if (self->mCanSpeak == 0) {
                self->mCanSpeak = fn_80051AA0(self->mVoice);
            } else if (self->mSpeaks == 0) {
                fn_80051A5C(self->mVoice);
                self->mSpeaks = 1;
            } else {
                TanksBlowUp(self);
                self->mIsHit = 0;
                self->mCanSpeak = 0;
                self->mSpeaks = 0;
            }
        }
    }
}

static void TanksEnd(FuelTanks* self) {
    s32 i;

    if (self->mTanksBody.mObject != NULL) {
        fn_7F023E10(&self->mTanks.mControl);
        fn_7F042AAC(&self->mTanksBody);
    }
    fn_7F023E10(&self->mBase.mControl);
    fn_7F042AAC(&self->mBaseBody);
    for (i = 0; i < kTanks; i++) {
        AimTargetRemove(&self->mAims[i]);
        TargetEnd(&self->mTargets[i]);
    }
    for (i = 0; i < kPieces; i++) {
        if (self->mPieceBodies[i].mObject != NULL) {
            fn_7F042AAC(&self->mPieceBodies[i]);
        }
        fn_7F023E10(&self->mPieces[i].mControl);
    }
    if (self->mVoice != 0 && self->mSpeaks == 0) {
        fn_80050B54(self->mVoice, 3);
    }
}

static void TanksMakeTargets(FuelTanks* self, s32 map) {
    Vec4 offset;
    Target* target;
    s32 i;

    PLACE(self->mSize, 425.0f, 525.0f, 425.0f);
    PLACE(offset, -2825.0f, 500.0f, -3825.0f);
    TargetInit(&self->mTargets[0], 0x11, map, 3, &self->mSize, &offset);
    PLACE(offset, -1825.0f, 500.0f, -3350.0f);
    TargetInit(&self->mTargets[1], 0x11, map, 3, &self->mSize, &offset);
    for (i = 0; i < kTanks; i++) {
        target = &self->mTargets[i];
        TargetSetDamage(target, &self->mDamage, 1, 30, 0, 0, &lbl_7F493220);
        TargetAdd(target);
        TargetSetFunc(target, TanksHit, self);
    }
}

static s32 TanksInit(FuelTanks* self, u32 name, s32 map) {
    s32 i;
    Body* body;
    Control* base = &self->mBase.mControl;
    Control* tanks;
    PlaceControl* pieces;
    Control* piece;
    s32 k;
    s32 values[4];

    if (fn_7F022FB4(base, name, map, 0) < 0) {
        return -1;
    }
    fn_7F023F7C(base, -1, 0, -1);
    base->x30_ = 0;
    tanks = &self->mTanks.mControl;
    if (fn_7F022FB4(tanks, name, map, 0) < 0) {
        return -1;
    }
    fn_7F023F7C(tanks, -1, -2, -1);
    tanks->mFlags |= 3;
    tanks->x30_ = 0;
    pieces = self->mPieces;
    for (k = 0; k < kPieces; k++) {
        piece = &pieces[k].mControl;
        if (fn_7F022FB4(piece, name, map, 0) < 0) {
            return -1;
        }
        fn_7F023F7C(piece, -1, -2, -1);
        piece->mFlags |= 3;
        piece->x30_ = 0;
    }
    values[3] = 1;
    if (ScriptFind('p') != NULL) {
        ScriptNextVector(values);
        IntsToVec4(values, &tanks->mPosition);
        tanks->mPosition.y += 40.0f;
    }
    for (i = 0; i < kPieces; i++) {
        f32 way = RandomBothWays();
        f32 angle = PI * way;
        s32 distance = 1200.0f * Random01() + 700.0f;

        pieces[i].mControl.mPosition.x = distance * cosf(angle) + tanks->mPosition.x;
        pieces[i].mControl.mPosition.y = 6.0f * (i + 1) + tanks->mPosition.y;
        pieces[i].mControl.mPosition.z = distance * sinf(angle) + tanks->mPosition.z;
        pieces[i].mControl.mPosition.w = tanks->mPosition.w;
        pieces[i].mControl.mRotation.y = 2048.0f * -way + 512.0f;
        pieces[i].mControl.mTurn = pieces[i].mControl.mRotation;
    }
    if (ScriptFind('g') != NULL) {
        ScriptNextVector(values);
        IntsToVec4(values, &base->mPosition);
    }
    if (ScriptFind('m') == NULL) {
        return -1;
    }
    self->mTanksModel = ScriptNextNumber();
    self->mBaseModel = ScriptNextNumber();
    self->mBrokenBaseModel = ScriptNextNumber();
    self->mPieceModel = ScriptNextNumber();
    base->mStep = lbl_7F493220;
    self->mScript = ScriptNumber('e', 0);
    self->mIsGone = ScriptNumber('b', 0);
    self->mHitKind = ScriptNumber('N', 0);
    body = &self->mBaseBody;
    if (!self->mIsGone) {
        fn_7F04272C(body, self->mBaseModel, 2);
        fn_7F04272C(&self->mTanksBody, self->mTanksModel, 2);
        fn_7F042B20(&self->mTanksBody, &self->mTanksLight);
    } else {
        fn_7F04272C(body, self->mBrokenBaseModel, 2);
    }
    fn_7F042B20(body, &self->mBaseLight);
    TanksMakeTargets(self, map);
    TanksAim(self);
    gJoinedMaps[gShownGrounds] |= MapBit(1);
    self->mIsHit = 0;
    self->mVoice = 0;
    self->mCanSpeak = 0;
    self->mSpeaks = 0;
    return 0;
}

void* NewFuelTanks(s32 name, s32 map) {
    FuelTanks* self = ActorNew(6, 0x2000, sizeof(FuelTanks), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)TanksUpdate, (ActorFunc)TanksEnd);
        if (TanksInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
